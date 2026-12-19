# ocean engine

each group of eight hex digits is one aarch64 instruction word. read left to right. the first word in a file is the entry point. text after a hash is a comment. for example, `d65f03c0` returns to the caller. its four bytes in the executable are `c0 03 5f d6`.

## entry points

| source | inputs and output |
| --- | --- |
| [circle.hex](circle.hex) | x0 receives pairs of floats, w1 is the count, d0 and d1 supply the step rotation. generates both angular lookup tables. |
| [lunar.hex](lunar.hex) | x0 receives the near side of the moon at six scales. x1 points to the 1024 × 512 luma samples, x2 to the unit circle and x3 to a cleared array of 128 × 128 sums and counts. |
| [spectrum.hex](spectrum.hex) | x0 receives the physical modes, x1 supplies wave indices, w2 their count, x3 the dispersion constants. s0 and s1 select scale and amplitude. |
| [cloud.hex](cloud.hex) | x0 receives the integrated density and illumination of 16 cloud layers. x1 supplies scratch storage, w2 the seed and s0 the noise scale. |
| [atmosphere.hex](atmosphere.hex) | x0 is the current palette and s0 the eye height in grid cells. estimates scattering by molecules and aerosols and adjusts sky, disk and cloud light. |
| [lunation.hex](lunation.hex) | with x1 null, advance the phase state at x0 by one eighth turn. otherwise x0 holds the palette, x1 the unit circle, d0 signed time, s1 selected phase offset in turns and d2 the mean lunar period in seconds. |
| [gesture.hex](gesture.hex) | x0 holds pending motion, w1 selects the action, s0 and s1 carry input. s2 is focal scale for drag or elapsed seconds for damping. s3 is viewport height. writes five orbit deltas and returns activity in w0. |
| [camera.hex](camera.hex) | x0 is the camera, x1 the unit circle, s0…s6 the orbit, pan, dolly, eye and viewport values. updates the camera in place. |
| [aim.hex](aim.hex) | x0 receives the destination heading and pitch, x1 is the light palette, x2 the unit circle and s0 the angle scale. two quarter-circle searches and a residual correction center the current light. |
| [home.hex](home.hex) | x0 receives the pose, x1 is the saved start, x2 the original destination, x3 the eye output and x4 the target eye setting and travel duration. x5 is null for reset or points to a pose with the live light angles at indices 17 and 18. s0 is elapsed wall time, s1 the departure eye setting. w0 reports remaining travel. |
| [coarse.hex](coarse.hex) | x0 is a wrapped surface, x1 receives the reduced surface and w2 is the output dimension. averages 4 × 4 blocks of height, slope and foam, then duplicates both borders. |
| [lens.hex](lens.hex) | x0 holds the camera. w1 and w2 are pixel dimensions, w3 the horizontal step, x4 the lunar atlas, x5 the output mip pair, x6 the sky parameters, d0 signed ocean time. prepares projection and cloud coordinates once per frame. |
| [capillary.hex](capillary.hex) | x0 receives two groups of six four-lane vectors, x1 holds eight wind waves, x2 the dispersion constants and d0 signed time. produces the wave directions, phases, filter scales and derivatives for close water. |
| [time.hex](time.hex) | d0 is signed ocean time in seconds, d1 elapsed seconds and w0 the rate of −1, 0 or +1. returns updated time in d0. |
| [scrub.hex](scrub.hex) | d0 is the dive clock, d1 signed movement, d2 the distance for one whole dive. returns a time in the closed interval from 0 to 8 seconds. |
| [dive.hex](dive.hex) | x0 starts at the home pose. x1 supplies padded cubic keys, x2 receives the dive state, s0 selects the time. writes pitch, heading and magnification into the pose. |
| [waterline.hex](waterline.hex) | x0 is the pose, x1 the swell, x2 the dive state, x3 the full light palette. sets the eye and the two ray origins. w0 selects air, split or underwater tracing. |
| [focus.hex](focus.hex) | x0 starts a swell row, x1 receives 257 light weights including the seam, x2 supplies the illuminated fraction. |
| [under.hex](under.hex) | x0 is the wave field, x1 receives vertices, w2 and w3 select width and scanline. x4…x7 supply the light, ripples, projection and dive state. samples refracted sky, underside, shadows and scattered light. |
| [plume.hex](plume.hex) | x0 is the vertex grid, x1 the lens, x2 the dive state, w3…w5 columns, rows and vertical step. x6 supplies the swell, x7 a 20-float emitter, s0 the night weight. projects world-space bubbles into submerged vertices. |
| [film.hex](film.hex) | x0 is an immutable grid, x1 a separate output row, w2…w4 the grid size and row index. x5…x7 supply the lens, dive state and ripples. s0 is vertical spacing. refracts both vertex vectors together. |
| [phase.hex](phase.hex) | x0 receives complex wave coefficients. x1 supplies the spectrum, x2 the unit circle, w3 the component count and d0 signed double-precision ocean time. |
| [fft.hex](fft.hex) | x0 is a block of complex values, x1 the twiddle factors and x2 the byte stride. performs an in-place 256-point transform. |
| [transpose.hex](transpose.hex) | x0 is the input tile and x1 the transposed output. |
| [epoch.hex](epoch.hex) | d0 is signed time. writes the fraction to x0 and the preceding 16 hz sample time to x1. returns the signed tick index in x0. |
| [wake.hex](wake.hex) | x0 points to 32 byte grids ordered newest first. x1 receives foam strength and slope. w2 and w3 select the first site and number of sites. s0 is 255. |
| [slopes.hex](slopes.hex) | x0…x2 are three rows, x3 the output and w4 the mode. 0 combines swell and the x5 envelope at fraction s0. 1 computes ripples. 2 writes crest bytes scaled by s0. |
| [light.hex](light.hex) | x0 is the swell grid, x1 the visibility row, w2 the row number, x3 the output height and horizontal difference pairs and s0 the height increment toward the light. four comparisons soften crest shadows. |
| [dusk.hex](dusk.hex) | s0 and s1 are the starting and target night weights. s2 and s3 are elapsed and total wall seconds. returns the eased mix in s0. |
| [palette.hex](palette.hex) | x0 receives 84 floats, x1 supplies morning, x2 moonlight, x3 twilight accents and s0 the night weight. normalizes the light direction and projects the disk. |
| [lod.hex](lod.hex) | x0 receives sample heights, x1 the row mapping, x2 the camera, w3 the image height and w4 the base step. w5 selects uniform rows while the underwater or lens pass needs them. w0 returns the row count. |
| [budget.hex](budget.hex) | w0 holds the current sampling level, w1 and w2 the limits, x3 the count of quiet windows. s0 and s1 are average and 95th-percentile frame times as fractions of the display period. returns the next level in w0. |
| [draw.hex](draw.hex) | x0 is the swell field, x1 receives samples, w2 and w3 are count and row, x4…x6 are palette, ripples and camera. a count of zero samples the light through the clouds once for the glitter pass. sky vertices carry projected disk and star coordinates. |
| [spindrift.hex](spindrift.hex) | x0 starts a stripe of vertices and x1 holds the pixel height of each sample row. w2…w4 are the full row width, row count and stripe width. s0 is the current foam radiance. |
| [shade.hex](shade.hex) | x0 and x1 are neighboring sample rows, x2 receives pixels, w3 is width, w4 step, x5 palette, w6 the hdr flag and x7 the mip pair. s0 is row weight and s1 focal length in pixels. shades foam, glints, lunar detail and stars in groups of four. |
| [surf.hex](surf.hex) | x0 is the noise and filter state, x1 receives floating-point audio, w2 is the sample count, w3 the reverse flag, s0 the volume and s1 the eye height in grid cells. the diffuse wash quiets as the camera rises. |
| [listen.hex](listen.hex) | x0 is the camera, x1 the wave field, x2 the world anchors, w4 the count and x5 the acoustic constants. x3 receives left and right gains, two fractional delays, spray and impact for each patch of 8 × 8 wave samples. |
| [space.hex](space.hex) | x0 is a voice, x1 and x2 the stereo buffers, w3 the sample count, x4 the spatial targets, x5 filters, w6 the reverse flag and s0 the volume. varies bubble pitch, smooths spray and impact separately, then mixes both channels with ear delays and head shadow. |
| [earline.hex](earline.hex) | x0 is the listener, x1 the wave field, x2 the dive state. x3 receives two sets of wetness, clearance, agitation and time. x4 holds a private copy of the spatial coefficients. s0 is the ear offset, s1 the fractional reduction in delay. |
| [wetmix.hex](wetmix.hex) | x0 is a persistent ear, x1 the in-place channel, w2 the number of samples. x3 supplies one ear target, x4 the audio table, w5 the audible flag and w6 the reverse flag. |

