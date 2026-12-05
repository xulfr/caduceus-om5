# First OMKit-line camera test (owner, 2026-12-05)

The owner's first camera run of Caduceus on OMKit. Evidence labels as in the spike; **camera (OMKit)** below is the
owner's report plus the log they sent ([CORE.LOG](camera-logs/OMKIT-CAMERA-1-CORE.LOG), three power-ons).

## Package

- Flash: OMKit v0.2.0's own firmware tool, unchanged, on the official 1.1 file (SHA-256 `9de5d77e…d637`); patched
  `E1489999.BIN` 24,903,680 bytes, SHA-256 `548098cd3d62a534360bb9a5385e20e0c79f6d2f477f97ad20c92a3f5c8f990c`
  (made in the session for the owner's camera only; not committed or published).
- Card: `omkit/cards/camera.ini` at commit 69b1d81 (core 1.46 + patches 0001-0006, CREATPRF 1.6, CADPMTO, CADCOLOR with
  the starter `LOOKS.BIN`, CADWB). Zip SHA-256 `c2e0aefadb84e49f60eaaacf8baafa9778d9dd3cc3d464cc1e2238266a1e4950`;
  `CORE.BIN` `3f8289a1…a810`, hashes of every file as in `omkit/expected.json`.
- Before the flash the camera ran a legacy Caduceus build (flashed main **and** resource component 0x101).

## Results (camera (OMKit), owner)

| Check | Result |
|---|---|
| Start, modules | `modules: 4 running, 0 failed`, `ready, api 26` on all three power-ons; core's first line at 1.6-1.8 s (6.2 s on the third start), ready about 0.2-0.4 s later |
| Picture Mode 30 s (CADPMTO, patch 0001) | works (owner) |
| CP1-3 / MONO1-3 on the strip (CREATPRF) | works; restored after power-off (`colour profile 1 restored`) |
| Looks (CADCOLOR, patches 0004, 0005) | INFO stepped CP1 through all 10 looks (`wrote 17 values` each); kept over power-off (`store CADCOLOR: loaded`); visible in the JPEG (owner) |
| Hue / Lightness tables (CADCOLOR, 0002, 0003) | `colour tables on` for CP1, the camera's own on other modes |
| WB per profile (CADWB, patch 0006) | owner set different WB per profile and swapped between them: each came back on its profile and the JPEG followed (owner: "it all works, saved to the JPEG"); records kept over power-off (`store CADWB: loaded version 2`) |
| Freezes, wrong behaviour | none reported |

The G1 open question "does a WB written in the 111 write take effect" is answered for the JPEG: yes (camera (OMKit)); live view was not reported separately.

## Issue: "Picture Profile" label, 33 CREATPRF pictures refused

`CREATPRF: 7 pictures set, 1 not in the module file, 33 failed`, each `code -3`: core's `drv_prof_picture` found the
picture table word not at its stub ("someone else's picture there"). Failed: the 12 mode icons (0x1nn), 6 control panel
(0x3nn), 6 shooting screen (0x4nn) and 9 editor pictures (0x500..508); the 6 menu labels were set. The owner saw
Color Profile 1's row titled "Picture Profile" after moving down the column and back, until moving to CP2 and back.

Cause (static, high confidence): OMKit's update file is the main code only (24.9 MB); the official file is 90.8 MB with
the resource component. The camera therefore still holds the **legacy Caduceus resource component 0x101** (39 icon
aliases at 0x38bc..0x38ee and its column icons), so the table words OMKit expects empty are taken. OMKit requires the
official 1.1 firmware underneath (its install guide); the session's instructions wrongly said the patched file
replaces the legacy flash.

Fix to test: flash the official 1.1 file (restores the stock resource component), then OMKit's patched file again.
Expected: no `picture ... refused` lines and OMKit's own icons and labels. If "Picture Profile" persists after that, it
is in CREATPRF / core (upstream) and needs a trace.

**Follow-up (owner, same day):** after flashing official 1.1 and then OMKit's file again, the profile icons on the strip
changed (OMKit's own now): the legacy resource component was the cause of the refused pictures. "Picture Profile" still
shows after moving down the column and back, and also on stock modes such as i-Enhance, so it is not Caduceus's and
not specific to the profiles: likely OMKit (core or CREATPRF) or the camera itself. Minor; parked (owner). To report
upstream with a trace when OMKit replies.
