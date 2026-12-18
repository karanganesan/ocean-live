"""Check actual linked ARM64 bytes, then optionally locate a macOS crash frame."""
from pathlib import Path
import argparse
import json
import re
import subprocess

root=Path(__file__).resolve().parents[2]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("--test",action="store_true",help="check the native test executable")
parser.add_argument("report",nargs="?",type=Path,help="matching macOS .ips crash report")
args=parser.parse_args()
exe=root/("out/test" if args.test else "ocean live.app/Contents/MacOS/ocean-live")
image=exe.read_bytes()
info=subprocess.check_output(["otool","-l",str(exe)],text=True)
uuid=re.search(r"uuid ([\da-fA-F-]+)",info)[1].lower()
text_base=int(re.search(r"segname __TEXT\s+vmaddr (0x\w+)",info)[1],0)
sections=[]
try:
    import capstone
except ImportError:
    decoder=None
else:
    decoder=capstone.Cs(capstone.CS_ARCH_ARM64,capstone.CS_MODE_ARM)
    decoder.detail=True

def linked_section(name):
    match=re.search(r"sectname __"+name+r"\s+segname __TEXT\s+addr (0x\w+)\s+size (0x\w+)\s+offset (\d+)",info)
    if not match:
        raise SystemExit(f"No __TEXT section for {name}")
    addr,size,start=[int(s,0) for s in match.groups()]
    linked=image[start:start+size]
    if linked!=(root/"out"/"objects"/f"{name}.bin").read_bytes():
        raise SystemExit(f"{name} differs from packed bytes")
    return addr-text_base,linked

def source_location(report):
    for thread in report["threads"]:
        if not thread.get("triggered"): continue
        for frame in thread["frames"]:
            obj=report["usedImages"][frame["imageIndex"]]
            if obj.get("uuid","").lower()!=uuid: continue
            for base,size,lines in sections:
                rel=frame["imageOffset"]-base
                if 0<=rel<size and rel%4==0:
                    return lines[rel//4]
    return None

def validate_mapping():
    # Synthetic frames use genuine section addresses and the signed binary's UUID.
    # No process is crashed and no machine instructions are executed.
    samples=0
    for addr,size,lines in sections:
        for offset in (0,(size//8)*4,size-4):
            frame={"imageIndex":0,"imageOffset":addr+offset}
            report={"threads":[{"triggered":True,"frames":[frame]}],"usedImages":[{"uuid":uuid}]}
            assert source_location(report)==lines[offset//4]
            report["usedImages"][0]["uuid"]="wrong-build"
            assert source_location(report) is None
            samples+=1
    print(f"{samples} synthetic crash-frame mappings passed, including mismatched UUID rejection")

for name,targets in json.loads((root/"src/targets.json").read_text()).items():
    addr,raw=linked_section(name)
    path=f"src/{name}.hex"
    words=[]
    expected=[]
    for line_no,line in enumerate((root/path).read_text().splitlines(),1):
        for word in line.partition("#")[0].split():
            expected.append(f"{path}:{line_no} +0x{len(words)*4:x}")
            words.append(int(word,16))
    actual=[int.from_bytes(raw[p:p+4],"little") for p in range(0,len(raw),4)]
    if actual!=words: raise SystemExit(f"{name} differs from the source words")
    if decoder:
        decoded=list(decoder.disasm(raw,0))
        if len(decoded)!=len(words):
            raise SystemExit(f"Capstone stopped in {name} at +0x{len(decoded)*4:x}")
        branches=[op.operands[-1].imm for op in decoded
                  if op.mnemonic in ("b","bl","cbz","cbnz","tbz","tbnz") or op.mnemonic.startswith("b.")]
        if branches!=targets: raise SystemExit(f"Capstone branch mismatch in {name}")
    lines=(root/"out"/"objects"/f"{name}.map").read_text().splitlines()
    if lines!=expected: raise SystemExit(f"{name} has an outdated source map")
    sections.append((addr,len(raw),lines))
    print(name,len(raw),"linked bytes match")
for name in ["params","modes"]:
    linked_section(name)
assert linked_section("lroc")[1]==(root/"src/lroc.pgm").read_bytes()[16:]
if decoder:
    print(f"Capstone {capstone.__version__} independently decoded {sum(s[1] for s in sections)//4} linked words and confirmed all direct targets")
validate_mapping()
if args.report:
    text=args.report.read_text().lstrip()
    report,pos=json.JSONDecoder().raw_decode(text)
    if "threads" not in report: report=json.loads(text[pos:])
    location=source_location(report)
    if not location: raise SystemExit("No matching engine frame for this build UUID")
    print(location)
