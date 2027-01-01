# Moving around Studio: three designs (31 December 2026)

Asked for by the owner: a tool bar that grows and names the tool while one scrolls, then collapses; More quicker to reach; the
tools to be seen on the recipe list too. Designs only: nothing here is built or on a card. The tool pages stay as they are.

Shared by all three:
- The recipe list shows the nine tools under it, those the recipe uses lit, and hides 62 px more of the picture for it.
- Down from the list goes to the tools, on HSL. **Changes D98**: today Down opens HSL itself, so HSL is two presses, not one.
- With a tool open the bar is one line: MENU "Tools", a mark a tool (white: here, gold: used), the views as they are.
- Recipes and More are no places on the bar. MENU goes back to the recipes.

1. **A bar that grows**: today's order, either dial along it, Up opens. Down from any tool: More's page.
2. **A growing bar in three groups**: Light (White balance, Tone curve, ISO), Colour (Base, HSL, Channel mix, Colour grade), Finish
   (Detail, Effects). Rear dial the group, front dial or Left and Right the tool, running on into the next group: the recipe
   lists' own rule. **Changes** the rear dial on the bar (today: the tool) and the tools' order. Down as in 1. Recommended.
3. **Everything on one screen**: tools and actions in one grid, arrows or a dial. **Changes** OK, which opens there instead of shooting,
   and hides the most of the picture while choosing.

