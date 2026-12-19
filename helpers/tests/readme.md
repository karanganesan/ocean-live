# checking the handwritten engine

the local build log `out/checks.log` records the local run. the upstream arm64 suite logged in `out/zerolang.log` exercises zerolang separately from the ocean.

1. [check.mjs](../tools/check.mjs) packs each hand-entered word in little-endian order. zerolang independently decodes and cross-checks every instruction. project checks cover expected direct destinations, preserved registers, return registers, store base registers and truncated inputs. a walk from each entry point rejects unreachable words and control flow that falls off the end. the script never generates instructions or repairs offsets.
2. [test.cpp](test.cpp) calls the linked routines on the cpu. it checks trigonometry, dispersion, direct fourier samples, border wrapping, shadow bounds, row coverage, image guards, half floats, camera movement and return, stereo direction, fractional delays and muting.
3. [playback.hpp](playback.hpp) compares hdr frames going both ways beyond the two-second foam cache. it checks negative time, cold seeks, crest weights and reversal of the 18 audio source states.
4. [lighting.hpp](lighting.hpp) checks timing at 30, 60 and 120 hz, interrupted changes, reduce motion, 121 palettes, the moon’s position and brightness, unchanged wave fields, hdr endpoints and 122 sdr frames through twilight and back. it also tests a missing display buffer and compares the recovered frame to a fresh render.
5. [projection.hpp](projection.hpp) reconstructs the lunar map and its six detail levels. it checks 4,514 wrapped swell samples and 252 camera configurations, reads both disks from 30 hdr images and tests the horizon, cloud parallax, glints, lunar exposure and eight short waves. it also checks simultaneous zoom and centering through a moving or reversing light at 30, 60 and 120 hz.
6. [controls.mm](controls.mm) exercises both menu trees and all eleven debug explanations at five widths. it checks lowercasing, hidden shortcuts, pointer targeting, accessibility actions and layout without opening a window.
7. [verify_image.py](../tools/verify_image.py) compares the engine sections of the app and native test executable with the packed objects. it independently reads the original hex words and line maps. three synthetic offsets per section use the actual image addresses and build uuid. a mismatched uuid must fail.
8. [lunation.hpp](lunation.hpp) checks 363 atmosphere samples, signed lunar motion and interrupted transitions. it measures the illuminated fraction on the actual hdr disk at each phase and checks the full image after one turn.
9. [motion.hpp](motion.hpp) sweeps the camera across a tile boundary at 673 sample spacings in both directions. it checks the three water detail transitions. [pacing.hpp](pacing.hpp) exercises the frame budget at simulated refresh rates from 30 to 240 hz.
10. [sound.hpp](sound.hpp) checks moving breakers, the listener directly over a source, the effect of height, filter response and changes in audio buffer length. [playback.hpp](playback.hpp) also tests spray above real crests and at the image edge.
11. [dive.hpp](dive.hpp) independently evaluates the cubic path and the wave beneath the eye. it checks both ear targets, acoustic delays, bubble stability, mute and replay ramps, bit-identical split audio callbacks, image guards, hdr values and exact return to the home view. [dive notes](../../docs/dive.md) give reproducible audio and image checks.

## what zerolang helped find

twelve draft mistakes were flagged or corroborated with zerolang during development. these are editing events. a rerun of the same test adds nothing to the count.

| routine | draft problem |
| --- | --- |
| shade | a paired load named the same destination twice. |
| camera | the decoded register list exposed a write to preserved register v9. |
| gesture | another paired load used duplicate destinations. |
| space | a proposed simd rounding instruction used an unallocated encoding. |
| space | another word was rejected. independent disassembly showed an integer halving add where a floating-point clamp was intended. |
| draw | the cloud sampling call reached byte 0 instead of 4. |
| draw | a later loop branch reached byte 324 instead of 320. |
| slopes | the crest branch reached byte 252 instead of 248, skipping multiplication by 255 before conversion to bytes. |
| slopes | the loop returned to byte 68 instead of 72, resetting the row offset. |
| draw | the distant wave blend jumped four instructions early. the same check in the current layout rejects 2788 and expects 2804. |
| lod | the new row loop jumped to byte 68 instead of 60, skipping the coordinate write and conversion. |
| wetmix | the no-impulse path jumped one word past the subtraction for the next pitch step. the original draft landed at byte 420 instead of 416. the same check in the current layout rejects 428 and expects 424. |

the last five mistakes were rejected before execution by comparing zerolang’s decoded branch destinations with the project’s declared offsets. the build replays bad words as data. unsupported valid instructions and synthetic crashes are excluded. separate native checks exposed a wrapped foam row indexing error. visual inspection caught invalid ray state affecting the distant horizon.

one further issue came from inspecting capstone output. a paired load in the lens film pass read from the link register x30. the initial register rule only checked writes. the build now also checks zerolang’s decoded address bases and rejects that exact draft. it is excluded from the twelve above.

