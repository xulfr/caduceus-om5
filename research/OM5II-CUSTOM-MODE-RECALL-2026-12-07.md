# C1–C4 custom-mode recall of Caduceus profiles (2026-12-07, static)

> **Update, implemented (host only).** The colour-cell fingerprint below does not work with the default
> `home = cc`: Color Creator has no profile cells, so all of CADCOLOR's colour lives in the module. Setting 41 also
> turned out to be exact: `e148_custom_dial_recall` (`0x602d0279`) writes 1..4 for C1..C4 and saves the base state
> before entering. `e148_custom_menu_recall` (`0x602d0345`) writes the old value back. So the implementation
> follows the camera's own model instead:
> - **Core patch 0027 (API 39):** `pm_custom()` reads setting 41.
> - **CADCOLOR polls it every 250 ms**, and not while a visit is open.
> - **A recipe applied while C*n* is in force is linked to C*n*.** The link holds the profile slot, the look, own
>   settings, curve and effects, and is kept in `CUSTOM.DAT`.
> - **Entering the C modes from none keeps the base**, which is not kept over a power-off, like the rest of
>   CADCOLOR's state.
> - **A linked mode gets its link**, on top of the base.
> - **P, or an unlinked C mode, gets the base back.**
> - **`[CADCOLOR] custom = off`** turns it off.
> - **Limits:** a recall from the menu is not seen, and the camera's own cells for C*n* stay whatever its slot holds.
>
> Host tests: `tests/test_custom.c` covers the decisions and the file, and `custom_flow` in `test_studioflow.c` covers
> the whole cycle.

Status: static analysis of E148 FW 1.1 and a design. Nothing here has been
run on a camera. Addresses are from the Ghidra project; the names are ours
(recorded in `tools/ghidra/annotations/E148-1100.json`).

## What goes wrong today

A Caduceus recipe has two parts:

1. **Camera cells.** These are the Colour Profile cells 904..1032, the
   picture mode, WB and Kelvin, and the tone cells. The camera's own custom
   slots save and restore them. OMKit's `picture-modes.md` §6 lists the cells
   in the set: 111 and 904..1032, but not 903 or 989.
2. **Module state.** This covers halation, glow and their shapes, grain,
   clarity, shading and chroma. It is held per profile `k` by CADCOLOR and
   pushed through core API 38 (`omk_prof_fx`, see `effects_of`). The camera
   never sees it, so no custom slot saves it.

So a C slot saved with CP2 running recipe A and later recalled restores A's
cells. If CP2 has since been given recipe B, the effects are still B's. The
photo then has A's colour with B's grain and halation. Nothing crashes, but
the result looks wrong.

## The recall path in the firmware

| Address | Our name | What it does |
|---|---|---|
| `0x602db10e` | `e148_custom_recall_entry(slot, …)` | Called by `creset_hook`, `FUN_602d0279` and `FUN_602d0345`. Calls `FUN_602f504f(slot)`, then the recall below. |
| `0x602d34ee` | `e148_custom_recall(slot, …)` | Calls `e148_setting_store_restore(slot)` to copy slot → user layer. Calls `wc_set(0x29, slot)`, so **setting 41 holds the active custom slot** (0 = none). Ends with the snapshot diff and the observer notification. Also reached through a table at `0x60478210..`. |
| `0x602f543d` | `e148_snap_clear` | Clears `0x620eb264` (2265 u32, one variant) and the 3000/4000/4500/15000 side ranges. |
| `0x602f5524` | `e148_snap_take` | Copies those buffers to `0x620e8550..`, the before-image. |
| `0x602f5593` | `e148_snap_diff_commit` | Lists every ID whose live value differs from the before-image, then writes it back. |
| `0x602d26c1` | (unnamed) | Notifies the observers of the IDs that changed. |
| `0x602db6a8` | `e148_custom_reset_apply` | The reset path (`FUN_602db7c1` / `FUN_602db7ed`). It has the same diff-and-notify tail. |

Two facts matter for the design:

- **Recall ends in one place.** After `FUN_602d26c1(n)` in `e148_custom_recall`, every cell is final and the observers have run.
- **Setting 41 tells which slot is live.** This is likely 1..4 = Myset and 5..8 = dial C1..C4, following OMKit's slot numbering, but it is not confirmed. `FUN_602d2e97(slot)` splits the slots into two classes, which choose the 0x5b8 or 0x5b7 restore list.

No routine for **saving** to a slot turned up in this pass. A string search for
"Myset" and "DialMyset" found nothing, and the slot stride 0x46c8 has no
immediate.

## Design: content-addressed effects (no save hook)

We do not need to know when a slot is saved. The camera already restores the
profile cells exactly, so those cells can serve as the key.

1. **On every Apply** (`apply_recipe` and `shelf_apply`), compute a 32-bit
   fingerprint of profile `k`'s cells 904..1032 after they are written. FNV-1a
   over the values read back is enough. Store `{k, fingerprint, x[RX_COUNT]}`
   in a small ring of 16 entries in the workspace file, replacing any entry
   with the same `{k, fingerprint}`.
2. **On recall**, recompute the fingerprint for the profile that is now
   current. If it matches a ring entry, call `effects_of(k, entry.x)`. If it
   matches nothing (cells edited by hand, or a stock profile), leave the
   effects alone and log `recall: no recipe for cp%d %08x`.
3. **The trigger** needs a small core service. Recall `k` from where it is now
   (`pm_select` without a visit). For the event, use whichever of these comes
   first:
   - **(a) Preferred:** a core patch that hooks the tail of
     `e148_custom_recall` after `FUN_602d26c1` and posts `OMK_EV_RECALL`
     carrying the value of setting 41. This is card-only, in CORE.BIN, with
     no loader change.
   - **(b) Fallback, needing no core change:** CADCOLOR polls setting 41 and
     the picture mode in the existing pre-capture or arming path. It
     re-checks the fingerprint when either has changed since the last look.
     This costs one read per shot and catches dial and menu recalls alike.
4. **Effects off** (`[CADCOLOR] effects = off`) skips steps 1–3.

Why this approach:

- It needs no slot record, so there is nothing to keep in step with the camera.
- It survives a slot saved before Caduceus was installed, which simply finds no match.
- It never applies the wrong effects: a near-miss does not match.

The cost is that two recipes differing only in effects share the same cells.
In that case the ring holds whichever was applied last. This is acceptable
and should be documented.

## Open points that need a camera log

- What setting 41 reads for C1..C4 on the dial, and for a Myset recall from
  the menu. Log it in (b) for now.
- Whether `creset_hook`, a Caduceus hook site already in place, runs on dial
  recall or only on the menu's custom reset.
- Whether the 904..1032 read-back after a recall equals the values written
  at Apply. Firmware clamping could change the fingerprint. If it does,
  fingerprint the values as read back at Apply, which step 1 already does.

## Next steps

1. Implement (b) in CADCOLOR along with the ring. Host-test the fingerprint
   and the ring.
2. Add the `recall:` log lines and ask the owner for a log of C1→C4 dial turns.
3. Do (a) only if (b) proves too late, for example if the first frame after a
   recall is taken before the check runs.
