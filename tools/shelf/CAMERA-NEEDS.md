# What the OMKit shelf needs from the camera

For the OM-5 Mark II, the first useful milestone is one round trip. Highlight Colour Profile 2, press INFO, browse past two looks, apply one with OK, and return to the same Picture Mode row. The next shot must use that recipe. Repeating the visit and leaving with MENU or half-press must preserve it.

## Input and ownership

| Situation | Input | Contract with the UI service |
|---|---|---|
| Stock Picture Mode strip | Dial or arrows | Native navigation owns these. Passing a profile never opens the shelf. |
| Supported colour slot on the strip | INFO down | Offer the shelf the logical target, family, available library and drawing area. Show the browse hint only when the visit can be offered. If another owner holds the display or there are no eligible looks, leave the native screen usable. |
| Shelf open | Main or rear dial, left/right | Deliver signed detents in order. Wrap the visible library and update the highlight only. One entry stays still; a two-entry shelf shows the other cassette once. Accelerated input can coalesce frames, preserving the final index. |
| Shelf open | OK down | Submit the highlighted resolved recipe to the captured target once. Keep the selection on failure and let the user retry or cancel. Suppress the matching release/long-press from acting on the underlying screen. |
| Shelf open | MENU down | Discard the visit, clear the overlay, restore focus to its original Picture Mode item. The same press must not also open the native menu. |
| Shelf or draft open | Shutter half/full press | Release input and drawing immediately and let the shooting action continue. Finishing an animation must never delay a shot. |
| Any modal view | Native navigation away, timeout, sleep, card removal, module disable or owner loss | Invalidate the visit, discard its draft and stop pending paints. Release once. A late event from the old visit must not affect the next one. Wake and return start on the native screen. |

Route editorial input only while the module owns the visit. An editor needs both the axis/channel and its current value. Preserve independent dial dimensions for colour mix and WB. Present native limits, steps and the actual reset target. On the wheel retain all-colours and no-selection states. A tone-curve frame needs its channel and sampled curve; the settings service owns the conversion from recipe to plotted response.

## Drawing and release

- **Compact shelf.** Request a 256 × 256 logical surface. The shelf paints y=0..195 so the native reset hint has room. Existing E148 measurements place the legacy panel around (420,112) on a 720 × 480 screen. OMKit should return its drawable rectangle, orientation, clip and native occlusions at runtime.
- **Full shelf.** The 720 × 480 layout is an optional presentation when the service grants the full display. Fall back to the compact layout when only the panel is available. If neither fits, release the claim. Avoid scaling the full layout down until its labels become illegible.
- **Rendering.** The shelf needs rounded boxes, horizontal fades, ellipses and baseline-aligned text. The editors use filled or stroked paths and text on a 256 × 256 logical canvas. The adapter owns fonts, clipping, transforms, batching, frame presentation and resource lifetime. Keep skin colours separate from the hues that encode the recipe.
- **Frame ownership.** Acquire after explicit entry, before consuming navigation. A frame uses one immutable snapshot. Drawing callbacks consume path/text buffers synchronously or copy them. A stale redraw after release is dropped. Restore the native display and clear derived surfaces on every exit; check both LCD and EVF on hardware.

## Banks, targets and apply

| Service responsibility | What the shelf receives or requests |
|---|---|
| Discover targets | A logical target handle, family, display number and supported features. The adapter can back it with a virtual profile on Natural (model A) or native profile storage (model B). Target count and availability come from the provider. |
| Open a library | An immutable, family-filtered view with a generation and stable record identities. The first browser fixture reads a validated legacy OM5F v1 bank (1–10 records). Keep it pinned for the visit or invalidate the visit when replaced. |
| Read the applied state | The applied name and resolved recipe separately from the cursor. A missing library entry still has an applied name. Equal labels alone cannot establish identity. Reorder, replacement and duplicate labels must never reset the wrong look. |
| Apply to Profile | Confirm the visit, target, capability set and bank generation are still current. Apply the resolved supported colour sectors, tone and scalar controls, and optional WB shift as one logical operation. Confirm success only after the target accepts the complete recipe. On failure preserve the previous usable profile and return an actionable error. |
| Save as New Look (later) | Store a resolved copy in the camera-owned user library. Retain the previous valid library on a failed write. A LookLab export replaces only its imported bank. Saving a look and applying it are separate actions. |
| Optional effects | Advertise grain, halation or other effects with their actual parameters, ranges and preview/capture support. Hide unavailable controls. Raw cube import, composition and fitting belong to LookLab. Give the camera the resolved result. |

