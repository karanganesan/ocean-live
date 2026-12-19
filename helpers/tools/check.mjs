// No assembly, label expansion, fixups, or instruction generation. Serialize
// the author's words verbatim and require agreement between zerolang decoders.
import fs from 'node:fs';
import assert from 'node:assert/strict';
import {decodeArm64Leaf} from '../../deps/zerolang/src/verify/decode-arm64.ts';
import {decodeArm64WithOracle} from '../../deps/zerolang/src/verify/oracle-arm64.ts';
import {crossCheckArm64} from '../../deps/zerolang/src/verify/cross-check-arm64.ts';

const targets=JSON.parse(fs.readFileSync('src/targets.json','utf8'));
const stores=JSON.parse(fs.readFileSync('src/stores.json','utf8'));
const names=Object.keys(targets);
assert.deepEqual(names.slice().sort(),Object.keys(stores).sort());
assert.deepEqual(names.map(n=>n+'.hex').sort(),fs.readdirSync('src').filter(n=>n.endsWith('.hex')).sort());
const reserved=/^(?:[xw](18|19|2\d)|[vdsqh](8|9|1[0-5])|w?sp)$/;
function checkAddress(access,loc){
    if(access.base==='x30'||reserved.test(access.base))
        throw Error(loc+' invalid address base '+access.base);
}
const listing=['ARM64 word   Offset    Decoded by the zerolang oracle          Source'];
let checked=0, branches=0;
fs.mkdirSync('out/objects',{recursive:true});

// The cloud atlas base is saved across both startup passes. zerolang's
// writesRegs includes the x-register alias for a 32-bit write to wN.
function checkCloudBase([save,...body]){
    assert.equal(save.srcReg,'x0');
    assert.match(save.dstReg,/^x[0-9]+$/);
    const conflict=body.find(op=>op.writesRegs.includes(save.dstReg));
    if(conflict)throw Error('cloud pointer '+save.dstReg+' overwritten at +0x'+conflict.offset.toString(16));
    assert(body.some(op=>op.dstReg==='x0' && op.srcReg===save.dstReg),'missing cloud pointer restore');
}

// Walk both paths of conditional branches. A direct call reaches the helper
// and resumes at the following word. Unconditional jumps have no fallthrough.
function checkFlow(insns,loc){
    const pending=[0], seen=new Set();
    while(pending.length){
        const pc=pending.pop();
        if(seen.has(pc))continue;
        const op=insns[pc/4];
        if(!op)throw Error('flow leaves section at '+loc(pc));
        seen.add(pc);
        if(op.branchTarget!=null)pending.push(op.branchTarget);
        if(op.branchKind!=='jmp' && op.branchKind!=='ret')pending.push(pc+4);
    }
    const skipped=insns.find(op=>!seen.has(op.offset));
    if(skipped)throw Error('unreachable instruction at '+loc(skipped.offset));
}

