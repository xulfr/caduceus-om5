# A recipe on a photo's own RAW, in Studio (E148 1.1)

2026-12-27, built 2026-12-28 (patch 0058, CADDRV 0.4, CADCOLOR 0.70; [decisions](../omkit3/DECISIONS.md) D121 to D126). Takes the place of
the study of the same name on branch `claude/project-thread-2rho80`, whose memory section was wrong (see "Corrected"). Marks: *static* (read in the
firmware, runtime addresses), *emulator* (OM-Emu with the firmware's own code), *inference*. **Nothing here has run on a camera.**
Builds on [the camera's RAW Data Edit](OM5II-RAW-EDIT-PROFILES-2026-12-27.md).

## The camera's part

- The playback task (`0x614c916f`, *static*) waits on the mailbox in `s16 0x60041872` for ever, in shooting mode too. Messages are 16 bytes
  {reply mailbox, serial, function, argument}, answers 12 bytes {status, serial, argument}. It asks for no picture mode or application where read.
- Function 0, load: {copy of the DCF node, type 6 = RAW, playback memory handle}. Function 2, edit: {u16 +6 the edit's number, +8 the handle};
  `0x92` is RAW Data Edit's preview with Current. Both *static*; sent and received through the firmware's mailboxes in the *emulator*.
- The firmware itself does this in shooting mode: its WiFi service `0x61430422` goes path, DCF index `0x6068c01f`, node `0x6068a31c`, check `0x6068a56f`, playback memory
  `0x60827d48`, message to the task, free `0x614e1c9b`; the multiple exposure's overlay `0x6098cdb9` loads a RAW while shooting (*static*).
- A development (`0x614ce3ce`) fills S by `0x614ce7d9`, sends job `0x1003` to the recorder's queue, the stills' own, and scales the 5184 x 3888 result to 1920 x 1440.
  It cannot be cut short. A load can: `0x614c92e1(1)`, which the task clears as it takes a message (*static*).
- Pictures are 2 bytes a pixel, Y Cb Y Cr, a row padded to 32 pixels (*inference* from the OM-3's, not seen on this camera).

## The memory

- `0x6030d26b` gives the kinds: d0 = 8 is `0x500`, **RAW Data Edit in Play**; d0 = 13 is `0xF00`, the camera's RAW editing for a computer.
- Kind `0x500` (`0x60827f0e`, *static*) takes everything from allocators that shooting uses too, so it cannot overlap a photo being written: a take's slot
  (`0x602bc02e`: a RAW frame, S), the 15,360,000-byte picture and the 66,560-byte header from the files' pool, the full development from the image heap.
  `0x614e1c9b` gives all of it back. *Emulator*, Studio open over Live View: 560 of the image heap's 4096 blocks (72,064 bytes each) and one take gone after
  the taking; after leaving, 4096 of 4096 free, no take, the files' pool whole.
- Pool records: image heap `0xa263fbdc`, files `0xa263fd2c`: +8 a block's bytes, u16 +16 blocks, u16 +80 free ones. Takes: 33 of 20 bytes from `0x620d12b4 + 20`.
- **The danger is the image heap's layout**, u16 `0xa263fbd4` asked for, `0xa263fbd6` in force, flags `0xa263fbd8`. A change (`0x604131dc`) with memory in use sets bit 1 of the
  flags, and until all is free every request of anyone is refused (`0x60413371`, *static*): a still being made would fail. The edit itself asks for layout 1. So
  layout 1 is asked for first, by the route the stills' grain uses (camera-measured there), memory is taken once it is in force, and it is let go last.
  Core makes that change, both ways, only while the heap is whole (+16 = +80; heaps: layout 1 `0xa263fbdc`, the others `0xa263fc30`, table `0x6057d4a8`; in use: `0x60410cfd`).
- The camera may keep a take ready for the next shot (`CapBuf_TakeBuff`, "PREPARES_TAKE_PIC", *inference*), so a take in use is no sign of a photo under way.

## Corrected

The study took d0 = 8 and 13 for kinds one row off and concluded that Play's own memory lies over shooting's (PLAYWORK over RECFILE) and that only the computer's kind was safe.
PLAYWORK is not what RAW Data Edit uses. Do not build on kind 13: nothing speaks for it now.

## Only the camera can say

Seconds for a reading and a development; the colours, the byte order and the effects in the picture; the development beside a running Live View; a photo taken
while one is under way; that the memory comes back each time (the log says `raw photo:` for each step).

The emulator does not run the playback task: `omkit/emu/studio_raw.mjs` takes its messages from the mailbox and answers for it. The window to the image heap is not there
either, so the close-up was seen from other memory.
