# Return to stock, and moving from a legacy build

Two host-side tools. Neither talks to a camera; both read a card folder (or a copy, or a ZIP).

## What removing Caduceus leaves: `tools/return_to_stock.py`

```sh
python3 tools/return_to_stock.py /Volumes/SDCARD            # a card, or a copy of one
python3 tools/return_to_stock.py caduceus-trial.zip         # a package: any firmware image fails the check
```

It prints:

1. **The files to delete** for the camera's stock behaviour: `OMKIT/` (Caduceus on OMKit), `OM5MOD/` (legacy builds),
   a firmware update file, and a trial card's `CAMERA-TRIAL.md` and `SHA256SUMS.txt`.
2. **What to copy to a computer first**: your own data in those folders: the recipes (the folder `OMKIT/RECIPES`; before it `RECIPES.TXT`,
   `STUDY2A/B.DAT`, `MONO2A/B.DAT` and `LOOKS.BIN`), the module stores (`OMKIT/STORE`), the log and `OMKIT.INI`.
3. **Firmware on the card**: OM's own update file (recognised by its SHA-256) or any other update container. In a
   package this is a failure; on a card a warning: delete `DCOLYMP` after an update, so it cannot be flashed again by
   accident, and keep the restore copy on the computer.
4. **Stock values**: each value Caduceus keeps on the card and writes into the camera's own settings is one the stock
   firmware stores: the looks in `LOOKS.BIN` / `STUDIO.BIN` and the recipe archives (Saturation, Contrast, Sharpness,
   tone, WB shift), CADWB's white balance records (a stock WB mode, one of the camera's Kelvin steps, shifts −7..7)
   and its `OMKIT.INI` defaults. CREATPRF's last active profile is on the card only.
5. **What the card cannot show** (a checklist, below).

Exit status 1 means a failure (a firmware image in a package, an unreadable recipe pair, a white balance record with
a non-stock value).

### Caduceus on OMKit

- Delete `OMKIT/` (or only `OMKIT/CORE.BIN`), or hold **OK** at power-on: OMKit's loader then does nothing and the
  camera behaves as stock (OMKit's architecture notes, section 8). Turning one module off: `NAME = off` in `[modules]`.
- OMKit's loader patch stays in the camera's firmware until OM's own firmware 1.1 is flashed again
  ([Safety › Going back](SAFETY.md#going-back-to-oms-firmware)).
- **The stored picture mode is always a stock mode.** While a Colour or Monochrome Profile is active the camera stores
  Natural (OMKit `pictprof.c`); the profile lives in memory and on the card. Without the card the camera starts in
  Natural.
- The last values Caduceus wrote into the camera's own settings stay: the Colour Profile cells (saturations, Contrast,
  Sharpness, Highlights / Midtones / Shadows) and the white balance in use (mode, Kelvin, shifts). They are stock
  settings with stock values; the checker verifies the card's sources of them. Sharpness below −2 is applied from
  memory only (the camera stores −2).
- Not camera-tested: no physical return from an OMKit card to stock has been recorded yet.

### Legacy builds (v0.1, v0.2 alphas, v0.3.0-devN, v0.4.0-devN)

- They are **flashed**: deleting card files does not remove them. Flash OM's own firmware 1.1.
- Before that, set **Natural** in the current mode and in **C1–C4**, so no saved mode points at a Colour Profile that
  OM's firmware hides ([Safety](SAFETY.md#going-back-to-oms-firmware)).
- They wrote their own data into part 1 of settings 904–927 and 972–975 and into the saturation cells
  ([white balance](WHITE_BALANCE.md), [formats](FORMATS.md#where-a-look-lives-in-the-camera)). Whether OM's firmware
  clears or ignores it after the return is **not checked on a camera**.

## Moving from a legacy build: `tools/migrate_legacy_card.py`

```sh
python3 tools/migrate_legacy_card.py LEGACY_CARD OMKIT_CARD [--dry-run] [--replace-looks] [--json]
```

`LEGACY_CARD` is a card (folder or ZIP) used with a legacy build; `OMKIT_CARD` the folder that holds, or will hold,
`OMKIT` (for example an unpacked trial card). Only `OMKIT_CARD` is written, and nothing with `--dry-run` or when any
step is refused.

| Legacy file | What happens |
|---|---|
| `OM5MOD/LOOKS.BIN` (OM5F version 1) | copied unchanged to `OMKIT/CADCOLOR/LOOKS.BIN` (same format, same checks) when the target has none; a different one is kept unless `--replace-looks`. With Studio on the target (`STUDIO.BIN`), CADCOLOR does not read `LOOKS.BIN`, so each look that is not already one of Studio's is added as a **saved colour recipe** to `STUDY2A/B.DAT` |
| `OM5MOD/CADUCEUS.BIN`, `GPU.TXT`, `GPU.ON` | legacy-only (card code, switches): not carried over |
| `OM5MOD/PROBE.TXT`, `CRASH.TXT`, `DIAG*.TXT` | diagnostics: not carried over |
| `DCOLYMP/E1489999.BIN`, `restore/` | firmware: never carried over |

A recipe made from a look is what CADCOLOR makes of a built-in look over neutral settings (`cadcolor.c` `resolve`): the
look's values, its Hue / Lightness / Sharpness as the editor's, Colour Mix, tints and Black / White neutral. The
archive's newest valid generation is kept record for record (favourites, blends, home profile); the new one goes to
the other slot with the next generation, as the camera writes it, so the older file stays as it was. If the archive's
files are there but none is readable, the tool refuses, as CADCOLOR keeps such a pair read only. A name already used
with other values is reported, not renamed: rename it in LookLab and run again. Shading is kept in the record but not
applied (a Colour Profile has no stock Shading setting). The archive is checked by the module's own rules after
writing; `tools/profile-studio/camera-copies.mjs` reads it back (checked by hand, 2026-12-06). Host-tested only.

### What cannot be migrated

A legacy build kept everything it changed **in the camera**, not on the card, so no computer tool can read it:

- the look each Colour Profile holds and its name;
- Hue and Lightness per profile;
- the white balance per profile;
- the extra settings: tints, Black / White points, Colour Mix, RGB curves, Sharpness −5..−3, ND32 / ND64, and the
  Monochrome Profile settings.

Write them down (or photograph each Picture Mode page) before going back to OM's firmware, and recreate them in
Studio. The stock part of a Colour Profile (Saturation, Contrast, Sharpness, tone) is in stock cells; if those survive
the return to OM's firmware (not checked on a camera), Studio's **Actions › Capture Colour Profile n** makes a recipe of
them, without Hue / Lightness.

Tests: `tests/test_card_migration.py` (run by `python3 scripts/check.py fast`).