for(const name of names){
    const words=[], lines=[];
    const path='src/'+name+'.hex';
    fs.readFileSync(path,'utf8').split('\n').forEach((line,i)=>{
        for(const word of line.split('#')[0].trim().split(/\s+/).filter(Boolean)){
            assert.match(word,/^[0-9a-f]{8}$/,path+':'+(i+1)+' invalid word');
            words.push(word);
            lines.push(i+1);
        }
    });
    assert(words.length>0);
    const bytes=Buffer.alloc(words.length*4);
    words.forEach((word,i)=>bytes.writeUInt32LE(parseInt(word,16),4*i));
    const loc=offset=>path+':'+lines[offset/4]+' +0x'+offset.toString(16);
    const d=decodeArm64Leaf([...bytes]);
    if(!d.ok)throw Error(loc(d.offset)+' '+d.message);
    const verdict=crossCheckArm64([...bytes],d.insns);
    if(!verdict.ok)throw Error(JSON.stringify(verdict));
    const oracle=decodeArm64WithOracle([...bytes]);
    assert(oracle.ok);
    if(name==='cloud'){
        checkCloudBase(d.insns);
        const badSave=decodeArm64Leaf([0xef,0x03,0x00,0xaa]).insns[0];
        assert.throws(()=>checkCloudBase([badSave,...d.insns.slice(1)]),/cloud pointer x15 overwritten/);
        console.log('Cloud base lifetime checked. Draft x15/w15 alias rejected.');
    }
    assert.equal(verdict.checked,words.length);
    checkFlow(d.insns,loc);
    if(name==='budget'){
        assert.throws(()=>checkFlow(d.insns.slice(0,-1),loc),/flow leaves section/);
        assert.throws(()=>checkFlow([d.insns.at(-1),...d.insns.slice(1)],loc),/unreachable/);
    }
    if(name==='draw')assert.equal(d.insns[0xaac/4].branchTarget,0xafc,'distant wave blend');
    assert.equal(d.insns.at(-1).branchKind,['draw','under','plume'].includes(name)?'jmp':'ret');
    listing.push('\n'+path);
    let edge=0;
    for(const op of d.insns){
        if(op.branchTarget!=null){
            if(op.branchTarget<0||op.branchTarget>=bytes.length||op.branchTarget%4||
               op.branchTarget!==targets[name][edge++])
                throw Error(loc(op.offset)+' unexpected target '+op.branchTarget);
        }else if(op.branchKind==='ret'){
            const expected=(name==='draw'&&op.offset===0x5d0)||(name==='under'&&op.offset===0x438)?'x15':'x30';
            assert.equal(op.srcReg,expected,loc(op.offset)+' return register');
        }else assert.equal(op.branchKind,null,loc(op.offset)+' indirect branch');
        for(const reg of op.writesRegs){
            if(reserved.test(reg)||(reg==='x30'&&op.opName!=='bl'))
                throw Error(loc(op.offset)+' reserved '+reg);
        }
        for(const access of op.memAccess){
            checkAddress(access,loc(op.offset));
            if(access.kind==='write'&&!stores[name].includes(access.base))
                throw Error(loc(op.offset)+' unexpected store via '+access.base);
        }
        const i=op.offset/4, ref=oracle.insns[i];
        const text=ref.mnemonic+' '+ref.operands;
        listing.push(words[i]+'     +0x'+op.offset.toString(16).padStart(4,'0')+'   '+
                     text.padEnd(40)+path+':'+lines[i]);
    }
    assert.equal(edge,targets[name].length,name+' direct branch count');
    assert(!decodeArm64Leaf([...bytes.subarray(1)]).ok,'truncated input accepted');
    checked+=verdict.checked;
    branches+=edge;
    console.log(name,verdict.checked,'instructions checked by both zerolang decoders,',edge,'direct branches checked');
    fs.writeFileSync('out/objects/'+name+'.bin',bytes);
    fs.writeFileSync('out/objects/'+name+'.map',lines.map((_,i)=>loc(i*4)).join('\n')+'\n');
}
fs.writeFileSync('out/decoded.txt',listing.join('\n')+'\n');
console.log('Total',checked,'ARM64 instructions,',branches,'direct branches,',names.length,'sections');

// Replay invalid drafts as data only. A failed example must never reach execution.
const probe=word=>decodeArm64Leaf([...Buffer.from(word,'hex').reverse()]);
// A lane-pair load in the first film draft read from the link register.
assert.throws(()=>checkAddress(probe('ad416fda').insns[0].memAccess[0],'film'),/invalid address base x30/);
assert.match(probe('2d401004').message,/identical target registers/);
assert(probe('2d414809').insns[0].writesRegs.some(r=>reserved.test(r)));
assert(!probe('0e619b9d').ok);
const wrongCall=probe('97fffe90').insns[0];
assert.equal(1472+wrongCall.branchTarget,0);
assert.notEqual(1472+wrongCall.branchTarget,4);
// Two bad offsets in the crest sampler would skip quantization or reset the loop.
const wrongScale=188+probe('35000204').insns[0].branchTarget;
const wrongRow=292+probe('54fff901').insns[0].branchTarget;
assert.equal(wrongScale,252);
assert.notEqual(wrongScale,targets.slopes[2]);
assert.equal(wrongRow,68);
assert.notEqual(wrongRow,targets.slopes[4]);
const wrongBlend=0xaac+probe('5400020b').insns[0].branchTarget;
assert.equal(wrongBlend,2796);
assert.notEqual(wrongBlend,0xafc);
const wrongLod=0xcc+probe('54fffbc3').insns[0].branchTarget;
const wrongPitch=0x164+probe('54000241').insns[0].branchTarget;
assert.equal(wrongLod,68);
assert.notEqual(wrongLod,targets.lod[1]);
assert.equal(wrongPitch,428);
assert.notEqual(wrongPitch,targets.wetmix[4]);
console.log('Draft probes passed for paired loads, register use, SIMD, calls, crests, wave blending, row setup, bubble pitch and film addressing');
