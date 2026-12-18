# ocean live · hold that wave

**24 seconds · 3 × 8 · 16:9 · headphones on**

Dive through a breaker. Find a second wave in the sun. Stop it just as its lip tears, circle it in silence, then make it unbreak. Let the same crest form again.

The moon becomes the dot over the **i** in **ocean live**. A short line of hex appears below it. Give people a second to copy it, then let the Astra credit take its place. End on this image.

[Shot list](#the-24-second-cut) · [Capture](#record-the-performance) · [Type](#allo-and-the-moon) · [Sound](#mix-the-water) · [Delivery](#capture-and-finish) · [Credits](#credits)

## the 24-second cut

Both cuts run at 60 fps. Frame ranges include both endpoints. Each file contains all 1,440 frames. The captions, time scale and cursor belong to the film. The water, dive, light, lunar surface and sound come from the engine.

### 00–08 · go under

| Time | Master frames | Picture and hand | Sound and type |
| --- | --- | --- | --- |
| 0.00–0.40 | 0000–0023 | Open 1.05 seconds into the dive. A lip of water climbs across the lens. | Start with spray. Keep the image clear of type. |
| 0.40–4.67 | 0024–0279 | Look up through the bubbles and follow the sun across the underside of the swell. | The splash gives way to a low wash. Let the two ears cross the surface separately. |
| 4.67–6.65 | 0280–0398 | Rise through the split view. The camera clears the surface around 5.26 seconds. | Bring in `spatial audio` as the high hiss returns. Five bars at its right move with the sound. |
| 6.65–8.00 | 0399–0479 | The pointer arcs in from the right and settles below the crest. Pan, then pinch in. | Track the wash across the stereo field. Put an orbiting dot after `orbit controls`. Line up `inspired by three.js` under the first letter. |

### 08–16 · orbit a frozen wave

| Time | Master frames | Picture and hand | Sound and type |
| --- | --- | --- | --- |
| 8.00–9.30 | 0480–0557 | Finish the pinch at 3.12×. Settle on the white fork of foam. | Let the two surges in the engine’s moving surf land with the pinch. |
| 9.30–9.57 | 0558–0573 | Pause. Let both the view and the water hold for 16 frames. | Cut the wash to silence. The clock stops at `10.35s`. |
| 9.57–11.40 | 0574–0683 | Orbit 27.8° to the right. The reflection slides behind the suspended foam. Let the turn settle by 11.17 seconds. | Keep `paused 0×` and the scale still. No clicks or room tone. |
| 11.40–12.80 | 0684–0767 | Lock the viewpoint. The two branches of foam join and sink back into the wave. | `reverse −1×` brings back the surf. The clock unwinds to `08.95s`. |
| 12.80–14.20 | 0768–0851 | Run the same 84 frames forward. The fork opens for a second time. | Switch to `forward +1×`. The scale travels the other way and returns to `10.35s`. |
| 14.20–16.00 | 0852–0959 | Double-click to pull back home. In the edit, give the view 0.96 seconds to settle. Let the pointer drift right and start to follow the sun. | Let the close break fall away. Bring up `hdr sunlight`. |

### 16–24 · turn out the sun

| Time | Master frames | Picture and hand | Sound and type |
| --- | --- | --- | --- |
| 16.00–17.00 | 0960–1019 | Follow the disk as daylight warms and fades. Keep its reflection visible through 0.96 seconds of twilight. | Hold `hdr` in place. Trade `sun` for `moon` as `light` moves over to make room. |
| 17.00–18.95 | 1020–1136 | Pinch toward the half moon. Advance the phase at 17.20 and 18.30. At 4.75×, leave a strip of sea at the foot of the frame. | Clear the caption and bring the surf down. |
| 18.95–20.70 | 1137–1241 | Let `ocean live` settle around the real moon. The camera stays here for the rest of the film. | Bring in three groups of eight hex digits, one after another. Keep the meaning hidden. |
| 20.70–24.00 | 1242–1439 | The hex rises away. Hold the centered title and one-line credit through the final frame. | Let the quiet surf fade out. Only the water and clouds move behind the type. |

## record the performance

**How the film was made.** The local build’s ARM64 words were run in an offscreen macOS capture host. Each shutter sample used the engine’s linear HDR output at 7424 × 4064. Downsample 2× in each dimension, then trim 64 px of overscan from each edge. The picture is 3584 × 1904 inside a 3840 × 2160 canvas, with **128 px of black on every side**. In the 1280 × 720 copy the picture is 1196 × 636 with **42 px of black on every side**. That keeps the matte aligned with the chroma samples. Set the corner radius to 64 px at each delivery size. Use SwiftUI’s `RoundedRectangle(cornerRadius: 64, style: .continuous)` and create the mask separately for each size.

The 1,440 frames combine 6,064 shutter samples. Use two samples for quiet shots and up to ten for fast moves. Motion springs and easing curves drive the camera, captions and macOS arrow. Animate the system pointer image to follow the gestures, including the small correction before the drag. Give each pan, zoom, orbit, reset and light move the same `cubic-bezier(0.416, 0, 0.347, 1)` timing curve. Ease into the move and finish with zero velocity.

**To perform it by hand**, start with daylight and the moon at last quarter. From full moon press `p` six times, then `n` to return to day. Press `r` for home. Keep sound on and time running forward. Trigger the eight-second [dive](dive.md) with `d`. Let the pointer wait outside the frame.

| Source time after pressing d | Gesture |
| --- | --- |
| 0.00–8.00 | Let the dive play through. Start the cut 1.05 seconds into the dive, just before the waterline. |
| 8.27–10.35 | Shift-drag up and slightly left, then pinch in. Aim just below the foam. |
| 10.35–12.45 | Space to pause. Drag right from about 43% to 52% of the image width. Give the hand a slight arc. Tap `v` before resuming. |
| 12.45–15.25 | Space to resume backward. Press `v` at 13.85 to play forward. Double-click at 15.25. |
| 16.87–20.31 | Begin centering the sun. Tap `n` at 17.05. Zoom toward the moving light. Tap `p` at 18.25 and 19.35. |

Use [the app’s controls](../readme.md#controls) for the camera. The orbit is inspired by [three.js OrbitControls](https://threejs.org/docs/pages/OrbitControls.html). Leave click rings off. Keep the hand still during both passes through time so the viewer sees the foam move independently of the camera.

**Finish on the title card.** Leave the last camera pose alone. Extend the simulation through 20.15 seconds of ocean time. Let the water move underneath the lettering until the film ends.

## allo and the moon

Use [Josh Puckett’s Allo](https://github.com/joshpuckett/allo) with optical sizing and tabular figures. Keep the type lowercase. The titles follow the type scale in the Buddy film. The five moving bars borrow the rhythm of the FourierKit launch.

| Role | Allo at 4K | Motion |
| --- | --- | --- |
| Caption | 152 px, weight 585, −0.029 em | Enter from below with a [Motion spring](https://motion.dev/docs/spring) at 0.44 s visual duration and 0.066 bounce. Ease opacity in over 0.274 s and out over 0.295 s. |
| Supporting line | 90–94 px, weight 505–525 | Keep the number slots fixed. Let the ticks move beneath the center mark. |
| Title | 368 px, weight 612, −0.028 em | Scale from 97.5% to full size around the moon. Let the title rise 18 px as it settles. |
| Hidden message | 96 px, weight 465 | Stagger the groups by 45 ms. Rise into the gap below the title, then slide up as the credit arrives. |
| Credit | 124 px, weight 478, −0.022 em | Rise 46 px as the hex clears. Center this one line under the title. Both lines span 1482 px at 4K. |

Give every in-scene caption the same visible left edge. Start each line with type and place its icon, playback rate or scale to the right. Anchor the lowest visible letter, including descenders, one padding width above the bottom edge of the picture. In UHD the lower-left anchor is (256, 1904). At 720p it lands near (85, 635). The clock stays fixed while its digits and ticks change. Keep the text sharp throughout the move. Use a small contact shadow and two wider, softer shadows so the whitecaps can pass behind it.

**Centered title frame**

> ocean live<br>
> arm64 machine code by astra

Remove only the dot above the **i**. At the settled camera angle the real moon is about 54 px across, centered near (2275, 811) in the master. Align the stem under the disk. Preserve the lunar texture, halo and small gap above the stem.

The three hexadecimal groups hide twelve bytes of text. Leave the translation out of the film. The instructions behind the three playback rates live in [time.hex](../src/time.hex#L3).

## mix the water

Use the app’s 48 kHz stereo [dive](../src/wetmix.hex) and [directional surf](../src/space.hex) takes. Keep the stereo pair linked. The water supplies the entire score.

- Preserve the underwater pressure change, bubbles and separate left and right waterline crossings. The first is around 0.40 s and the second around 5.26 s.
- Shape the pan, pinch and pullback with swells from the same wave engine. Track five frequency bands for the animated mark.
- Hold silence from 9.30 through 11.40 s. Bring in the reverse take with the first moving frame. Let the next forward pass return to its original position.
- Ease off the high wash under the moon. Taper the last wash to silence under the title. Check the end on headphones and in mono.
- Aim for −16 LUFS integrated. Check true peak again after AAC compression. Leave at least 1 dB of headroom.

## capture and finish

| Export | Picture | Audio |
| --- | --- | --- |
| `ocean-live-720p60.mp4` | 1280 × 720, 60 fps, H.264, Rec.709 | 48 kHz stereo AAC |
| `ocean-live-4k60-hdr.mp4` | 3840 × 2160, 60 fps, 10-bit HEVC, Rec.2020 PQ | 48 kHz stereo AAC |

Grade the two versions separately from the same linear-light frames. Render the 720p corners at their own size. Keep all 60 frames per second in both exports. Move the MP4 index to the front for streaming.

[X lists a web limit](https://help.x.com/en/using-x/x-videos) of 1920 × 1200 at 40 fps. Both 60 fps cuts exceed that published frame rate. Use a destination that accepts the chosen format.

- Compare master frames 693 and 843. Both should show the same wave at 10.20 s, viewed from the same position.
- Check the pause on mute. The time should stay fixed as the reflection moves behind the crest.
- Inspect the fastest turn for doubling at the sun. At phone width check the scale, the three.js credit and the dot above the **i**.
- Check every side of the picture for even padding. Use the split-water frame at 0.37 s for the cover.
- Check that `d` starts the dive on a fresh build.

## credits

[Chris Tate’s ocean](https://x.com/ctatedev/status/2133621060654309435) and the [Vercel Labs example](https://github.com/vercel-labs/zerolang/tree/76dd636aca9b0675f4dec64482f0ae404f23a678/examples/ocean) inspired the project. Astra wrote the [engine](../readme.md#how-it-was-built) directly in ARM64 hex. The macOS host handles the window and devices. [Zerolang’s decoders checked the instructions](../helpers/tests/readme.md), and native tests cover behavior.

**Shot references** · [dive path](../src/dive.hex#L1) · [waterline](../src/waterline.hex#L1) · [gesture input](../src/gesture.hex#L1) · [pan and zoom](../src/camera.hex#L16) · [stereo surf](../src/space.hex#L23) · [twilight](../src/dusk.hex#L1) · [moon phase and reflection](../src/lunation.hex#L14) · [lunar image credits](../src/readme.md#lunar-data)
