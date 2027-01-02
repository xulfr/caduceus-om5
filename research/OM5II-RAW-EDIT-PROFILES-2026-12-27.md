# The camera's RAW Data Edit, and a picture profile in it (E148 1.1)

2026-12-27. For the owner's idea of 2026-12-26: pick a picture in Play, choose a recipe, get a new JPEG made from its RAW in the camera.
Decision and design: `omkit3/DECISIONS.md` D120. Code: `omkit3/ext/caddrv/raw.c`, `rawshot.h`, `omkit3/modules/cadcolor/rawedit.h`.
**Not camera-tested.** Addresses are runtime addresses. Marked: *static* (read in the code), *emulator* (OM-Emu `main` `7b8ada8b`).

## What the camera does

- Play, a RAW, OK, RAW Data Edit, Current / Custom 1 / Custom 2 / ART BKT. "Current" develops the RAW with the camera's present
  settings. It is the normal still development (job type `0x1000`, P+19 = 1), so the ISP tables and `core.stills_fx` reach it (*static*;
  OMKit's docs have grain on a RAW edit from the camera).
- The shooting parameters S of the edit are filled by `0x614ce7d9`, called from `0x614ce471` (start, each preview and its picture),
  `0x614ce696` (ART bracketing) and `0x614ce778` (to a computer). a2 = S, u16 at a3+16 = the kind: 0 Current, 1 and 2 Custom, 4 ART BKT, 7
  pixel shift (*static*).
- A Colour or Monochrome Profile is stored as Natural, so "Current" gave a plain Natural JPEG, whatever recipe was in use. For a recipe on
  Color Creator the mode is the camera's own and S says so already (*static*).
- S for a RAW edit has the same layout as for a photo (`0x614d06ee` does what `0x602c8139` does): mode at `+0x703f`, number `+0x705d`,
  hue saturations `+0x7044`, tone `+0x731d..f`. White balance: `+0x7012` kind (0 auto, 1 preset, 2 custom, 3 Kelvin, 4 underwater), `+0x700e`
  preset code, `+0x7010` Kelvin, `+0x708c` custom number, `+0x706c` / `+0x706e` the shifts. Read by calling the filling on an empty block after each
  value of settings 1578, 1632 and the shifts (*emulator*).

## The screen

- The Yes / No over the preview is class `0x612a161c`; its dials' method is the word `0x612a162c` = `0x60f17b99` (d0: 11 rear, 12 front;
  d1 steps). u16 at the object +200: 223 over Current, 224 over Custom. The stock method moves Yes / No. The front dial counts the other way
  round than on the picture mode screen (*emulator*). `0x612a2f2c` (218) is the screen before it, not this one.
- The edit object: `0x608e2f8f`, table `0x60bb5d70`: +8 end `0x608e3130`, +16 preview `0x608e32e0`, +24 save, +32 start `0x608e35bb`. A preview is asked for
  as `0x60f4f9f3` does when the screen opens; the GUI's common object (`0x60d5a235`) then has 26 at +104 and 0 at +108. The getters `0x608e2f8f`,
  `0x608fef69`, `0x60875492` and `0x60d5a235` have no prologue of their own: `call` with the frame given, never `calls`.
- The heading is the GUI's shared data 202 (448 bytes; get `0x60d42f19`, put `0x60d42f31`). Its first item: u16 type (4 a text by number, 5 the text
  itself from +12), +4 the number (569, "RAW Data Edit"). Putting it with a1 = 1 redraws the heading at once. Replacing the string of 569
  does not redraw it (*emulator*).

## The image allocator