Key presses and dial clicks from a recipe in the list (`tools/design/nav_count.py`; today's numbers are checked against Studio's key code by `nav_designs.c`,
the designs' come from a model of their keys). New, Favourite, Rename, Delete and Photo are also in the list's Options, which is shorter and stays.

```
                  today    1    2    3  A-C    D   D2
Base                  6    5    3    5    3    3    3
White balance         5    4    3    4    4    4    4
Tone curve            4    3    4    3    3    3    3
HSL                   1    2    2    2    2    2    2
Channel mix           4    3    3    3    3    3    3
Colour grade          5    4    4    4    4    4    4
Detail                6    5    3    5    3    3    3
Effects               7    6    4    4    4    4    4
ISO                   8    7    4    3    4    4    4
New from this        10    3    3    4    3    5    2
Copy a tool in       11    4    4    5    4    6    3
Undo changes         12    5    5    5    5    7    4
Recipe card          13    6    6    4    6    8    5
Favourite            12    5    5    5    5    7    4
Rename               11    4    4    5    4    6    3
Delete               12    5    5    6    5    7    4
Settings             13    6    6    6    6    8    5
Photo                14    7    7    5    7    9    6
average, tools      5.1  4.3  3.3  3.7  3.3  3.3  3.3
average, More      12.0  5.0  5.0  5.0  5.0  7.0  4.0
```

Pictures: `tools/design/nav_designs.c` draws the frames with Studio's own code, `nav_sheet.cjs` the sheets. Not worked out yet: the black and white tools' groups, the camera modes' bar, touch.

## Variations on design 1 (1 January 2027)

The owner chose the direction of design 1, liked Down from any tool to More, and asked for icons alone on the recipe page that light up
when the tools are chosen. The recipe page's row hides 46 px more of the picture than today. In all three the row's ends join, and the
front dial goes three tools at a time (today it does nothing on the bar); the rear dial, Left and Right go one at a time.

- **A, lights up where it is**: the recipe stays above, dimmed; every tool gets its name. Recommended.
- **B, a magnifier**: the recipes go, the picture is clearest; only the picked tool is named.
- **C, a carousel**: the picked tool in the middle as the recipes are; five of the nine in sight.

Column A-C above is for all three. On Film the row has no lit tools: a film has no recipe until it is edited.

## D, the concertina (the owner's idea, 1 January 2027)

Recipe, Tools, the tool's page and More from top to bottom: one open, the others slivers that say the recipe, the tool and what it has
set, and what More holds. Down always goes deeper, Up always back, MENU a panel back.

- Down on the tools **opens** the tool (A: Up). More is Down past the page's last row, one to four presses further than in A: 7.0 on average by the shortest way
  (over Detail, which has one row), 8.0 through HSL, against 5.0. Up on a page's first row goes back to the tools; today it clears the
  picture, which would be left to a tap.
- The slivers take 48 of the screen's 480 lines more than today on a tool page: HSL 53 % of the height against 43 %, Colour grade 73 % against 63 %.
  The page itself stands 14 px lower, More's sliver being slimmer than the bar.
- Taken from it into A: the recipe's name on the collapsed line, which costs no picture (`variation-a-with-recipe-name.jpg`).

Recommended: A with the recipe's name. D tells better where one is and its keys are simpler to explain, but it covers a tenth more of the
screen just where the picture is judged, and More is further away.

## Stripped back (the owner, 1 January 2027: less clutter, fewer words, the open section front and centre)

One scrim for the whole stack, no boxes round what is closed, no key hints, no labels, no marks for the tools a recipe uses. A closed section is one quiet
thing in the middle: the recipe's name, the tool's sign and name, three dots for More. On a tool page the page's own heading names the tool.

- Concertina (`concertina-quiet.jpg`): a tool page takes 8 of 480 lines more than today (48 before): HSL 44 % against 43 %, Colour grade
  65 % against 63 %. Presses as before. **Recommended now**: what spoke against it was mostly the picture.
- A (`growing-bar-quiet.jpg`): the recipe's name on the bottom line, tool pages as today; Up opens a tool and Down goes to More.
- B and C dropped.

No key bar at all (the owner, 00:26). What the stack does not show by itself:
- **Options** goes: its five actions are in More already, Add recipes joins them there (ten items, two full rows). Up from the recipes, the top
  section, goes round to More, the last: 4.0 presses on average against 5.0 in A, and More is also found by going down (column D2).
- **INFO** keeps the one hint, a small cap by the views on a tool page: their names show that there is more, not which key. The recipe card is in More.
- OK on the recipes shoots, as it does on the camera's own picture mode screen: no hint.

## Three takes on the quiet concertina (1 January)

The owner chose the concertina as the direction and asked for two things: OK should open a tool, and the down arrow should be joined
to it. In all three takes OK and Down both open the picked tool. Today OK on the tool row saves the recipe and shoots; it would still do
that from the recipes and from an open tool page.

1. **Arrow** (`concertina-1-arrow.jpg`): a small arrow under what is picked. The quietest.
2. **Peek** (`concertina-2-peek.jpg`): the next section peeks out under a line that dips below what is picked. It shows what Down opens, but
   is the busiest and covers the most picture on the tools section. A build would show the heading only, as nothing may run off the surface.
3. **Button** (`concertina-3-button.jpg`), recommended: the picked tool is a light button with its name and a tail pointing down. The recipe
   page shows all nine icons, faint, with gold dots on the tools in use.

The three dots for More are not drawn on every screen of 2 and 3; the build needs to settle where they go.

## Recipes across the top (1 January, the owner's idea)

`recipes-on-top.jpg`: the recipes are Studio's header and shrink to the recipe's name when the tools open at the foot. The keys are the
concertina's. It separates recipes from tools best, and the name as a title reads well over a tool. Solid shade on the recipe page is
about the same as in take 3 (216 of 480 lines against 222), but at both ends: the clear band in the middle is 180 lines against 216, and
the sky, which a recipe changes a lot, is under the cards. The eye also goes from top to foot on Down. Take 3 stays the recommendation.
Not known: whether the camera draws readouts of its own along the top in Studio; check on the camera before building this one.

## Riffs on the notched line (1 January)

The owner keeps everything at the foot (recipes across the top is dropped), likes take 2 for its white notched line, and wants the
recipe's own actions reached from the recipes, without passing the tools. In all three pictures More is gone:

- **Up from the recipes: the recipe's actions.** New from this, Rename, Delete, Favourite; above them Recipe card, Photo, Add recipes,
  Settings. Photo and Settings belong to neither recipe nor tool; they live here because this is Studio's top level.
- **Down: the tools**, with Copy a tool in and Undo changes as two more places at the row's end, after a thin divider. Two actions are
  too few for a section. They take no key of their own: OK or Down opens the one picked, as with a tool.
- Down past a tool page's last row does nothing.

| Presses from a recipe | Today | The line |
| --- | --- | --- |
| New from this | 2 | 2 |
| Copy a tool in | 11 | 4 |
| Undo changes | 12 | 4 |
| Recipe card (INFO is still 1) | 13 | 3 |
| Settings | 13 | 4 |
| HSL | 1 | 2 |
| The nine tools, average | 5.1 | 3.3 |

`nav_count.py` prints them all; HSL is the only one that gets longer.

| Picture covered by solid shade | Today | 1 | 2 | 3 |
| --- | --- | --- | --- | --- |
| Recipes | 44 % | 55 % | 45 % | 52 % |
| Tools | - | 38 % | 37 % | 33 % |
| Colour grade open | 63 % | about 65 % | about 65 % | about 65 % |

1. `line-1-two-lines.jpg`: a line above with a notch up to the actions, one below with a notch down to the tools.
2. `line-2-tab.jpg`, recommended: the line rises round what is picked, as a folder's tab. Short names in the tab ("Grade").
3. `line-3-words.jpg`: the words stand in the line with a small arrow, and there is no notch.

## The tab and the words together (1 January)

The owner likes line 2's tab and line 3's words for the next step, and wants the lists (Colour, Film, Mono, Camera, Art) in the same
language. One design: `tabs-1-recipes.jpg` and `tabs-2-tools.jpg`. The keys and press counts are those of the notched line above.

- **White tab: what is picked.** Its foot, on the line, says where Down goes: "Edit" on a recipe, the tool's own name on a tool. The
  recipe's tab has Up's word in its top edge ("New, rename"; on a film "New from this", as a film cannot be renamed), so it costs no line.
- **Quiet tabs: which list or view.** The lists stand on a thin grey line; Wheels / Blend and One / All / Wheel hang from one.
- **The recipe's actions**: two rows of four. The picked one stands in the white tab with OK at its foot; Up brings the second row down
  to the line, so the tab always sits on it.
- A tool is named once: the heading that peeks out leaves the name to the tab, and on the open page the tab holds only the icon.
- Undo opens nothing, so it has no arrow and takes OK alone.

Picture covered, today / this: recipes 44 / 45 %, Colour grade open 63 / about 65 %, HSL open 43 / about 45 %. New: tools 32 %, actions 32 %.