the recorded dive build used zerolang commit `27284e5b`. all 11 upstream arm64 decoder tests passed. both zerolang decoders checked 4,114 handwritten instructions across 40 sections. capstone independently decoded the linked words and checked 238 direct branch destinations. without capstone, the upstream third-decoder test and this independent disassembly are skipped. both zerolang decoders still check every word. the macos app is a native hybrid executable outside zerolang’s linux guest contract. matching decoders cannot establish numerical correctness, memory safety or visual quality.

two more numerical issues surfaced while working on camera motion and sound. the ripple contribution to foam stopped abruptly at a footprint of 16 cells. the listener could also divide by zero when a sound source and the camera coincided. the water and audio tests now cover both cases. these are separate from the zerolang count.

## a real crash during cloud development

the native test executable crashed when sampling the new cloud lighting field. the local report mapper traced the load `bd400162` to `src/cloud.hex:31 +0x184` in that build. an earlier `0b0b214f` at `+0xa8` wrote to w15, which cleared the upper half of the saved x15 pointer and replaced its low bits. both instructions were legal. the fault surfaced when the first pass handed the damaged pointer to the second pass.

the [fixed code](../../src/cloud.hex) reserves x16 for the pointer. the checker uses zerolang’s register write list to reject any intervening write to its 32-bit or 64-bit alias. the build replays the old save as a negative test. this runtime discovery is separate from the twelve draft issues above. the projection tests also cover dark specks found visually near the horizon when a grazing ray missed the ocean.

## follow one jump

after running `./helpers/build.sh test`, find the [wave blend branch](../../src/draw.hex#L239) in the decoded listing.

```sh
grep -F 'b.lt 0xaf4' out/decoded.txt
```

the word `5400028b` at byte `0x0aa4` branches to `0x0af4` (2,804). the [regression check](../tools/check.mjs#L137) decodes the old word `5400020b` at that same offset. its target is `0x0ae4` (2,788). both instructions decode cleanly. comparing the target to the intended address catches the error without running the old word.

## macos deployment target

the [build](../build.sh) sets a single macos 27.0 minimum for the app, its bundle and both native test executables. run the full build to compile the audio host. the following checks should report `27.0` for both `minos` and `LSMinimumSystemVersion`. the installed sdk can be newer.

```sh
otool -l "ocean live.app/Contents/MacOS/ocean-live" | grep -A5 'cmd LC_BUILD_VERSION'
plutil -extract LSMinimumSystemVersion raw "ocean live.app/Contents/Info.plist"
```

## rendering checks

[bench.cpp](bench.cpp) can time the native renderer or write a single raw bgra frame. arguments after the mode are width, height, horizontal step, vertical step, timed frames, horizontal and vertical orbit input, zoom delta and starting ocean time. zero timed frames selects a raw frame. run from the project root.

```sh
out/test --stress
out/test --bench 1888 1180 4 3 144 0 0 0 4.33
OCEAN_MOONLIGHT=1 OCEAN_REVERSE=1 out/test --bench 3456 2168 8 4 100 0 0 0 .25
OCEAN_MOONLIGHT=1 OCEAN_PHASE=.25 out/test --frame 1152 720 4 2 0 46 -30 0 4.33 > /tmp/ocean-quarter.bgra
OCEAN_MOONLIGHT=.5 out/test --frame 1152 720 4 2 0 8 -5 0 4.33 > /tmp/ocean-twilight.bgra
```

to capture the waterline just before the lens goes under, set `OCEAN_DIVE` and the final argument to the same time in seconds. the first controls the camera, the second the waves. this example uses ffmpeg to save a png.

```sh
OCEAN_DIVE=1.42 out/test --frame 1920 1080 4 2 0 0 0 0 1.42 | \
  ffmpeg -f rawvideo -pixel_format bgra -video_size 1920x1080 -i - -frames:v 1 -update 1 out/waterline.png
```

the stress run renders 1,200 moving views forward and retraces all 1,200 in reverse. it compares image hashes, checks hdr ranges and row guards, and synthesizes 960,000 stereo frames with changing callback sizes. it runs offscreen. for live display timing, launch the app with `--measure`. the p50, p95 and p99 values measure milliseconds to submission. late frames exceeded the requested display period. the missed counter tracks display ticks skipped while another render was already queued.

## locating a fault

with the matching binary, source and `out/objects` maps, run this from the project root.

```sh
python3 helpers/tools/verify_image.py /path/to/report.ips
python3 helpers/tools/verify_image.py --test /path/to/test-report.ips
```

the mapper checks the faulting thread and image uuid. it prints the first matching engine word as a source path, line number and byte offset. host-only crashes have no corresponding hex line. routine validation uses **120 synthetic frames per executable**, with separate checks that a mismatched uuid is rejected. no crash is required to run those checks.