## data and clocks

the [dive notes](../docs/dive.md) describe the path, dimensions, light transport, ear positions, resonances and tuning. the dive state is 58 floats. entries 0…3 hold eye x, z, height and time. entries 4…7 hold heading, zoom, agitation and direct light. 8…11 hold surface height, wetness, clearance and the submerged ray origin. 12 stores the medium as integer bits. 13…15 cache the refracted light direction. 16…55 are the optical constants, followed by film strength and squared drainage time.

[parameters.json](parameters.json) defines the initial state. [modes.tsv](modes.tsv) contains two sets of fixed wave indices, relative amplitudes and phases. [targets.json](targets.json) lists expected branch destinations as byte offsets in instruction order. [stores.json](stores.json) lists permitted base registers for stores. the verifier checks these declarations without changing the instructions.

the signed ocean clock drives phases and clouds. the foam cache holds 32 consecutive 16 hz grids of 256 × 256 bytes, totaling 2 mib. the host fills missing ticks from the swell spectrum in either direction. the engine reduces them to two endpoint weights per site, then interpolates and adds the current breaking crest. revisiting a time after the entire cache turns over reconstructs the same field.

nearby whitewater follows the displaced swell. two drifting samples of the existing noise field break it into patches and finer filaments. the small detail fades first as the camera pulls back. the highest crests can also throw spray. the fourth water vertex value carries foam up to 1.125 and uses any excess for the projected spray height in pixels, capped at 24. before shading, the spray pass removes that excess and brightens the samples above the crest according to their pixel distance and the available light. each worker writes only within its own columns.

