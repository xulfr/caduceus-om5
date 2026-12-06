# Profile Studio handoff

> **Superseded (owner, 2026-12-06).** The one roadmap is [ROADMAP.md](../../ROADMAP.md). Kept for its links.

Current implementation order: [SCP entry, unified profiles, mixing and effects](IMPLEMENTATION-PLAN.md). The INFO-entry trial below is the earlier baseline.


Work continues from `spike/standalone-profiles`; the 2026-12-05 session pushed to `ccr-ec1f7aa6-3mp5up`. The owner will test on the camera once the features are complete. The trial is now CADCOLOR 0.6 on core API 32 ([installation, controls and the full camera pass](CAMERA-TRIAL.md)). 0.5 (`ed3b66c`) stays the comparison point.

| Priority | Work | Completion evidence |
|---|---|---|
| Done on host | Recover camera-authored copies on the computer | Open STUDYA.DAT and STUDYB.DAT read-only, choose a valid generation, inspect every adjustment, and export a named recipe without losing extended settings. Test against the C writer, including a damaged slot. |
| Done on host | Send extended web recipes to camera | Create camera copy library exports generation one. Node tests compare the copy payload with the C writer and exercise full extended values. Physical replay is pending. |
| Done on host and built (0.6) | Camera card management | INFO on a saved copy opens **Manage**: Edit as new copy, Rename, Delete (with a confirm page). Archive format unchanged (version 1). Favourite bits and each profile's applied index follow a delete; a deleted applied copy keeps its settings and the library shows "Currently applied - deleted copy". Delete is refused while an apply is in flight. `test_studioflow` covers a full eight-copy library, busy card, torn write with recovery from the older generation, rename collision and the restart read-back. Needs an MN10300 build and a camera pass. |
| 3 | Physical trial (owner, after feature completion) | Follow CAMERA-TRIAL.md for 0.6: one pass covers display, colour copies, Manage, mono settings and names, mono combinations and a full library. Build the package with `omkit/build.py OUT --test`, then `pack-trial.py OUT/card-camera/OMKIT/CORE.BIN OUT/modules/CADCOLOR.OMM trial.zip`. |
| Done on host and built (0.6) | Monochrome | Patch 0012 (API 32) lets `prof_write`/`prof_read` take the ten Monochrome Profile settings. CADCOLOR opens a mono library on Monochrome Profiles: six presets, eight copies in MONOA/MONOB.DAT, a ten-row editor, Manage and favourites. The web editor recovers and seeds mono libraries byte-identically. Needs the camera pass (steps 4–6). Filter/toning/grain value orders are static inferences. |
| Camera-gated | Native selection and live preview | The SCP Picture Mode tile opens the same screen, so INFO entry should already work there (camera step 1). Selecting stock or ART modes from Studio means writing picture mode 111 outside the strip; preview needs a UI that leaves the finder visible. Both need rollback evidence (half-press, sleep, card change) first. MENU to the stock strip covers selection meanwhile. |

## Card management (CADCOLOR 0.6)

Library INFO on an imported look still opens the editor. On a copy it opens Manage: Up/Down or a dial chooses, OK selects, MENU goes back. Rename reuses the name page, prefilled, and MENU returns to Manage. Delete asks for OK a second time; MENU keeps the copy. Each change is one verified archive generation, and the other slot keeps the previous one until the next save. Rules:

- A delete shifts later copies, their favourite bits and `stepped`/`held` down one index only after the write is verified (`collect_job`). A failed or torn write changes nothing in memory.
- Deleting the applied copy clears its index but leaves `own[k]`, so the rendering is unchanged until another look is applied. The name stays in `gone_name[k]` for this session only.
- Delete waits for `studio_apply_job`. No apply can start while an archive job is queued, so indices cannot move under the core task.
- A new copy's default name is the lowest free `Study NN`.
- Web recovery IDs include the slot index, so a recovered copy's web ID changes after a camera delete. The web does not read favourites from the archive.

Frames: `manage`, `delete`, `rename` and `library-deleted` in the studioflow capture and the gallery.

## Monochrome (CADCOLOR 0.6, core API 32)

The Monochrome Profile setting ids come from two independent places that agree: the camera's profile refresh (E148 caller `0x602e082f`, recorded in `firmware/om5ii/hsl.s`) and the sidebar's row resolver `0x60e3ccba` with its `{picture mode, setting}` tables from `0x6119ff50`. Picture mode 111 is 54–56 for Color Profiles 1–3 and 57–59 for Monochrome Profiles 1–3. The ranges come from the stock descriptors at `0x6050dad4`.