- Mode 1 (large) is needed by a monochrome development, which waits for memory for ever in mode 2 (OMKit's docs, camera), and by core's
  textures. The mode follows the stored picture mode, not S: with the camera on Natural or a Colour Profile it is 2 in Play (*emulator*).
- The plain RAW edit request does not change it. The camera's own play task does so for Image Overlay and RAW to YC: `0x604131dc(1)` before the job
  (`0x614de144`, `0x614de2ff`), `0x604262be` after it (`0x614de2b4`, `0x614de364`), with a RAW loaded (*static*). With memory still in use the switch is
  only noted (u16 `0xa263fbd8`, bit 1) and done when the memory comes back.

## Checked

- `omkit/emu/raw_edit.py`, six cases, whole card on OM-Emu `main`: the dials, headings and requests; S at each step (mode, number,
  allocator 2, 1 and 2 again); the tables on and off; a save, Exit, Reset; the edit with a Colour and with a Monochrome Profile in use.
- Host: `test_raw.c` (S), `test_rawedit.c` (lists, tables before the camera may develop, everything back), `test_fx.c`, `test_claims.c`.
- OMKit's `tools/hookcheck.py` on `0x614ce874`: one whole 5-byte instruction, no branch into it; "Review" for the displaced call, which the trampoline makes itself.

## Open: only the camera can tell

- OM-Emu develops no picture. Colours, effects and the saved file have not been seen.
- That the switch to the large layout is there in time with this RAW loaded. If not, the edit is made without the recipe and the log says so; it
  does not wait for memory.
- The time a preview takes, and whether a fast turn of the dial feels slow: a turn made while a preview is being made is not counted.
- The camera's own gamma and tone, on which a recipe's curve and tints are laid, are only known from a development or Live View. After power-on
  straight into Play the edit's first preview tells them, before any dial. If that preview was an ART filter's, the first recipe is
  made without its curve and tints and the next one is right (it does not wait: only a development could end that wait).
- Which RAW files the camera takes: its own rule, unchanged. High Res Shot files are not covered here.
- The shot's UserComment (found 2026-12-28, static): `0x614d06b2` reads 457 tags of the ORF into S by the table `0x615df2ec`; the row at `0x615df460` is UserComment, to
  S+0xf7c. `0x614ceae2` gives that S to the EXIF builder `0x6033085c`. So the new JPEG has the comment the ORF had, unless the hook at `0x614ce874` changes it (D132). In OM-Emu the
  builder writes S+0xf7c as tag 0x9286, type 7, 125 bytes, eight of them the character code.
- A saved JPEG in Play is only decoded for display: nothing found here applies tables to it.

## The Yes / No screen: its keys, its data, a drawing on it (1 January 2027)

Firmware E148 1.1; *static* from the disassembly, *emulator* seen in OM-Emu. Not camera-tested.

- The screen's class has its dial method at `0x612a162c` (+16, `0x60f17b99`) and its key method before it at `0x612a1628` (+12, `0x60f3d463`): d0 is 0 up, 1 down, 2 left,
  3 right, 4 OK, 5 MENU, 6 INFO, 0x15 the bin, 30 and 31 a finger's; result 0 leaves the screen as it is (*emulator*).
- The record button does not come there. It is GUI event `0x9012`, whose action in the state of that screen (descriptor `0x61238404`) is the word `0x61237d40` (`0x60edbb45`). Other screens share that state.
- Its release is `0x9013`, action word `0x61237e04` (`0x60ede8c9`: `clr d0`, used by no other state). An event is put in the GUI's queue by `0x60f10ba8` (d0 the event, d1 data; 500 places, its own lock), from any task:
  sent from the touch task it reaches that action in the GUI task (*emulator*). How a finger works there (D394).
- The screen now up is the object at `0x61e595e8`. What it shows is data by number (read `0x60f4ab94`'s way): block 202, 448 bytes, is the heading, the bar and, u16 at +440, the kind of C3D background
  (`0x60f1175d`; `0xfff8` the Color Creator's, `0xffff` none); block 220, 788 bytes, is the Yes / No. All zeros in them show nothing (*emulator*).
- The kind in force is at `0x61e59190`. At rest it is 0 or `0xffff`; the change is made by `0x60f1219d` and `0x60f122fe`. So the Color Creator's drawing comes up there as on the camera's own "Custom" edit, and core's
  swapped kind tables make it the whole screen (patch 0088).
- The list before it is block 220 too: items of 108 bytes from +108, each u16 kind (4 a string's number at +4, 5 its own text from +12). Its strings are 1843 "Current", 1844, 1845 "Custom1", "Custom2",
  1782 "ART BKT"; the static list is at `0x612a3e8a` and its builder near `0x606b437a`. No other use of 1843 as a string was found in the code (*static*), so changing that one word of the string table renames this entry alone (D395).
- OM-Emu draws it with `--c3d native`; it develops nothing, so the picture under it is black there.

## "Busy" and who ends it (2 January 2027)

Firmware E148 1.1; *static* and *emulator* as above. The freeze itself was seen on the camera (card `0088-9036477e`, twice).

- The GUI's state (group, state) is the two bytes at `0xa234f838`: (3, 2) `ID_ST_WIZARD_MENU_ENTRY`, (3, 3) `ID_ST_BUSY_MENU_ENTRY`. In (3, 3) no key reaches the page. The screen's number, u16 at `0x61e58fd4`, is 325 for "Busy".
- The edit's START (vt+32, `0x608e35bb`) takes its observer in a1: `0x60d5f4c9`, run in the GUI task with d0 47 (the edit), d1 3 (being made) or 164 (over), a1 the result.
- On 3, unless the common object's +112 is set, it shows "Busy" (text 1447). On 164 with result 0 it goes by the page's number (object +560; table at `0x60fcfac4`): 218, the processing page, posts event `0x9aa2`, which ends "Busy" and moves on; **223 and 224, the Yes / No, post nothing**.
- The camera asks for a preview from page 218 alone (`0x60f4f9f3`), and in place, with +112 set, from `0x60d5e35f` when the display changes; that one sends the application message 31 at the end.
- OM-Emu finished request 403 without the 3, so the fault did not show. `om-emu-raw-play.patch` now sends it for 403, 404, 407, 408 and 456 (*read for 403, taken to be the same for the others*).

## The Play button on the Yes / No (2 January 2027)

*Static* and *emulator*. Here both events arrive: `0x9010` (action word `0x61237d0c`, index 21, a stock action that does nothing and is shared with other events) and `0x9011` (action word `0x61237f2c`,
index 157), and it is the **release** that leaves Play for shooting. Whoever takes the press must take its release too, even if the drawing closed in between.
The group's descriptor is `0x61238404`: 12 states, 88 classes, 179 actions. Event numbers and key state: [the Picture Mode screen](OM5II-PICTURE-MODE-SCREEN.md).
