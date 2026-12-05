# Profile Studio handoff

Work on `spike/standalone-profiles`. Pull before continuing. The camera trial baseline is `ed3b66c` (CADCOLOR 0.5). The owner has not tested that binary yet. Preserve it as a comparison point. See [installation and controls](CAMERA-TRIAL.md).

| Priority | Work | Completion evidence |
|---|---|---|
| Done on host | Recover camera-authored copies on the computer | Open STUDYA.DAT and STUDYB.DAT read-only, choose a valid generation, inspect every adjustment, and export a named recipe without losing extended settings. Test against the C writer, including a damaged slot. |
| Done on host | Send extended web recipes to camera | Create camera copy library exports generation one. Node tests compare the copy payload with the C writer and exercise full extended values. Physical replay is pending. |
| 2 | Camera card management | Rename and delete saved copies through a visible Manage action. Preserve favourite identity and the currently applied snapshot when indices move. Test interrupted saves and a full eight-copy library. |
| 3 | First physical trial | Follow CAMERA-TRIAL.md. Record module/core hashes, EVF and LCD margins, shutter exit, post-restart state and JPEG comparison. Check controls before changing the hit areas or defaults. |
| 4 | Monochrome | Model capabilities separately from colour. Start with a monochrome carrier and verified contrast/tone controls. Confirm native filter and grain combinations on hardware before exposing them. |
| 5 | Native selection and live preview | Identify an OMKit service for entering from the SCP tile and enumerating/selecting native and ART modes. Prove preview rollback on half-press, sleep and card change before enabling browse-to-preview. |

## Starting points

- Camera event routing, apply and draft transitions live in `omkit/modules/cadcolor/cadcolor.c`. The twelve instruments render through `studioui.c`; `studioarchive.c` owns the alternating card generations.
- Run the single-program host test `omkit/modules/cadcolor/tests/test_studioflow.c` against the project's patched SDK headers. Set `STUDIO_FRAME_DIR` to an existing directory to capture its frames. The gallery generator is `tools/profile-studio/frame-gallery.py`.
- The web library lives in `model.mjs`, its event handlers in `studio.mjs`. Run `node --test tools/profile-studio/*.test.mjs` and serve the repository root to test the UI. The web recipe schema and camera archive have different capabilities. Keep any loss of information explicit.
- Rebuild a trial ZIP with `python3 tools/profile-studio/pack-trial.py path/to/CADCOLOR.OMM trial.zip`. Preserve the owner's original module for rollback.

## Effects and colour controls

Implemented in the web editor: sector H/S/L, RGB colour mix, three tint bands and balance, black/white points, three-band tone, contrast, sharpness, WB shift and enable, shading, grain, clarity, bloom and halation. Numeric settings travel with recipe JSON. Finish processing is an illustrative browser preview. OM5F export refuses active settings the CADCOLOR bank cannot reproduce.

The pinned OMKit SDK (`cc55893`, `src/sdk/include/omk_api.h`, `look_optics`) defines **Bloom** and **Halation** as separate 0–5 rows for the film-look owner. Upstream documents a stills path in `docs/modules/filmlook/optics.md`; the repository's first core log records the optics layer off. The missing work is exposing those strengths to a CREATPRF Color Profile while CADCOLOR owns its colour tables. Check owner, active-profile scope and independent reset on exit. Test off / bloom only / halation only / both on the same high-contrast subject, JPEG and live view separately. Shading, grain and clarity also need their own verified carrier and application path. OM5F has a shading byte but CADCOLOR does not apply it.


## Next Claude session

Pull this branch. The existing CADCOLOR 0.5 binary is still the hardware trial. Recent changes are in the browser and host tests. Use `node --test tools/profile-studio/*.test.mjs`; regenerate the C fixtures by running the host studioflow test with `STUDIO_FRAME_DIR` set. Recovery tests compare against its two card generations. To smoke-test in a browser, recover the files, edit tint strength, save, then create a new copy library against the ten-look starter STUDIO.BIN. Import it on an empty web card and compare the settings. A recipe with halation above zero must export as JSON and must explain why camera export is unavailable.

For the next camera milestone, start with the optics service ownership question above. In parallel with physical validation, rename/delete is the next independent library task. Check archive capacity, index-based favourites, in-flight apply and the active indicator before changing the archive schema.

Verified on this branch: all 11 JS tests, the host module flow, and a Chromium round trip from C-written archives through editing, JSON download, camera copy export and re-import on another web card. The production C archive reader accepted the browser-produced seed. To repeat that last check, put STUDIO.BIN and the downloaded STUDYB.DAT in a test directory and run the compiled studioflow test with `STUDIO_SEED_TEST_DIR` pointing there. Build a single-file preview with `python3 tools/profile-studio/build-preview.py Profile-Studio.html`.
