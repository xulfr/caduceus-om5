# Can Studio preview a recipe on a photo's RAW? (E148 1.1)

2026-12-27. The owner's idea: in Studio's photo preview, develop the RAW again with the recipe, in place of laying the recipe over the
finished JPEG. A study, no code. All of it is *static* reading (runtime addresses) unless marked. **Nothing here has run on a camera or in OM-Emu.**
Follows [the camera's RAW Data Edit](OM5II-RAW-EDIT-PROFILES-2026-12-27.md) (branch `claude/project-thread-lh8t9v`) and D118 / D119 of
branch `claude/project-thread-3d7fuz` (a saved JPEG in Studio).

## Answer

- **In Play: yes, by the route that is built.** The RAW Data Edit's preview is already a development of the RAW with the recipe.
- **Inside Studio (shooting mode, Live View behind): no blocker found, not proven.** The tasks involved do not look at the camera's mode where read.
  The open point is memory while Live View runs.
- Speed is not known. There is no small, quick development on this path: each preview is a full one.

## What a preview is

- `play_edit_raw_edit` `0x614ce3ce` (the play task's commands 0x92..0x94): fills S (`0x614ce7d9`), sends the job (`0x614de0e3`, a1 = 1: command
  `0x1003` to the task at `0x60041882`, and waits for its answer), then scales the result (`0x614d5742`) from 5184 x 3888 to the
  size of `0x6042ac6b` / `0x6042ac7f` at index 3: 1920 x 1440 for 4:3. The 5184 x 3888 are constants there.
- It does not read the card. The RAW is loaded once, before (`play_load_raw_load_prim_raw` `0x614dbfa0`): 32,798,208 bytes and a header of
  66,560. So a change of recipe costs one development and one scaling, not a file read.
- One preview at a time; the edit takes no request before the last is answered.
- The play task (`0x614c9153`) sets itself up once and then waits on its queue (`0x60041872`) for ever: no picture mode or application is asked there.

## Memory

The buffer names are the firmware's (`BUFF_MEMORY_*`, `IMGBUFF_ALOC_*`); pools are set up at `0x60413751..` and `0x60413d49`, table `0x6057d514`.
Addresses in the cached window.

| What | Pool | Where | Size |
|---|---|---|---|
| Play's RAW, normally | 1 PLAYWORK | `0x683a26c0`..`0x6b4c6f40` | 49.1 MB |
| Shooting's files on their way to the card | 3 RECFILE | `0x644a3ec0`..`0x6a463ec0` | 95.8 MB |
| play buffer of kind 13, its RAW | 0x22 RECORDING_PLAYWORK | `0x6ac1b940`..`0x6e5b9140` | 57.6 MB |
| Play's picture, normally | 0x2200 PLAY_YC | from `0x75f40600` | 95.3 MB each |
| Shooting's RAW frames; kind 13's picture (0x5E00 PLAY_RECORDING_YC has the same descriptor) | 0x0000 PRIM | from `0x70000000`, 19 entries (the count is an inference) | 31.3 MB each |

- **Play's normal buffers overlap shooting's**: PLAYWORK lies over RECFILE, PLAY_YC over PRIM. A RAW loaded that way in shooting mode could land in a
  photo that is still being written. This route must not be used in Studio.
- **Kind 13** (`0x6030d26b` with d0 = 13; `playbuff_alloc` `0x60827d48` kind `0xD00`) has a RAW pool clear of RECFILE and takes its picture from PRIM's own
  allocator. Its one caller, `openRawEditWifiReq` `0x60955479` ("USB_RAW_EDIT"), is the camera's RAW editing for a computer, which loads one RAW and
  develops it on request (`play_edit_raw_edit_send_pc` `0x614ce6fe`, command `0x1013`). That runs in the GUI's PC application, so it is not evidence that it works beside Live View.
- Pool 0x22 still overlaps PLAYWORK's end, so it is not for use while Play has a RAW. Who else writes in `0x6ac1b940`..`0x6e5b9140` in shooting mode is not read.
- A photo taken while a RAW is held needs PRIM buffers too. How many a burst needs, and what happens when some are taken, is not read.

## What would show

| | In the development | On the preview |
|---|---|---|
| No old look underneath | yes: S is filled anew | yes |
| White balance | yes: kind, preset, Kelvin, custom, shifts are in S (*emulator*, the earlier note) | yes, where the photo is not clipped |
| Glow, halation | expected, by `core.stills_fx` (reaches it: *static*) | yes, they are wide |
| Clarity | expected, the same way | yes, a little weaker when small |
| Grain | yes: OMKit's docs have it on a RAW edit from the camera | **mostly lost**: full size is 2.7 times the preview's width, 8.1 times the 640 of Studio's picture. It needs a 1:1 cut-out |
| Sharpness | yes | mostly lost, as grain |

The full-size picture is in memory after each development, so a 1:1 cut-out needs no second one.

## Time

- Not measured. Effects in RAW alone held a still for 744 ms on the camera (owner's log 2026-12-22, card 0039: Bloom, lens blur; that is work on top
  of the development). A guess for a whole preview: around one second, longer with those effects.
- So the JPEG preview while a dial turns and the RAW when it rests is the right shape. A turn during a development waits for it to end.
- The first RAW preview of a photo also waits for the file to be read from the card.

## Two ways to build it

1. **Studio's tools over Play's RAW Data Edit.** Known buffers, no Live View beside it, and its result can be saved as a JPEG. The work is drawing:
   Studio's screens are drawn in shooting mode today.
2. **In Studio.** Load the RAW into a buffer of kind 13, develop, hand the picture to `core.photo` as the texture. Smaller change for the user, but
   needs the camera to say that it can live beside Live View. The RAW must be given up on a half-press and when Studio closes.

## Order

1. The Play card (steps 18 to 24 of its CAMERA-TRIAL.md): seconds per preview, colours, effects. If a preview takes many seconds, stop here.
2. A debug card that, in Studio, loads one RAW as kind 13 and develops it once, logging addresses, times and answers. It writes nothing to the
   card but the log. Before it: read who uses pool 0x22 and PRIM in shooting mode.
3. Then the feature.

RAW + JPEG pairs only (or RAW alone). JPEG-only photos keep today's preview. High Res Shot files take other buffers (kinds 5 and 15) and are left out.