The portable controller never needs a native setting ID, file handle, firmware address or the identity of the underlying Picture Mode. The adapter owns persistence and write ordering. The preview keeps assignments in RAM; its successful apply is a host simulation.

## Phase 6 host results and service sizing

The proposed G3 service can replay the compact shelf and every profile instrument with path records alone. The browser now replays those exact bytes. Each frame has the 64-byte CANI header, followed by little-endian records with four-byte segment padding and absolute quarter-pixel points. Stroke width is an IEEE-754 pixel value. Glyph contours use the existing roll font and share one nonzero fill per glyph, including its counters. Camera replay needs the 256 × 256 origin without the FILMLOOK cassette lift. The 720 × 480 preview remains a separate host presentation.

**Allow 320 records and 65,536 bytes per complete frame** as a first integration budget. The proposed 256 records / 24 KiB misses both dimensions. Two 64 KiB buffers require 128 KiB before bookkeeping. These are observed workloads with headroom, not a camera memory reservation. Reject an oversized frame as a whole and retain the last accepted frame for the current visit.

| Frame | Peak records | Peak bytes including header |
|---|---:|---:|
| Compact shelf, released bank | 254 | 34,608 |
| Compact shelf, 12-character stress names | 262 | 54,828 |
| Colour wheel | 91 | 10,848 |
| Tone curve | 34 | 3,784 |
| RGB curves | 35 | 4,196 |
| Colour mix | 35 | 6,120 |
| Split toning | 129 | 10,072 |
| White balance | 259 | 14,732 |
| Shading | 31 | 6,304 |
| Sharpness | 33 | 6,676 |
| Contrast | 32 | 5,924 |
| Monochrome filter | 27 | 3,216 |
| Monochrome grain | 15 | 4,228 |
| Monochrome toning | 12 | 1,604 |

Reproduce with `python tools/shelf/measure.py`. It compiles the host C adapter, walks the released bank, and draws a synthetic shelf of three cassettes named with twelve copies of the most expensive allowed outline glyph. The same name also occupies the applied-name label. Editor samples cover channels, axes, neutral and extreme adjustments, independent reset markers, and wheel all/no-selection. Peaks in each column are independent. Each frame is decoded separately to check headers, operations, point counts, padding and coordinates. These samples do not establish an exhaustive bound on all future scenes.

**Visit lifecycle.** The native strip opens with INFO on CP1–3. Accepted visits receive a nonzero generation. Both dials deliver signed steps, either arrow moves once, and OK commits synchronously. Keep ownership of the matching OK hold/release or MENU release even when the press has just closed the view. S1, screen leave, sleep and module stop revoke the generation. A delayed key, draw or end for that generation cannot change a later visit.

**Apply.** One accepted OK submits 17 signed setting values in one call. They are the twelve saturations, contrast, sharpness and tone in highlights/midtones/shadows order. When the look includes WB, read the current mode (1578) during the press, find its position in CADWB's mode table, and append both shifts to the same call. An unknown mode rejects that apply. A look without WB leaves both shift cells alone. The fake checks all entries before changing any and advances the applied record only after success. Hue/lightness belong to CADCOLOR's ISP state after confirmation. Shading and editor draft extensions have no cell in this transaction. The photo response and persistent module store are outside the host test.

## Phase 6 acceptance

1. Run the same event trace with a fake virtual-profile adapter and a fake native-slot adapter. Compare candidate, applied recipe, target, render ownership and write count after each event.
2. Exercise unsupported slot, empty bank, busy display, duplicate names, replacement during a visit, failed apply plus retry, repeated OK, sleep and shutter during a pending redraw.
3. In OM-Emu verify focus return, confirmed recipe values and clean release through the module boundary. On the camera verify clipping, LCD/EVF transitions, shot latency and resulting JPEG controls. Track host, emulator and camera results separately.
