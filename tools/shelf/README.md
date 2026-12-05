# OM-5 Mark II colour profile shelf

Build a self-contained interactive preview with Python 3 and Zig 0.13:

    python tools/shelf/build.py shelf.html

Open the result in a browser. The preview starts on Colour Profile 1. Use INFO to open the shelf. The arrows turn the dial, OK applies, MENU cancels and half-press returns to the shooting stand-in. Keyboard equivalents are I, left/right, Enter, Escape and Space. Append `?panel` to the URL to render at the existing camera surface's position and size. Both layouts use the same C controller, bank adapter and cassette drawing code. Reloading clears the three simulated shooting slots.

## What the photographer sees

The large title and centre cassette always describe the browsing selection. The status line names the look still applied to the shooting slot. The slot number stays in the header even when browsing wraps. The jacket's large numeral comes from its name when possible. The small serial and footer give the bank position. A single look has no neighbours. A two-look bank shows its neighbour exactly once.

The full layout moves the jackets over 145 ms. OK, MENU and shutter act immediately during travel. Reduced-motion mode and the compact layout change selection in one frame. A monochrome library can reuse these silhouettes, numerals, and text states with silver jackets and a different slot title. OM5F v1 carries no colour/mono family field.

## Camera integration status

`firmware/om5ii/cardblock/c/shelf/` is freestanding C. The release build still uses the existing Picture Mode roll and INFO action. The browser supplies the four drawing primitives, a stand-in Picture Mode row and an in-memory slot writer. It reads the bundled dev3 bank at build time. Its text metrics and gradients reflect the browser backend.

For the first camera integration, use the compact layout. The camera's existing GPU surface is 256 × 256, under the native OSD. The compact artwork occupies y=0..195. The larger layout needs separately verified display ownership. No loader change is needed for host development.

- On explicit INFO entry, pass the validated bank, current Color Profile slot and verified applied index to the shelf. Keep the same bank alive for the visit. The renderer accepts the separately retained applied name even when that record no longer exists in the bank.
- Dispatch shelf input only while the modal owns it. OK returns an apply request. Use the highlighted record's index and call `shelf_applied` after the slot writer succeeds. MENU must restore native focus and half-press must reach the shooting task. Verify teardown on native timeout and page changes.
- Test an emulator event trace covering open, repeated dial, apply, reopen, cancel and shutter. Check the slot cells before and after each path. On hardware check native OSD overlap, type size, redraw latency and shooting return.
- The retained RAM record supports exact matching and detects ambiguous identical copies. Persistent user saves, edited-slot flags, saved-look browsing, the editing surface and LookLab exchange remain future work. The preview does not write camera media.
