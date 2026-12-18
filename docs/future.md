# how could models write machine code more efficiently?

ocean live gives us a place to test this on a real workload. a model can change a handful of arm64 instructions and we can watch the wave break, listen to the splash and measure the cost of each frame. the goal is to keep the model writing the actual instruction words while giving it faster feedback about what those words do.

## what we measured

| ocean live at `3946b56` | result |
| --- | ---: |
| handwritten arm64 instructions | 4,114 across 40 routines |
| size of the instructions alone | 16,456 bytes (16.1 kib) |
| tokens for the hex with `o200k_base` | 23,225 |
| median time to decode, cross-check and compare branch targets for the whole engine | 5.2 ms |
| median time for the same checks on the underwater audio mixer | 0.22 ms |

we stripped comments, joined the words in each file with single spaces and counted tokens separately per file. the timings came from repeated runs in a warmed-up node.js 24.20.0 process on an apple m4 max with the bytes already in memory. they exclude file reads, linking, native tests and model response time.

## 1. give the model a tokenizer for machine code

the [distant wave blend](../src/draw.hex#L239) contains the word `5400028b`. here are two ways to represent it.

```text
o200k_base       [540] [002] [8] [b]
two 16-bit halves [5400] [028b]
```

a model trained with one token for each possible 16-bit value could represent every arm64 word in two tokens. the engine would take **8,228 tokens**, about **65% fewer** for the instruction stream. we would still need to measure generation speed and accuracy. another experiment would let the model predict the operation, registers and immediate bits separately.

## 2. check the words as the model writes them

seven of the [twelve documented draft mistakes](../helpers/tests/readme.md#what-zerolang-helped-find) involved a branch or call landing in the wrong place. both zerolang decoders accepted the original wave blend instruction. comparing its destination with the [expected target](../src/targets.json) exposed the mistake.

| word at byte `0x0adc` | destination | effect |
| --- | --- | --- |
| `5400020b` | `0x0b1c` | lands four instructions early |
| `5400028b` | `0x0b2c` | reaches the intended blend |

run the [checker](../helpers/tools/check.mjs) on the edited routine after each small patch. report the source line, decoded operation, affected registers, memory accesses and any unexpected jumps. let the model correct the hex itself. keep the expected targets independent so a bad edit cannot silently redefine the test.

## 3. let the model ask about one routine

imagine asking for `observe wetmix` and getting this summary of the [underwater mixer](../src/wetmix.hex).

```text
purpose          mix one ear of the dive into a mono buffer
instructions     177
control flow     6 direct branches and 1 return
x0, x1, w2       ear state, audio buffer, sample count
x3, x4           earline target, 48 khz coefficients
w5, w6           audible, reverse
store bases      x0, x1, x10, x12, x14
```

keep the summary tied to the exact revision. for a narrower edit, show which registers still hold values the next instructions need, the available scratch space, nearby branches and previous timings. a fresh session could pick up the work without rereading the whole engine.

## 4. try competing implementations on the actual cpu

start with one hot loop. have the model write several variants in hex, check each one, then run the [native tests](../helpers/tests/readme.md) in isolation. for the mixer, replay the same wave crossing with different audio buffer sizes. compare the samples, listen for clicks and time the slowest callbacks. for rendering, lock the camera, ocean time and detail level so a faster candidate cannot win by drawing less.

keep a change only when it preserves the intended output and the speedup holds across repeated runs. measure the whole app too. a faster loop may barely change frame time.

## 5. learn from execution

save the task, original words, proposed edit, diagnostic, corrected words and measured result. a branch that decodes perfectly but lands four words early is a useful training example. so is an optimization that passes every test and runs slower.

over time, use those examples to train models and evaluate them on routines they have never seen. track tokens spent, corrections needed and time to a verified solution alongside runtime performance. the first experiment could use the existing zerolang checks and ocean live’s draft mistakes to see how much immediate feedback helps before training a new model.