the spray is a screen projection. it does not track separate droplets. the swell still repeats every 32 m, with a longer irregular pattern overlaid on its shading at high camera positions.

camera motion and light transitions use wall time. both evaluate the cubic b = t²(3 − 2t) over clamped progress t. the palette interpolates between morning and moonlight. a twilight accent multiplies [4b(1 − b)]², so its value and slope go to zero at both ends. star opacity rises with the cube of the night weight. the light source changes color and gains lunar detail as the sun gives way to the moon. the horizon, clouds, reflected sky, scattering, sparkle, crest shadows and foam all respond to the same palette.

after the two inverse transforms finish, the renderer reuses the frequency scratch storage for a 256 × 257 grid of height and horizontal difference pairs. the ray marcher reads two pairs per step. each pair already accounts for the wrap from column 255 back to zero. the remaining scratch space holds 64 × 64 and 16 × 16 filtered swell levels with duplicate borders. the ray pass caches the angular footprint factor once per row. it fades the fine slope and foam together, then uses cubic interpolation at projected footprints of 16 to 48 and 48 to 176 ripple cells. the largest footprints receive less direct light to reduce flicker.

## camera state

the first 20 floats give cosine and sine of heading, target x and z, pitch tangent, magnification, pitch cosine and sine, eye x and z, eye height, one turn in table entries, minimum and maximum pitch, minimum and maximum zoom, orbit radius factor, current heading and elevation in table entries, and minimum eye height. one swell cell spans 0.125 m. angles interpolate between adjacent samples on the 65,536-entry circle. both pitch lookups wrap when the camera crosses the horizon.

| zero-based indices | values |
| --- | --- |
| 20…23 | signed time, focal scale, focal length in pixels and reciprocal |
| 24…26 | first ray x, horizontal step and first ray y on the image plane |
| 27…30 | down and forward values at the first scanline, each followed by its increment |
| 31…33 | relative cloud height and horizontal offsets with wind |
| 34…41 | one vertex sampled toward the light. its last component is negative transmission |
| 42…43 | padding for vector loads |
| 44…91 | two groups of four short waves. each group contains x and z frequency, phase, footprint cutoff scale and x and z slope amplitudes |