| Setting | Cell (p = 0..2) | Values | Source of the meaning |
|---|---|---|---|
| Sharpness / Contrast | 990+p / 994+p | -2..2 | row resolver (items 7, 8) |
| Film grain | 999+p | 0..3 Off, Low, Standard, High | row 0x1501, descriptor |
| Toning | 1003+p | 0..4 None, Sepia, Blue, Purple, Green (order inferred from Monotone's shared row 0x83) | row resolver |
| Colour filter / level | 1007+p / 1012+p | 0..8 (strings 2763–2771) / 0..3 | emulator note OM5II-MONO-FILTER-CP |
| Shading | 1017+p | -5..5 | refresh, descriptor |
| Highlights, Midtones, Shadows | 1021+3p.. | -7..7 | refresh; order assumed as the Color Profiles' 976+3p |

`mono.c` holds the data, archive and a pure key state machine; `cadcolor.c` performs its actions (`prof_write` on OK, deferred card writes). On opening, `prof_read` of the ten cells marks the matching recipe, so the applied label survives a restart and notices camera-side edits.

## Starting points

- Camera event routing, apply and draft transitions live in `omkit/modules/cadcolor/cadcolor.c`. The twelve instruments render through `studioui.c`; `studioarchive.c` owns the alternating card generations.
- Run the single-program host test `omkit/modules/cadcolor/tests/test_studioflow.c` against the project's patched SDK headers. Set `STUDIO_FRAME_DIR` to an existing directory to capture its frames. The gallery generator is `tools/profile-studio/frame-gallery.py`.
- The web library lives in `model.mjs`, its event handlers in `studio.mjs`. Run `node --test tools/profile-studio/*.test.mjs` and serve the repository root to test the UI. The web recipe schema and camera archive have different capabilities. Keep any loss of information explicit.
- Rebuild a trial ZIP with `python3 tools/profile-studio/pack-trial.py OUT/card-camera/OMKIT/CORE.BIN OUT/modules/CADCOLOR.OMM trial.zip` after `omkit/build.py OUT`. Preserve the owner's original core and module for rollback.

## Effects and colour controls

Implemented in the web editor: sector H/S/L, RGB colour mix, three tint bands and balance, black/white points, three-band tone, contrast, sharpness, WB shift and enable, shading, grain, clarity, bloom and halation. Numeric settings travel with recipe JSON. Finish processing is an illustrative browser preview. OM5F export refuses active settings the CADCOLOR bank cannot reproduce.

The pinned OMKit SDK (`cc55893`, `src/sdk/include/omk_api.h`, `look_optics`) defines **Bloom** and **Halation** as separate 0–5 rows for the film-look owner. Upstream documents a stills path in `docs/modules/filmlook/optics.md`; the repository's first core log records the optics layer off. The missing work is exposing those strengths to a CREATPRF Color Profile while CADCOLOR owns its colour tables. Check owner, active-profile scope and independent reset on exit. Test off / bloom only / halation only / both on the same high-contrast subject, JPEG and live view separately. Shading, grain and clarity also need their own verified carrier and application path. OM5F has a shading byte but CADCOLOR does not apply it.


## Optics on Color Profiles: job key found, route not built

Core's optics layer (bloom, halation) runs only inside the film look's still jobs. The grain driver's planner hook `tex_job` (`graindrv.c`) takes a job when its key (h+11308) is the look's key 2 and `drv_look_active()`. Static analysis (2026-12-05, [research/OM5II-CP-JOB-KEY-2026-12-05.md](../../research/OM5II-CP-JOB-KEY-2026-12-05.md)) shows the key is the capture's `mode_color_tone`. **Every Color Profile still has key 11, and every Monochrome Profile still has key 12.** The profile number is not in the key. So no logging probe is needed to find the key.

The route is still not built. The optics step needs the grain hooks, which install only with a film look's grain tiles (Caduceus cards have no film look), and it takes its strengths and white point from the look. Upstream needed a long camera bisection of resets to make the layer work. Building a key-11 route needs:

- core: hooks without tiles, gated on Color Profile n being selected and its strengths not 0;
- an API for CADCOLOR's per-profile strengths;
- white 255;
- a fresh camera bisection.

Making it blind would risk a camera that resets on the first Color Profile shot, so it waits for the owner's decision and a camera session given to it. Until then, recipes with bloom or halation export only as JSON.

## Next Claude session

**Full-screen fault (camera, 2026-12-06): fix built, awaiting the camera.** Patch 0013 starts Studio's drawing as C3D kind 7 through the display module's mode-to-kind tables, with a second renderer hook (the earlier plan's hook point was the debug shell; see [the diagnosis](../../research/OM5II-FULLSCREEN-GARBAGE-2026-12-06.md), "Correction"). Trial: [FULLSCREEN-TRIAL.md](FULLSCREEN-TRIAL.md), card ZIP with `python3 tools/profile-studio/pack-card.py OUT/card-camera card.zip`. Next: the owner's CORE.LOG lines decide whether the native column needs more than the widget re-hide.

Read CAMERA-TRIAL.md's camera pass: it is the acceptance list for everything built so far. Without camera evidence, the remaining feature work is the optics route above (an owner decision, camera-heavy) and web polish. Rebuild with `omkit/build.py OUT --test`. The MN10300 toolchain builds in about 20 minutes with OMKit's `toolchain/build-toolchain.sh`, then check that the manifest matches `omkit/expected.json`. Host tests: `node --test tools/profile-studio/*.test.mjs` and the module tests (build.py `--test`, or compile `tests/test_studioflow.c` with the patched SDK headers). `STUDIO_FRAME_DIR` captures frames and the C-written STUDY/MONO archives used as JS fixtures.

Earlier notes:

Pull this branch. Recent changes are in the browser and host tests. Use `node --test tools/profile-studio/*.test.mjs`; regenerate the C fixtures by running the host studioflow test with `STUDIO_FRAME_DIR` set. Recovery tests compare against its two card generations. To smoke-test in a browser, recover the files, edit tint strength, save, then create a new copy library against the ten-look starter STUDIO.BIN. Import it on an empty web card and compare the settings. A recipe with halation above zero must export as JSON and must explain why camera export is unavailable.

(Superseded 2026-12-05: 0.6 is built and is the trial; the owner tests once features are complete.)

Verified on this branch: all 11 JS tests, the host module flow, and a Chromium round trip from C-written archives through editing, JSON download, camera copy export and re-import on another web card. The production C archive reader accepted the browser-produced seed. To repeat that last check, put STUDIO.BIN and the downloaded STUDYB.DAT in a test directory and run the compiled studioflow test with `STUDIO_SEED_TEST_DIR` pointing there. Build a single-file preview with `python3 tools/profile-studio/build-preview.py Profile-Studio.html`.
