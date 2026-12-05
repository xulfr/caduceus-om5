# OM-5 Mark II colour profile shelf

Build a self-contained interactive preview with Python 3 and Zig 0.13:

    python tools/shelf/build.py shelf.html

Open the result in a browser. The preview starts on Colour Profile 1. Use INFO to open the shelf. The arrows turn the dial, OK applies, MENU cancels and half-press returns to the shooting stand-in. Keyboard equivalents are I, left/right, Enter, Escape and Space. Append `?panel` to the URL to render at the existing camera surface's position and size. Both layouts use the same C controller, bank adapter and cassette drawing code. Reloading clears the six simulated shooting slots.

## What the photographer sees

The large title and centre cassette always describe the browsing selection. The status line names the look still applied to the shooting slot. The slot number stays in the header even when browsing wraps. The jacket's large numeral comes from its name when possible. The small serial and footer give the bank position. A single look has no neighbours. A two-look bank shows its neighbour exactly once.

The full layout moves the jackets over 145 ms. OK, MENU and shutter act immediately during travel. Reduced-motion mode and the compact layout change selection in one frame. A monochrome library can reuse these silhouettes, numerals, and text states with silver jackets and a different slot title. OM5F v1 carries no colour/mono family field.

Open with `?retry` (or `?panel&retry`) to simulate the first OK being rejected. The highlighted look stays in place. Press OK again to apply or MENU to leave. Hiding the browser tab releases the shelf and discards its selection.

## Edit a profile

In Picture Mode choose one of the three Colour or three Monochrome profiles and press **Edit profile**. Pick an instrument, then its channel or adjustment. **Reset adjustment** restores that field to the applied look or the neutral starting profile. **Apply to profile** keeps the whole draft in the current simulated slot. Cancel, Escape, half-press and loss of visibility discard it. Applying a shelf cassette replaces the colour slot's edits, including optional settings.

| Family | Instruments in the interactive shelf preview |
|---|---|
| Colour | Twelve-sector saturation, hue and lightness; five-band tone; three RGB curves; RGB hue/strength mix; shadow/highlight tint and balance; two-axis WB; shading, sharpness and contrast |
| Monochrome | Eight-filter ring plus None and level, tone, grain, toning, shading, sharpness and contrast |

The browser seeds colour drafts from the applied OM5F record where it has fields. Optional controls start neutral. Tone lines illustrate the controls; the settings service must supply the measured response. Monochrome tone swatches and grain textures are design samples. The filter-level range and toning choices are provisional. Per-slot memory clears on reload. This preview exercises the editing workflow; OMKit input, JPEG effects and persistent storage still need adapters. The colour import format has no monochrome records.

## Profile editors

Build the adjustable nine-panel proof sheet with the same toolchain:

    python tools/shelf/build.py --editors editors.html

The graphs cover the colour wheel, tone and RGB curves, colour mix, split toning, white balance, shading, sharpness and contrast. A solid pointer shows a scalar's current value and a hollow marker shows its reset value. The portable renderer consumes typed editor values and emits paths and text through two callbacks. The browser supplies example data and draws the output.

## OMKit handoff

The [camera needs list](CAMERA-NEEDS.md) specifies event ownership, display leases, library identity, cancellation and confirmed apply for roadmap phase 6. The legacy camera integration is preserved in the branch history at `6843c81`. Current development uses portable sources and host previews. OMKit integration and physical-camera validation are pending.
