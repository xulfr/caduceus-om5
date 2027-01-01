# Moving around Studio, second round (1 January 2027)

The owner's review of D321-D323 as drawn on the card. Designs only: nothing here is built. Prototype: `tools/design/nav3`
(`parts.c` draws the tool pages and tiles with Studio's own code, `page.html` the navigation, `build.cjs` makes the one file).

What is wrong today, in the code's terms:
- Up from the recipes opens the actions, though the lists (Colour, Film ...) are what stands above. Up again swaps the actions'
  two rows for ever (`sk_updown`'s SB_OPTIONS line in `stripkeys.h`).
- A tool's page replaces the rail; only the open tool's sign stays, above the page. Another tool takes MENU, a turn and OK.

In all three options:
- The rail is the foot of every screen, 44 px. Its line stands on it, and the picked tool's tab opens up to the page above.
- A tap on a sign opens that tool. MENU, or Down past the last row, goes to the rail with the page still open; turning changes the page.
- Up and Down go to what is drawn above and below. White line: where the keys are; grey: everything else.
- The views (Wheels, Blend) move to the line above the page, beside the recipe's name.

Options:
- **A**: recipes as now, over the rail. The rail has two sides, Tools and Recipe (rear dial, or a tap): the nine tools, or the ten
  actions, Copy a tool in and Undo among them. **Changes** the rear dial on the rail (today: the tool); front dial, Left and Right go one.
- **B**: the actions are signs on the lists' line, right of Art. Up goes to that line. Recipe card stays on INFO. Copy and Undo end the rail.
- **C**: A's rail, and the recipes a slim header of names without tiles. It folds to the name on the rail's screen and goes with a tool open.

Solid shade, per cent of the height, today / A / B / C: recipes 46 / 46 / 46 / 25; rail 33 / 29 / 29 / 29; HSL 40 / 43 / 43 / 43;
Colour grade 60 / 63 / 63 / 63.

Open: whether the camera draws readouts of its own along the top in Studio (C); actions on an unsaved draft (today going back to the
lists saves it first).
