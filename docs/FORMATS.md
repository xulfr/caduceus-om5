# File formats

## `C:\OM5MOD\LOOKS.BIN` (OM5F, version 1)

Little-endian. 32 + 80 × n bytes, n = 1..10 (at most 832 bytes).

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | magic `OM5F` |
| 4 | 4 | total length |
| 8 | 4 | CRC-32 (zlib) of bytes 12..end |
| 12 | 2 | version 1 |
| 14 | 2 | look count n |
| 16 | 16 | zero |
| 32 | 80 × n | looks: a 64-byte record, then a 16-byte name |

Record (signed bytes; the offsets are those of the OM-3 project's `LOOKS.BIN` record):

| Offset | Field | Range |
|---|---|---|
| 0 | Hue, 12 colours | −7..7 |
| 12 | Lightness, 12 colours | −7..7 |
| 24 | Saturation, 12 colours | −5..5 |
| 36 | WB shift on (0: the camera sets the shift to 0) | 0 / 1 |
| 37, 38 | WB A/B, G/M | −7..7 |
| 41 | Contrast | −2..2 |
| 42 | Sharpness | −2..2 |
| 43 | Shading | −5..5 |
| 44, 45, 46 | Shadows, Midtones, Highlights | −7..7 |
| 39 | Studio's WB mode for the look (R5-3): 0 not set (Daylight), else the mode + 1: Camera's, Auto, Daylight, Shade, Cloudy, Kelvin | 0..6 |
| 40 | with Kelvin: the camera's step from 5400 K (`rx_kelvin`, 2000..14000 K) | −35..20 |

Colours run clockwise from Yellow, as on the camera's wheel: Yellow, Orange, Orange-red, Red, Magenta, Violet,
Blue, Blue-cyan, Cyan, Green-cyan, Green, Yellow-green. Bytes 47..63 are not read (write zero). Bytes 39 and 40 are
not read by the camera's own check (the legacy firmware's `fl_lo` marks them unused) nor range-checked by CADCOLOR: Studio
uses them when valid and otherwise falls back to Daylight. JSON: `"wb_mode": "kelvin", "kelvin": 3200` (`card/mklooks.py`, LookLab).
Name: 1–12 printable ASCII characters, zero-padded. `@` is not allowed: the camera treats it as a display
command. The camera checks the first 12 name bytes and rejects an empty name, `@`, control characters and
non-ASCII bytes. Older saved names containing these bytes display `?` in their place; stored settings are
not rewritten. LookLab and the Python writer also reject leading and trailing spaces.

The camera checks the length, magic, version, count, CRC and every byte in the table against its range; a file
that fails is ignored as a whole. Writer: `card/mklooks.py`. The OM5F file belongs to the releases up to
v0.3.0-alpha1; the current Studio does not read it (D270).

On Caduceus for OMKit (the `omkit/` line, not released) the same file goes in `C:\OMKIT\CADCOLOR\LOOKS.BIN`:
CADCOLOR reads it with the same checks ([omkit/README.md](../omkit/README.md)).

## Looks from other cameras

Studio reads the look files of the other two Caduceus projects, unchanged and where those cameras keep them, `C:\OM3MOD` and
`C:\EP7MOD`, so that one card serves more than one camera. It lists their looks under **Add recipes** (since CADCOLOR 0.78, D271, D290; not
camera-tested): one that is used or edited becomes a recipe in `CAMERA.TXT`. The folders are never written to.

| File | Magic | From | Looks |
|---|---|---|---|
| `FILMS.BIN` | `OMFS` | OM-3 v0.41 and later; its parts `LOOKS.BIN` and `CURVES.BIN` are read, others skipped | up to 20 |
| `LOOKS.BIN`, with `CURVES.BIN` beside it if there is one | `OM3P`, `OM3K` | OM-3 | up to 20 |
| `LOOKS.BIN` | `EP7B`, version 3 or 4 | E-P7 | up to 32 |

