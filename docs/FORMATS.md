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
that fails is ignored as a whole. Writers: `card/mklooks.py`, LookLab (`looklab/app.js`), byte-identical.

On Caduceus for OMKit (the `omkit/` line, not released) the same file goes in `C:\OMKIT\CADCOLOR\LOOKS.BIN`:
CADCOLOR reads it with the same checks ([omkit/README.md](../omkit/README.md)).

## Looks from other cameras

Since CADCOLOR 0.66 (after v0.3.0-alpha1; not camera-tested) Studio also reads the look files of the other two Caduceus
projects, unchanged and under their own names, from `C:\OMKIT\CADCOLOR`, and since CADCOLOR 0.70 also where those cameras
keep them, `C:\OM3MOD` and `C:\EP7MOD`, so that one card serves more than one camera:

| File | Magic | From | Looks |
|---|---|---|---|
| `FILMS.BIN` | `OMFS` | OM-3 v0.41 and later; its parts `LOOKS.BIN` and `CURVES.BIN` are read, others skipped | up to 20 |
| `LOOKS.BIN`, with `CURVES.BIN` beside it if there is one | `OM3P`, `OM3K` | OM-3 | up to 20 |
| `LOOKS.BIN` | `EP7B`, version 3 or 4 | E-P7 | up to 32 |

The first valid one is used, in this order:

1. in `OMKIT\CADCOLOR`: `FILMS.BIN`, then another camera's `LOOKS.BIN`
2. in `OM3MOD`: `FILMS.BIN`, then `LOOKS.BIN`; `CURVES.BIN` and `FILMISO.BIN` (each look's ISO) beside them, where `FILMS.BIN` does not hold them
3. in `EP7MOD`: `LOOKS.BIN`
4. in `OMKIT\CADCOLOR`: `STUDIO.BIN`, then our own `LOOKS.BIN`

One file at a time: looks of two files are not mixed. So a copy in `OMKIT\CADCOLOR` hides a newer file in `OM3MOD`. `[CADCOLOR]
other_looks` chooses: `auto` (2 and 3, the default), `om3` (2 alone), `ep7` (3 alone), `off` (neither). The two folders are only
read: recipes, stars and edits made in Studio are saved in `OMKIT\CADCOLOR`. What the other cameras change in the camera is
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

## Where a look lives in the camera

A look is written to the slot's own settings (profile p = 0..2): Saturation 928 + 12p + colour, Hue / Lightness in
part 1 of the same cells (`0x4831` tag, hsl.s), Contrast 908 + p, Sharpness 904 + p, Shading 912 + p, Highlights /
Midtones / Shadows 976 + 3p .. 978 + 3p, the WB shift in the current WB mode's shift settings (wb.s then keeps the
profile's WB record). Its name and number are in part 1 of four otherwise unused cells: 916–919 (slot 1), 924–927
(slot 2), 972–975 (slot 3): word 0 = `0x464C` << 16 | number << 8, words 1–3 = 12 name bytes.
