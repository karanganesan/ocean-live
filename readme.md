# ocean live

a live ocean for apple silicon. dive through a wave, pause a crest and orbit it, then run the water backward. the cpu renders every frame and synthesizes the stereo surf.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/crest-dark.gif">
  <source media="(prefers-color-scheme: light)" srcset="docs/crest-light.gif">
  <img src="docs/crest.png" width="100%" alt="a wave crests and recedes in morning light or moonlight, rendered by ocean live">
</picture>

[build](#build-and-run) · [controls](#controls) · [dive and sound](docs/dive.md) · [engine](src/readme.md) · [zerolang](#what-zerolang-checked) · [tests](helpers/tests/readme.md) · [film](docs/video.md) · [ideas](docs/ideas.md)

## how it was built

[@openai](https://x.com/openai) astra wrote the [engine](src/readme.md) directly in arm64 machine code, choosing registers and calculating branch offsets for the water, sky and sound. each group of eight hex digits is one instruction. the [ocean clock](src/time.hex) takes just three.

at build time, [zerolang](https://github.com/vercel-labs/zerolang) [checks those instructions](#what-zerolang-checked). the linker puts the same bytes into a macos host that handles the window, scheduling and audio output. the app runs offline.

## build and run

use an apple silicon mac running macos 27 or later. building requires apple command line tools with the macos 27 sdk or newer, git, node.js 24 or later and python 3.

```sh
git clone --recurse-submodules https://github.com/karanganesan/ocean-live.git
cd ocean-live
./helpers/build.sh
open "ocean live.app"
```

for a plain clone, run `git submodule update --init --recursive` before building. use git to clone the repo because the github source zip omits the zerolang submodule.

the build runs the checks, renders a close-up of a breaking crest for the app icon and signs the app locally. no package install is needed. the finished app runs without git, node, python or zerolang.

**try it** — press `d` to start the eight-second dive again. drag sideways to stop at the waterline. press `v` and space to watch the bubbles retrace their paths. try `n` then `d` for a moonlit dive. headphones make it easier to hear the wave reach each ear.

## features

| area | what the app does |
| --- | --- |
| dive | follows a curved path through the moving surface. the wave divides the view between air and water. a thin layer of water refracts the image briefly as it drains off the lens. |
| underwater | refracts the drifting sky through the underside of the waves. wave curvature and shadows shape light shafts. bubbles rise at different speeds through the same three-dimensional space. |
| ocean | combines two 256 × 256 wave fields with 1,024 traveling components and eight short wind ripples. gravity and surface tension set their speeds. |
| water and foam | traces the moving surface, reflects sky and clouds, and adds sun glitter and crest shadows. unbroken swell keeps its deep blue. only steep or breaking crests with the light behind them let a little green through. whitecaps retain two seconds of history, break into fine streaks and throw spray above the highest crests. |
| distance and detail | adapts sampling to the camera. small ripples and foam fade together, then distant waves blend into half-metre and two-metre averages. a larger pattern breaks up visible repeats from above. |
| sky | eases through twilight in either direction. light scatters through air and haze. drifting clouds use lighting calculated through 16 layers at startup and cast moving shadows on the sun and moon. |
| moon | projects the near side from [nasa’s lunar map](https://science.nasa.gov/svs/cgi-moon-kit/) with six detail levels, a moving shadow boundary and faint earthshine. the phase changes the halo and the reflection on the water. |
| camera | supports orbit, tilt, pan, twist, height, optical zoom and movement toward the water. drag sensitivity follows the lens. nearby clouds shift relative to the distant sky. |
| motion | smooth reset and light centering take the shorter turn, support interruption and honor reduce motion. zoom while centering through a light change. |
| playback | pause, resume or reverse. scrub the opening in either direction. after the dive, move the camera while paused or run the ocean backward past time zero. |
| sound | tracks 16 patches of moving surf. each mixes the hiss of spray and the lower impact of a breaking wave. height, distance, ear delays and head shadow change the sound as you move. playback retries after audio device changes. |
| immersion | samples the moving wave at each ear. a low impact and bursts of spray give way to ringing air pockets and muffled breakers. the surface clears separately at each ear. |
| display | outputs at window pixel resolution, supports full screen, linear half-float hdr and tone-mapped sdr. choose display rate, fine detail, eco or manual sampling. |
| efficiency | adjusts detail using average and 95th-percentile frame times. keeps one frame in flight, reuses buffers, stops rendering once paused and still, and releases unused surfaces and mesh memory when hidden. |
| mac controls | lowercase menus, a wave icon in the menu bar, window tiling, keyboard shortcuts and built-in help. the scene opens without readings or a visible title. |
| diagnostics | optional readings have hover, click and voiceover explanations. launch options support timing, frame rate, cpu, zoom and input-to-submission measurements. |

## controls

the **camera**, **light**, **view** and **playback** menus hold the scene controls. the wave icon in the macos menu bar also works when another app is active. use **help → ocean controls** for a short guide.

| action | trackpad, mouse or keyboard |
| --- | --- |
| start or restart the dive | `d` from any view, or **playback → replay dive**. keeps the current lighting and mute setting |
| scrub during the dive | drag sideways, scroll or use ← and → for quarter-second steps. scrubbing holds the frame. press space to continue |
| skip the dive | esc, double-click or `r` to return to the home camera |
| morning or moonlight | `n` toggles, or choose a specific scene in **light** |
| next moon phase | `p` switches to moonlight and advances one eighth of the cycle. press eight times for a full turn |
| reverse or go forward | `v` changes direction at the current ocean time, even while paused |
| pause or resume | space. light controls work throughout. orbit, pan and zoom are available outside the dive |
| reset camera | double-click, smart zoom or `r` |
| center the sun or moon | `l` or **camera → center sun or moon**. orbit or pan to interrupt |
| orbit and tilt | two-finger scroll, primary drag or option + arrows. twist turns the camera |
| pan | shift-scroll, right-drag, shift/control/command-drag or arrows |
| zoom | pinch, mouse wheel, middle-button drag or command with `=` or `-` |
| camera height | `=` to raise, `-` to lower |
| mute or unmute | `m`. headphones make the directional cues easier to hear |
| full screen | `f` |
| hdr or sdr | `h` on a display that supports extended range |
| debug info | `i` or **view → show debug info**. hover over or click any reading for an explanation |
| display rate, fine detail, eco | `1` targets the display rate, `2` favors detail up to 60 fps, `3` caps the request at 30 fps |
| manual sampling | `]` increases detail, `[` reduces it. press `1`, `2` or `3` to leave manual mode |
| help | command + / or **help → ocean controls** |
| window | minimize with command + m, hide with command + h, close with command + w |
| arrange | **window** offers zoom, fill, center, halves, corners and restore size |
| quit | command + q or close the only window |

with macos reduce motion enabled, the app opens at the home camera. `d` still plays the dive on demand. reversing a dive all the way to its first frame leaves it paused there, ready to play forward.

reset and centering take 0.48 seconds and follow the shorter turn. the 0.96-second light change uses the same cubic easing, with a gentle start and finish. switching back mid-transition begins from the current light. all three actions honor the macos reduce motion setting. centering during a light change follows the moving light until it settles. a later change leaves the camera where you put it. the wave clock and playback direction stay independent of the light.

## performance and debug info

press `i` to see the processor, mode, output dimensions, hdr headroom, submitted fps, requested hz, frame time, cpu use, sample spacing, time direction and sound state. **4×3 base** means four pixels between horizontal wave samples and three between rows before adjustment. every output pixel still gets a color.

auto targets the display refresh rate. fine targets up to 60 fps and eco up to 30 fps. auto and fine can reduce detail after one slow measurement window and restore it after ten quiet windows. at 120 hz each window covers 30 frames. fps measures submissions to macos. cpu percentage is the app’s share of all logical cores. performance depends on the camera, display and power state.

launch with `open "ocean live.app" --args --moonlight --fullscreen`. use `--no-dive`, `--reverse` or `--paused` to start at the home view. other options include `--sdr`, `--quality` and `--eco`.

for terminal metrics, run `"ocean live.app/Contents/MacOS/ocean-live" --measure`. use `--profile` for the same measurements with sound muted.

## source and verification

* [src](src/readme.md) contains the handwritten arm64 words, wave data, lunar map, constants, expected branches and store rules. the engine runs scalar and neon instructions across cpu cores.
* [helpers/mac](helpers/mac) contains the objective-c++ and c++ host for macos events, scheduling, memory, audio devices and window presentation. macos may use the gpu for compositing. the engine uses no gpu compute, neural engine or vm.
* [helpers/tools](helpers/tools) packs the words unchanged, checks both zerolang decoders and verifies the linked bytes. [helpers/tests](helpers/tests/readme.md) covers rendering, camera, playback, audio and menus. `./helpers/build.sh test` runs the checks without packaging. python capstone adds an optional independent disassembly.

the swell repeats over 32 metres. the spray is projected above the crest. the moon starts full and follows ocean time independently of the calendar. the app uses directional stereo.

explore [ideas for future versions](docs/ideas.md), including free underwater exploration, bioluminescence, local time reversal and a pixel inspector.

## what zerolang checked

a jump can be valid arm64 and still land in the wrong place. in an early version of [the distant wave blend](src/draw.hex#L239), one jump landed four instructions early. in the current layout that is byte 2,796 instead of 2,812. zerolang decoded the destination and the build caught the mismatch against [the expected offsets](src/targets.json).

1. [the build](helpers/tools/check.mjs) packs the hex words into bytes. two independent [zerolang decoders](https://github.com/vercel-labs/zerolang/blob/76dd636aca9b0675f4dec64482f0ae404f23a678/src/verify/cross-check-arm64.ts) must agree on the boundaries, lengths, instruction classes and registers of all 4,102 instructions across 40 routines.
2. ocean live checks all 238 direct branch destinations, traces the paths through each routine and checks which registers instructions overwrite or use for memory writes.
3. [a separate check](helpers/tools/verify_image.py) reads the linked mac binaries back and compares the bytes with the source. native tests then exercise the moving waves, dive and audio.

the [test notes](helpers/tests/readme.md#what-zerolang-helped-find) cover 12 draft mistakes zerolang helped catch or confirm. after building, open `out/decoded.txt` to see each word beside its decoded instruction and source line.

[how could models write machine code more efficiently?](docs/future.md) looks at token counts, live feedback from zerolang and ways to compare competing implementations on the same mac.

## the original ocean

chris tate’s [ocean demo](https://x.com/ctatedev/status/2133621060654309435) ([@ctatedev](https://x.com/ctatedev)) and [vercel labs’ ocean example](https://github.com/vercel-labs/zerolang/tree/76dd636aca9b0675f4dec64482f0ae404f23a678/examples/ocean) inspired this project. the [camera controls](#controls) take inspiration from [three.js orbitcontrols](https://threejs.org/docs/pages/OrbitControls.html).

the vercel labs example renders a frame on linux x86-64. these commands check that example. the mac build uses zerolang’s arm64 decoder modules directly.

```sh
node deps/zerolang/src/cli.ts lint --file deps/zerolang/examples/ocean/ocean.hex
node deps/zerolang/src/cli.ts fmt --file deps/zerolang/examples/ocean/ocean.hex --check
```

## licenses and credits

* **code** · karan ganesan licenses the original engine, macos host, tools and tests under the [MIT License](LICENSE).
* **writing and images** · the original markdown guides, including this readme, and the [morning loop](docs/crest-light.gif), [moonlight loop](docs/crest-dark.gif) and [still](docs/crest.png) are licensed under [CC BY 4.0](LICENSES/CC-BY-4.0.txt). credit Karan Ganesan, link to [ocean live](https://github.com/karanganesan/ocean-live) and [the license](https://creativecommons.org/licenses/by/4.0/), and indicate changes. the launch videos are outside this grant.
* **zerolang** · the build uses the [vercel labs submodule](https://github.com/vercel-labs/zerolang/tree/76dd636aca9b0675f4dec64482f0ae404f23a678) under its own [Apache License 2.0](https://github.com/vercel-labs/zerolang/blob/76dd636aca9b0675f4dec64482f0ae404f23a678/LICENSE).
* **lunar map** · [`src/lroc.pgm`](src/lroc.pgm) is a grayscale conversion of the [NASA CGI Moon Kit](https://science.nasa.gov/svs/cgi-moon-kit/) color map. credit NASA’s Scientific Visualization Studio, Ernie Wright (USRA) and NASA/GSFC/Arizona State University. see [the source and conversion](src/readme.md#lunar-data) and [NASA’s usage guidelines](https://www.nasa.gov/nasa-brand-center/images-and-media/).

third-party materials retain their own terms.
