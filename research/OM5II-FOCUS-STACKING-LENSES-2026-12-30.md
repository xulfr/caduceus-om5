# Which lenses may focus stack on the OM-5 Mark II (E148 1.1), and how the list is opened

2026-12-30. Read from the stock 1.1 image (run-time addresses) and run in OM-Emu with its lens models. Nothing here is camera-tested.
Behind `[CADDRV] focus_stack` (`omkit3/ext/caddrv/stack.c`, D250). Starting points: the OM-3 change in androidfanman/caduceus-om3
(`docs/FOCUS_STACKING.md`) and OM-Emu's study of the OM-1 (`analysis/lens-gates/README.md`). The addresses below were found anew.

## The rule (read, and run in OM-Emu)

`0x606d550e` ("fcs_check_focus_stacking_enable stacking") gives 1 when both hold:

1. `0x60219fdf` (→ `0x6010d60a`) is 0: the lens is not left out. Left out are: no lens, the state `0x60219fd4` = 1 (I: the manual focus
   clutch), some Four Thirds lenses, and the names 06 00 01 10 and 02 00 11 10. Focus limiter and AF fine tune ask the same routine.
2. `0x60223174` is 1: the byte +0x1bc9f of the lens record (pointer `0xa26cf7b8`) is 1. On the OM-3 and the OM-1 it is at +0x1d133.

One caller, `0x606d4625`, from `0x6031e79b`. That serves both users: the UI's question whether setting 1356 (MODE_FOCUS_STACKING_ONOFF,
0x54c) may be put on (`0x608555d5`), and the write of setting 1355 (MODE_FOCUS_STACKING_ENABLED_LENS) that the menus go by (`0x60d0716d`).
No second check was found. (Ghidra has no function at `0x60d0716d`, nor at two of the byte's readers below: a scan of the image for the
offset found them.)

## The byte is the head of a table

It says that the record holds the lens's focus breathing table ("MAG_CNG", 274 bytes at +0x1d3f8: magnification by zoom and focus
position). `0x60220a15` puts it in from the camera's own tables for a list of Olympus lenses; `0x602221bf` takes it from a newer lens that
brings its own; `0x6021c2d4` clears the byte (not the table). Setter: `0x6021f68c`. Readers: the rule, a debug print (`0x601014ab`), and

- `0x60106d95`, which copies the table into the shot's record, and
- `0x605a9656`, which works out the change of magnification per focus step for that record (+0x7220): **0 when the byte is 0**.

For a stack (kind 19 at +29464) `0x60424435` makes each frame's scale from it: 8192 · (1 + value · steps · 1e-6), held between 8192 and
8683. With 0 that is 8192, a scale of exactly 1; nothing divides by the value.

So a lens off the list stacks with no correction for its breathing. The byte must stay 0 for such a lens: set to 1, the camera would
use an empty table or the last lens's. I: the merge still lines the frames up from the picture (OM-Emu's notes on the image engine
name a motion-compensated warp among the stacking jobs), so a lens that breathes a lot may show soft or doubled edges. Only
photos can tell.

## The change

`0x606d5524`: `c9 04` (bne, past "yes") → `cb cb` (two NOPs), one aligned word through OMKit's hook broker, in memory only. The first
condition's branch (`0x606d5518`) stays.

Setting 1355 is written when the shooting state begins: at power-on (4.6 s of lab time in OM-Emu), on leaving the menu or Play. If that
came before the core, the first menu was still grey (seen in OM-Emu with the core started late). So CADDRV writes the setting
once, in the GUI task, at the UI's first read of the picture mode after the core is up, if the rule now says yes and the setting is 0.

## Runs (`omkit/emu/focus_stack.py`)

| Lens model | Card | Byte | Rule | 1355 | May 1356 be put on |
|---|---|---|---|---|---|
| 17mm F1.8 | stock | 0 | 0 | 0 | not run |
| 17mm F1.8 | ours | 0 | 1 | 1 | yes |
| 17mm F1.8 | ours, `focus_stack = off` | 0 | 0 | 0 | no |
| 60mm F2.8 Macro | ours | 1 | 1 | 1 | yes |
| 17mm F1.8, core after the first write | ours | 0 | - | 1 in the first menu | - |
| no lens, 06 00 01 10, 02 00 11 10 (written into the record) | ours | - | 0 | - | - |

Not run: a Panasonic lens (OM-Emu's lens does not answer everything it is asked), focus steps, capture, the merge.