zoom z ranges from 0.22 to 8. focal scale f = (1 + z) / 2 and orbit radius = home radius × f / z. this splits the action between a dolly and an optical zoom. the starting field of view is about 53° vertically. ray directions use pixel centers and a focal length of f × image height. the same lens sets the screen footprint for water ripples, star profiles and the solar and lunar limbs. drag sensitivity varies inversely with f. each menu rotation stays in degrees.

when centering, the engine chooses the shorter arc to the original light and adds the change in its direction as the palette evolves. this keeps the turn continuous even if the light crosses the point directly behind the camera. the centering path skips the zoom and eye writes so pinch, wheel and middle drag can change the lens during the turn. once both the turn and the current light transition have settled, the camera stays in place.

the apparent cloud deck is 2,048 m above the water. at startup the engine integrates light through 16 layers into a 257 × 257 map. a soft horizon limits stretching, and a rotated finer layer drifts relative to the main deck. the reflection uses the main layer with reduced contrast. stars use a procedural lattice on a stereographic projection. the same projection gives the disk center and the scale corresponding to a radius of 0.00455 radians.

the water body takes the deep color of the palette, lifted slightly on slopes that face the light. green transmission scales with crest height times the sum of squared slope and foam, and needs the light behind the wave. it vanishes in crest shadow, with the sun behind the camera and looking straight down.

the sky uses a compact approximation of atmospheric scattering. the molecular and aerosol columns have scale heights of 8 km and 1.2 km, following [hillaire’s atmosphere model](https://sebh.github.io/publications/egsr2020.pdf#page=3). the engine estimates extinction along the light direction once per frame. the night palette has its own exposure.

the eight shortest waves use the same gravity and surface tension constants as the fourier bands. frequencies are in cycles per metre, amplitudes in metres and phases in turns. these waves perturb the normal only. the filtered slope weight is `max(0, 1 − (2νp)²)²` for frequency ν and estimated footprint p in metres. the weight and its derivative vanish at the two-sample cutoff.

## lunar data

[lroc.pgm](lroc.pgm) contains the grayscale channel decoded with `djpeg -grayscale` from the [1024 × 512 lroc color mosaic](https://assets.science.nasa.gov/content/dam/science/cds/svs/a000000/a004700/a004720/lroc_color_poles_1k.jpg) in [nasa’s cgi moon kit](https://science.nasa.gov/svs/cgi-moon-kit/). credit nasa’s scientific visualization studio, ernie wright (usra), nasa/gsfc/arizona state university. the input jpeg sha-256 is `b246064f217f8d479df78c49c7c8595a8f5fbda008a72fd539978d2e121e0109`. the packer verifies the pgm hash and links the 524,288 samples as `__lroc`.

at startup the engine projects the near hemisphere onto a 128 × 128 disk. it averages the samples per texel, applies an approximate brightness curve and makes successively smaller levels down to 4 × 4. the 21,840 linear samples occupy 87,360 bytes. the shader bilinearly samples two neighboring levels and blends them as the lens changes. the disk edge uses analytic coverage in screen pixels.

the map stays at a fixed orientation. light moves across it using a softened lommel–seeliger model with faint earthshine on the unlit side. one cycle spans the [mean synodic month](https://eclipse.gsfc.nasa.gov/LEsaros/LEperiodicity.html), about 29.53 days of signed ocean time. the phase control adds a separate offset and eases between eight positions. the same angle controls the halo and the direct glint on the water.

## from a word to the app

the [macos host](../helpers/mac) supplies system events, memory, scheduling and display and audio devices. [helpers/tools](../helpers/tools) packs data and checks the source and app. [helpers/tests](../helpers/tests) contains independent reference tests and benchmarks. build products and source maps live in `out`.

the linker places the unmodified words from `out/objects` in sections named after the files. for example, `__camera` contains the bytes from [camera.hex](camera.hex). the host calls the first byte using the native calling convention. `out/decoded.txt` shows each word with a decoded instruction, byte offset and source line.
