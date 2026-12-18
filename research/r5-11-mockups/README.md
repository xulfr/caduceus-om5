# R5-11 design spike: mock-ups (2026-12-10)

Five ideas for moving between tools in Live View, each with its keys and
its touch and swipe model (R5-12). One mosaic per idea: four screens, then
keys, touch, for and against.

Drawn by `tools/design/r511_mockups.py` in Studio's navy palette over a
sample landscape for Live View. They are sketches, not the camera's
renderer, and nothing here is built.

| Idea | Mosaic | In short |
|---|---|---|
| 1 | [Dial and dots](idea-1.jpg) | Rear dial changes tool, dots along the top say where you are |
| 2 | [Tabs, as the camera's MENU](idea-2.jpg) | The tools as a third row of tabs, kept on screen in the editor |
| 3 | [Icon rail, as the colour editor](idea-3.jpg) | Caduceus-styled icons down the left; the rail is the tool list |
| 4 | [Dock, as a phone editor](idea-4.jpg) | Tools in a bottom dock, controls as pills, one large slider |
| 5 | [Clean picture, quick palette](idea-5.jpg) | One pill over a bare picture; a controls list and an all-tools grid on demand |

## Round 2: hybrids (2026-12-10)

The owner's review of round 1: ideas 1 and 3 strongest; 5 liked best for its
clean picture, but a tool's controls should be visible together (colour by
HSL, HSL by colour); 2 and 4 too cluttered, their text too small. Round 2
mixes 1, 3 and 5, with larger text (one number per cell, 17 px or more).
Drawn by `tools/design/r511_round2.py`.

| Idea | Mosaic | In short |
|---|---|---|
| 6 | [Dots, and the whole tool at once](idea-6.jpg) | 1 + 5: rear dial and dots; a lower panel with every control, Colour as a 12 × H S L grid |
| 7 | [Slim rail, every control in a list](idea-7.jpg) | 3 + 5: icon-only rail left, all controls in a list right, picture between |
| 8 | [The picture is the control](idea-8.jpg) | 1 + visual: the wheel and curve carry their values; a colour's H S L, or one property round the rim |
| 9 | [Overview first, then the tool](idea-9.jpg) | 5's grid as a summary of every tool, then 6's tool view with dial and dots |
| 10 | [Chrome that steps back](idea-10.jpg) | 3 + 6 while working, 5's clean picture after two seconds idle |

## Round 3: the owner's combination (2026-12-11)

Ideas 7 and 8 together, with one visual and no toggle. [Idea 11](idea-11.jpg):
the rail and every control in writing on the left (exact numbers for the keys);
on the right, the tool as gradient sliders that show what they do (warm to
cool, dark to light). Colour has two views of the same grid, swapped by INFO
or a tap: one colour (12 before/after swatches, that colour's H S L) or all
colours (H S L tabs on top, one vertical slider per colour). The keys are the
same in both. The rail shows a tool's name only while moving, then it goes.
The tone curve is its own picture. Drawn by
`tools/design/r511_round3.py`.

## Round 4: every screen (2026-12-11)

The owner's cut: no written list, only the rail (names only while moving)
and each tool's own visual with every value on it; All colours gets
before/after swatches too. [All nine screens](idea-11-all.jpg): Base,
Colour (one colour, all colours), Split tone, White balance, Tone curve,
Channel mix, Detail (with a 1:1 crop), and the rail while moving. Tools and
controls as CADCOLOR's workspace has them. Drawn by
`tools/design/r511_round4.py`.

## Round 5: the view switch (2026-12-11)

The One colour / All colours switch as a language for every tool: the same
values in another picture, INFO cycles the views, the keys stay the same,
Studio keeps the last view per tool. [The extra views](idea-11-all.jpg):
Colour wheel (before inside, after outside), Tone curve as curve or sliders,
Split tone wheel, White balance grid (the camera's own fine-tune grid),
Detail as a large 1:1 crop. Base and Channel mix keep one view. Drawn by
`tools/design/r511_round5.py`.

Owner's last amendment (2026-12-11): no Live chip; the panel starts at the top
of the screen with the tool and the control in use as its title. Rounds 4
and 5 are now one mosaic, [every screen and view](idea-11-all.jpg), each
tool with its view switch (`r511_round5.py` draws it). This is the design to
build.

Every idea shows overflow (chevrons, cut-off tiles or a list) for rows
with more controls than fit, such as the tone curve.

Regenerate: `python3 tools/design/r511_mockups.py OUT_DIR` (ideas 1-5) and
`python3 tools/design/r511_round2.py OUT_DIR` (6-10) write `idea-N.html`; screenshot each page's `.sheet` element at device scale 2
(Playwright).