In `OM3MOD` a `FILMS.BIN` goes before the `LOOKS.BIN` beside it; `CURVES.BIN` and `FILMISO.BIN` (each look's ISO) are read beside
either, where `FILMS.BIN` does not hold them. What the other cameras change in the camera is
not in these files (the OM-3 keeps it in its own memory, the E-P7 in `BUNDLES.BIN`), so Studio shows the looks as LookLab or the
Control Panel wrote them. The log names the file: `OM3MOD\FILMS.BIN: 20 looks from the OM-3`. The formats are described by their projects: [OM-3](https://github.com/androidfanman/caduceus-om3/blob/main/docs/FORMATS.md),
E-P7 (`tools/ep7_looks_bin.py` and `docs/LOOK_FORMAT_V4.md` in
[caduceus-ep7](https://github.com/cakelesscoder/caduceus-ep7)). Reader: `omkit3/modules/cadcolor/lookbank.c`. LookLab reads
and writes both (`looklab/bank.js`); every look file the two projects had released by 2026-12-23 came back byte for byte.

How a value carries over, where it is not simply the same number:

| Setting | OM-3 | E-P7 |
|---|---|---|
| Hue | the same | **the sign is turned round**: + goes the other way round the wheel there |
| Sharpness | Sharp (+52), or the camera's own (+42) when it is 0 | none |
| Split toning | half steps to strength 0..10 | whole steps × 2; a minus is the opposite colour |
| RGB curves | × 2, held at ±10 (their step is twice ours) | none |
| Colour mix | the same | from the version 4 matrix, to the nearest step |
| Glow, halation, clarity | glow and clarity from one signed byte, halation its own | one effect a look; a red or amber glow is glow with halation |
| White balance | its mode, Kelvin to the nearest camera step; none, Underwater and One-touch: Auto. Incandescent 3000 K, Fluorescent 4000 K, Flash 5500 K | none in the file: Daylight |
| ISO | from `FILMISO.BIN`, for the look its entry was made for; one the OM-5 has not goes to the nearest (L80 to L64, above 25600 to 25600) | none |
| Names | up to 15 characters, shortened to 12 | the same |

Not carried over: noise reduction, lens shading correction, border and grain size (OM-3), the base curve and
lens correction (E-P7). Left out whole, because they would be a different picture: monochrome looks (E-P7) and looks with
a Channel Swap or in black and white (OM-3, Color Channels); the log gives their number. The same numbers do not promise the same colours: each camera has its
own colour engine, and nobody has compared photos.

The other way round, the OM-3 and the E-P7 read only their own file. There is no single file all three take; `FILMS.BIN`
is good for the OM-3 and the OM-5, the E-P7's `LOOKS.BIN` for the E-P7 and the OM-5, and LookLab turns one into the other.

## The recipe in a photo

Not camera-tested. With a Studio recipe in use the camera writes one line of text into each new JPEG and ORF, in the EXIF User Comment (0x9286, behind
its eight bytes `ASCII`; core's `exif_comment`, at most 108 characters):

    Caduceus Portra 400: 1mV{...

After the name (up to 12 characters; none for a draft that has not got one) the code: packed bits, the highest first, in the 85 characters of ZeroMQ's Z85, four bytes to five
characters, the last 1 to 3 bytes to one character more than they are.

| Bits | What |
|---|---|
| 16 | Check: c = CRC-32 of the name x 31 + CRC-32 of the bytes after these two (mod 2^32); c xor (c >> 16), the low 16 bits, high byte first |
| 1, 2 | 1; the Colour Profile it was in (1 to 3, 0 Color Creator) |
| groups | Hue; Lightness; Channel mix; tints and balance; Blacks and Whites; WB shift; camera base; R G B curves; colour grade; the camera's settings (12 saturations, Contrast, Highlights, Midtones, Shadows). One bit in front of each: 0 all 0 |
| 1 (+ 32) | the film preset: the CRC-32 of its file's name, upper case, without `.ISP` |
| 1 (+ 3 + 16 a point) | the Tone curve: points less 1, then in and out of each |
| 1 (+ 1) | since CADCOLOR 0.74 (D240): 1, the rest of the recipe follows; then 1 where the camera's settings above were left out for want of room |
| groups | white balance mode and Kelvin step; Sharpness; halation and glow (strength, radius, threshold); grain (strength, colour, type); Clarity and Shading; graduated ND; Pin Hole, White Edge, art effect; since 0.77 the border (-5 black to 5 white), then the ISO (its place in the camera's list, 1 L64 to 24, 25600) |

Fields, ranges and widths: `pn_part` in `omkit3/modules/cadcolor/photonote.c`, and the same table in `looklab/photocode.js`; lines both are tested
against: `tests/note_lines.h` beside the first. **A new setting** is another group at the end of both tables, 0 = off. An older reader stops in front of
it, and LookLab says that the photo holds more than it knows. The order of what is there never changes.

- A note from before D240 (cards 0057-`0b9c9c59` to 0072) ends after the Tone curve: Studio and LookLab read it, but sharpness, white balance mode and effects are not in it,
  and the camera's settings only on a film.
- Since 0.85 (D342), behind the WB shift 0/0: Saturation (5 bits, -20 to 10 x 5 %), the film's parts the recipe has given up (4 bits: 1 colour mix, 2 Saturation, 4 tone, 8 the
  twelve colours; there the settings lie over the camera's own tables), and one bit for "cut": the settings from white balance mode to ISO had no room. With all four parts given up the film's name can be gone too.
- Too long for the 108 characters (many settings at once, on a film with a long Tone curve): the camera's settings go first, then all of the rest.
- Black and white recipes write no note. Another picture mode's photo has the line of the recipe in the profile, so a reader that can should compare the mode.
- Apps and sites that write a photo again often drop the comment.

### Recipe files

Two text files in `OMKIT\RECIPES`, with the same lines (CADCOLOR 0.95, D270, D463; not camera-tested):

| File | What | Written by |
|---|---|---|
| `IMPORT.TXT` | the loaded recipes: a release's, or a list from LookLab | LookLab; Studio only reads it |
| `CAMERA.TXT` | every recipe made or changed in the camera, whole, with the films they are made on, the groups, and what was taken off the lists | Studio |

Studio shows one list: the loaded ones in their order, then the others. A recipe of `CAMERA.TXT` with the name and kind (colour, or black and white) of a loaded one stands in its
place; Restore takes it out of `CAMERA.TXT`. If that loaded one is gone, it is a recipe like any other. Groups and favourites of `IMPORT.TXT` count only while there is no `CAMERA.TXT`. Studio reads the
files when the camera starts.

Beside them are `CAMERA.BAK`, Studio's safety copy, and for the moment of a save `CAMERA.NEW`: with it there, a missing `CAMERA.TXT` is a save that was cut short; without it the
photographer has deleted it, and the safety copy has no say.

**A card from before** has one file, `OMKIT\CADCOLOR\RECIPES.TXT`, and its `RECIPES.BAK`. While there is no `CAMERA.TXT`, its recipes are read as the camera's own; those that are
the same as a loaded one count as loaded. The first save writes `CAMERA.TXT`, then leaves the one line `# Moved to OMKIT/RECIPES/CAMERA.TXT` in the old file.

    # Caduceus recipes 2, save 41
    # Film Teal look: <code>
    41* Caduceus Portra 400: <code>
    + <code>
    Caduceus-BW Red Filter: <code>
    # End: 2 recipes

| Line | What |
|---|---|
| `# Caduceus recipes F, save N` | F: the format, 2 when a film is in the file, else 1. N: the number of the camera's last save in this file; a program that writes the file keeps it |
| `# Film NAME: CODE` | a film that recipes below are made on, from a LUT or an `.ISP` file: [below](#a-film-in-the-file) |
| `Caduceus NAME: CODE` | a colour recipe: the line [a photo has](#the-recipe-in-a-photo), up to 128 characters, so nothing is left out for room. White balance shift 0/0 that is set, not absent, has a group of its own at the end |
| `Caduceus-BW NAME: CODE` | a black and white recipe: in the same characters, the same check of two bytes as in a photo's line, then a signed byte for each value (`enum mono_control` in `mono.h`) |
| `+ CODE` | what Studio mixed the colour recipe above from. Studio's alone: keep it as it is, drop it when the recipe changes |
| `# Favourites`, `# Group NAME` | a group of Studio's (CADCOLOR 0.88, D430; not camera-tested): then for each thing in it a tab and `Recipe: NAME`, `Film: NAME`, `Mono: NAME` or `Mode: NAME`. Up to six with a name, 200 things in all |
| `# Off the lists`, `# Edited films` | the same make: films removed from Studio's lists, and films whose place a recipe of the same name has taken |
| in front of a recipe | the number of the save it was last changed in, then `*` for a favourite, then a space. All of it may be missing |
| `# End: N recipes` | the number of recipes. Missing, or more than were read: the file was cut short |

Lines end in CR LF (LF is read too). A byte order mark, empty lines and other `#` lines are passed over. A Studio before 0.88 drops the lines about groups when it saves. LookLab keeps them and follows a renamed recipe. Order is the list's order. Up to 100 of
each kind. A name used twice gets a number. A file typed by hand, with no first or last line, is read as well.

#### A film in the file

A recipe names its film by a number. For OM Kit's own films that is the CRC-32 of the file's name in `OMKIT\FILMLOOK`; for a film in this file it is the
CRC-32 of its tables, so the same LUT is the same film on every card (CADCOLOR 0.86, D410; not camera-tested). The line has the name (up to 12 characters) and, in
the same characters and with the same check of two bytes as a recipe, these bits, the highest first:

| Bits | What |
|---|---|
| 4 | 1, the version |
| 1, 1 | black and white; slider values follow |
| 24, 32 | the colour it is shown with, 0xRRGGBB; its number |
| rows of 2, 6, 12, 12, 12, 2, 15, 8 | the slider values, if any: the parts that have some with Saturation, Colour Mix, hue, lightness and saturation of the twelve colours, Blacks and Whites, the R G B curves, the tone curve at 0, 16, 40, 72, 112, 160, 208, 255 |
| 1 | the rows of weights are in units of 256 |
| rows | the 5064 bytes of the ISP block (`omk_ispb.h`) as 16-bit words, in the order of `bag_tables` in `film.c` |

A row: 2 bits, how many times differences were taken (3: the row before again); 4 bits, k; then each number, folded to 0, -1, 1, -2..: its upper part as that many ones and
a zero, then its k low bits; fifteen ones: 17 plain bits. One film is 0.9 to 1.5 KB. `looklab/filmpack.js` writes it, `film.c` reads it, and a film whose tables do not
give its number is not used. Up to 24 films and 28 KB of them; with more the recipes are read only.

Studio saves the films that the recipes in its file are made on, and those its custom modes use. LookLab keeps those that its recipes use, and the file's others while there is room, since Studio's custom modes may use
them. A Studio from before this only reads a file of format 2, and shows its recipes without the film.

**Reading.** A file that is whole (every line good, none missing) is used. Else the safety copy, if that is whole. If neither is, or if the format is a later one or
there are too many recipes, what can be read is shown and nothing is ever written over it.
If the safety copy is used, or a `+` line of a whole file could not be read, Studio says so and the next save first keeps the file as it is as `DAMAGED1.TXT` (the first free number
up to 9; none free: read only). A file that is only the beginning of the safety copy is a save of the camera's that was cut short: nothing is lost, so nothing is kept (D333). A bad line of `IMPORT.TXT` is left out, and the rest is used.

**Saving.** First `CAMERA.BAK`, read back; then `CAMERA.NEW`; then `CAMERA.TXT`, read back; then `CAMERA.NEW` goes. One of the two is whole at every moment. Studio does not save over a file that
changed since it was read.

## Where a look lives in the camera

A look is written to the slot's own settings (profile p = 0..2): Saturation 928 + 12p + colour, Hue / Lightness in
part 1 of the same cells (`0x4831` tag, hsl.s), Contrast 908 + p, Sharpness 904 + p, Shading 912 + p, Highlights /
Midtones / Shadows 976 + 3p .. 978 + 3p, the WB shift in the current WB mode's shift settings (wb.s then keeps the
profile's WB record). Its name and number are in part 1 of four otherwise unused cells: 916–919 (slot 1), 924–927
(slot 2), 972–975 (slot 3): word 0 = `0x464C` << 16 | number << 8, words 1–3 = 12 name bytes.
