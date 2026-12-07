# Trial card, round 3 (2026-12-07)

This card changes only files on the card (the OMKIT folder). No firmware is flashed and there are no loader changes.
Nothing new on it has been on a camera yet: it has run on the host tests and the OM-Emu emulator only.

## What changed since round 2: your six notes

1. **Straight to live view (core patch 0029).** After you choose in Studio, the Picture Mode screen still stays up for
   about 0.3 s before shooting, but its own strip, column and "Color Creator" title are now hidden for that moment.
   - The Color Creator background is the camera's own drawing. The emulator does not draw it, so it may still flash
     briefly. Tell me if it does.
2. **The recipe's name (core patch 0030).** The control panel's Picture Mode cell and the caption over the strip show
   the recipe the mode holds (for example "Portra 400"), not "Color Creator".
   - With home = cp, they show it in place of "Color Profile 1–3".
   - A mode with no recipe shows its own name again. `[CADCOLOR] names = off` turns this off.
3. **Studio opens on the recipe in use.** The recipe is focused (scrolled to) and marked with the gold dot and "Active".
   It is still in use after power-off: Studio keeps it in `OMKIT/CADCOLOR/CURRENT.DAT`.
4. and 5. **What you are choosing.** One word per kind:
   - your **recipes**;
   - **built-in** recipes (the middle tab, renamed from Looks; read-only);
   - **camera modes** (the camera's own, with no Studio recipe).
   - Right on a built-in now says **Copy and edit**. The workspace is headed **Copy of Portra 400** and says
     **Saves as a new recipe**.
   - A bigger change, two tabs (Recipes | Camera), is written up in
     `research/OM5II-STUDIO-HOME-DESIGN-2026-12-07.md` for you to judge after this round.
6. **See-through on every tool.** OK shows the picture through the workspace on every tool (Base, Colour, HSL, Tone,
   and so on). Left ends it.

Still on the card from round 2:
- `settle_ms = 1500`;
- the log written within about 0.25 s;
- the grain hook fix (0028);
- the WB codes;
- C1–C4 recall.

## Two cards

| ZIP | Core | `log_level` | Use |
|---|---|---|---|
| `caduceus-round3-debug.zip` `17667b12…d8da` | debug, `a63141f6…7c5e` | debug | **this round** |
| `caduceus-round3.zip` `7d2608ab…602a` | release, `2fb3cab7…9ed0` | info | everyday shooting |

## Tests

1. **Choose a recipe from Studio.** Note whether you see the carousel or "Color Creator" before live view.
2. **Control panel.** It should show the recipe's name. Choose a camera mode (Camera tab) and back: the name should
   follow.
3. **Open Studio again.** The recipe in use should be focused and marked. Power off and on, then open Studio again: the
   same should hold.
4. **Home tabs.** Does Yours / Built-in / Camera with "Copy and edit" read clearly, or should it become two tabs?
5. **See-through.** OK on several tools (Base, HSL, Tone): the picture should show through.
6. As before: shots and profile changes. Note any restart and its time.

Send back `LOG/CORE.LOG`.

## Install

1. **Back up.** Copy the card's `OMKIT` folder to your computer as `OMKIT-before`. This is your rollback.
2. **Replace.** Delete `OMKIT` from the card, then copy this ZIP's `OMKIT` folder to the card root.
3. **Keep your recipes.** Copy these from `OMKIT-before/CADCOLOR` into `OMKIT/CADCOLOR`:
   - `STUDY2A/B.DAT` and `MONO2A/B.DAT`;
   - `CUSTOM.DAT`, if you have it.

To go back to before, restore `OMKIT-before`.
