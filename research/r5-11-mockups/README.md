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

Every idea shows overflow (chevrons, cut-off tiles or a list) for rows
with more controls than fit, such as the tone curve.

Regenerate: `python3 tools/design/r511_mockups.py OUT_DIR` writes
`idea-N.html`; screenshot each page's `.sheet` element at device scale 2
(Playwright).
