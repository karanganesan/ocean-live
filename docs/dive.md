# the dive

press `d` to play the opening from any view. drag horizontally, scroll, or step a quarter second with ← and →. scrubbing freezes the scene and ramps down the audio. press space to continue, `v` to change direction or esc to return to the live surface. `n` changes the light without moving the playhead. `i` shows the time in the optional debug readout.

the eight-second path runs on the same signed clock as the waves. the app synthesizes each frame and each stereo buffer on the cpu. it loads no footage, sound files or network resources. [engine entry points](../src/readme.md) lists the registers for each routine. [parameters.json](../src/parameters.json) contains the camera keys, optical constants, bubble groups and filter coefficients.

## the crossing

[the camera](../src/dive.hex) follows a [uniform catmull–rom spline](https://graphics.cs.cmu.edu/nsp/course/15-462/Fall04/assts/catmullRom.pdf) through one-second keys. mirrored neighbor keys bring the velocity to zero at the two ends. the final offset, heading, pitch and lens coincide with the home view. [scrubbing](../src/scrub.hex) maps the whole window width to eight seconds. replay sets ocean time to zero and preserves lighting, moon phase selection and mute.

the timing and camera choreography are artistic choices. the crossing times come from the surface beneath the eye. [waterline](../src/waterline.hex) samples four heights and evaluates the same displacement as [the surface tracer](../src/draw.hex). in grid cells, clearance is eye height minus `8 × (h + h²/4)`, where h is the interpolated swell in metres. one cell is 12.5 cm.

| measured in the 120 hz run | what happens |
| --- | --- |
| about 1.45 s | the eye crosses the moving crest on the way in |
| near the middle | maximum depth below the local surface reaches 2.83 m |
| about 6.32 s | the lens emerges with a brief sheet of draining water |
| 8 s | the regular camera takes over. the ocean clock keeps advancing |

within five cells of the surface, the app traces both sides. each ray gets a second wave sample near the lens, so the boundary slopes and rolls across the picture. the two virtual ray origins stay on their respective sides. the listener stays at the physical eye. a separate [film pass](../src/film.hex) uses the live ripple gradients to bend the image. its displacement grows with squared drainage time while the effect fades. this approximates a wet optical surface. it omits a full solution for adhesion and individual rivulets. [tatarchuk’s work on water on glass](https://advances.realtimerendering.com/s2006/Tatarchuk-Rain.pdf#page=51) describes the fuller model.

## looking up

* [under](../src/under.hex) traces the underside of the same displaced waves. at a hit it evaluates `k = 1 − n²(1 − cos² θ)` with n = 4/3. a level interface gives a critical angle of about 48.6° from the normal. the moving normals break up the boundary between transmitted sky and internal reflection. the shader softens that boundary and samples the drifting cloud deck in the refracted direction. see [snell’s window in wavy water](https://pubmed.ncbi.nlm.nih.gov/25967842/) and [measurements of underwater radiance](https://agupubs.onlinelibrary.wiley.com/doi/full/10.1029/2011JC007275).
* red loses contrast sooner than green and blue. this follows [noaa’s account of color in water](https://oceanexplorer.noaa.gov/wp-content/uploads/2025/04/light-and-color-fact-sheet.pdf). the channel weights, ambient colors and rational transmission curve are tuned for this scene. they have no calibration to a particular coast.
* [focus](../src/focus.hex) estimates where waves concentrate light from local curvature, crest shadow and foam. eight samples along the viewing ray accumulate scattered light from that changing field. moon phase controls the direct contribution. the approximation follows the principles behind [caustics](https://developer.nvidia.com/gpugems/gpugems/part-i-natural-effects/chapter-2-rendering-water-caustics) and [underwater light shafts](https://jtessen.people.clemson.edu/gilligan/html/UnderwaterGodRaysfromaCustomVolumeRenderer.pdf).
* [plume](../src/plume.hex) projects seven groups of bubbles from fixed world seeds. small bubbles are more numerous, large ones rise faster and each group spreads near the top. this is inspired by [measurements of breaking waves](https://www.nature.com/articles/nature00967) and [how ocean bubble populations evolve](https://os.copernicus.org/articles/18/565/2022/os-18-565-2022.html). the emitter locations, particle counts, drift and brightness are tuned. the engine reconstructs their paths analytically on every seek.

## what reaches each ear

[earline](../src/earline.hex) samples the same moving wave at two offsets along the camera’s right axis. each offset is 0.7 grid cells, or 8.75 cm, following [brown and duda’s spherical-head approximation](https://www.ee.columbia.edu/~dpwe/papers/BrownD98-binsynth.pdf). when submerged, the spatial delay difference for the 16 breaking patches shrinks by a factor of 340/1500 using [noaa’s approximate propagation speeds](https://oceanservice.noaa.gov/facts/sound.html). head shadow softens too. each ear has its own seal and release.

[wetmix](../src/wetmix.hex) processes the existing [positioned surf](../src/space.hex) one sample at a time at 48 khz. [franz’s splash experiments](https://dome.mit.edu/server/api/core/bitstreams/b07e698c-bd3c-4cf3-b360-b8170b11e2a2/content) distinguish the initial pressure impulse from the subsequent ringing of entrained air. those are separate paths here.

| layer | implementation and tuning |
| --- | --- |
| contact | for signed clearance g in cells, contact strength is `max(0, 1 − (g/2)²)²`. its fifth power gives the short pressure front. forward and reverse playback swap the entry and exit accents. |
| impact and spray | the ears share low-frequency excitation. independent sources shape each side’s spray into short bursts. entry favors pressure and exit favors higher-frequency spray. |
| underwater bed | the positioned surf fades into a low-pass copy. the coefficient 0.035 gives a corner near 272 hz. [human underwater hearing research](https://pubmed.ncbi.nlm.nih.gov/15699733/) motivates a change in timbre and localization. the cutoff and gain are listening choices. |
| bubbles | four damped resonators per ear receive sparse impulses. each selects one of four pitches in its band. the coefficient moves during the decay to create a short upward chirp. the pitch range of 271–3,860 hz corresponds roughly to radii of 12.2–0.85 mm under [the minnaert approximation](https://www.nature.com/articles/s41378-024-00804-3). |
| release | pressure, spray and bubbles decay on different time scales. sample ramps also cover mute, pause, skip and rapid replay. the normal surface path bypasses the extra mix after its tail closes. |

the resonator recurrence uses `y = 2r cos(2πf/48000) y₁ − r² y₂ + excitation`. the table stores squared pole radii and the target coefficients. the tests check the poles at both ends of every pitch sweep. [harmonic fluids](https://www.cs.cornell.edu/projects/HarmonicFluids/harmonicfluids.pdf) and [complex acoustic bubbles](https://research.cs.cornell.edu/Sound/bubbles/) explain the acoustic basis. the small oscillator bank represents a population. individual visual bubbles do not have assigned audio voices.

the result is a stereo listening approximation. it omits individual ear anatomy, bone conduction, multiple scattering and [full coupling between bubbles](https://graphics.stanford.edu/papers/coupledbubbles/). reverse playback reverses source excitation and water motion. filter history, ear delays and decays continue in listening time, so a reversed pass will differ from an audio recording played backward.

## reproduction

run from the repository root after a build. the last two commands use ffmpeg tools only for listening and independent metering.

```sh
out/test --dive-stress
out/test --dive-audio 120 | ffplay -nodisp -autoexit -f f32le -ar 48000 -ch_layout stereo -i -
out/test --dive-audio 60 --reverse | ffmpeg -f f32le -ar 48000 -ac 2 -i - -af ebur128=peak=true -f null -
```

[the dive checks](../helpers/tests/dive.hpp) compare 963 camera samples with an independent cubic equation, test both sides of a sloping wave, and compare output across irregular audio block boundaries. they check the image at home, after a seek, in daylight, in twilight and by moonlight. the extended run matched all 961 forward and reverse frame hashes at 120 steps per second, including both endpoints.

the local 120 hz forward run measured rms amplitudes of 0.0187 in air, 0.0587 entering, 0.0141 at depth and 0.0389 exiting. the right and left probes crossed at 1.4500 and 1.4583 seconds and both emerged at 6.3167 seconds. across 30, 60 and 120 hz in both directions the largest measured true peak was −7.7 dbtp. these are digital test levels. listening volume and device latency depend on the output system.
