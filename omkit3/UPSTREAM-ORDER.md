# The order of the PRs to OM Kit (written 2026-12-17)

**State 2026-12-23:** PRs 1 to 7, 9 to 11 and the drawing, settings, ISP and profile parts (12 to 16) are merged in OM Kit `main` (0.4.0). The
rescue (8) is open as #23. Left in our queue: `patches/0050` to `0054` (README.md); 0052 (USB Storage) is the next one worth offering. The
patch numbers below are those of the old queue, in the history up to v0.3.0-alpha1.

The queue in `patches/` is the order things were built, not the order to offer them: later patches rework earlier
ones (0018 reworks 0002-0004 and 0016-0017 after nsud-dev's review; 0025 and 0026 rework them again after Necro's).
Each PR below is cut fresh from OM Kit's `main` as one topic, with the final state of its files from this queue, not
replayed patch by patch. Every PR stays anonymous (author `caduceus-omkit`), carries its host tests, and builds on its
own. Nothing goes up until the owner says so; the camera trial of the whole build comes first.

Necro's reply (Discussion 5, 2026-12-17 16:25) asked to start with the registry. The four parts of the proposal go
first, in this order, because each later one uses the one before:

| PR | Topic | From | Notes |
|---|---|---|---|
| 1 | Service registry (API 23): offer and find by name and version, one owner, `core.*` / `<platform>.*` names for core and its driver only, tables copied into core's memory, finders' functions refuse (-3) once the provider fails | 0001, 0018 (services part), 0026 (names, copies, refusals) | Necro: "start with registry PR". Small, no firmware addresses. |
| 2 | Hook broker: declared claims, one owner per raw site, no release after a commit, `word_set` with the cache rule, saved cells refused, RAM region registry with guard marks | 0002, 0018 (broker), 0025 (saved cells), 0026 (guard marks) | Needs 1 for its own service. Keep internal what Necro listed (loader/fw check, arena internals, power hooks notify only, the settings setter, engine registers). |
| 3 | Platform extensions (`.OMX`): API level per platform, third-party flag, claims in the header, the start record (`START.REC`, two strikes, extensions and modules), INFO as om5m2's safe key | 0003, 0018 (extension API), 0024 (INFO), 0025 (levels, start record) | Needs 1 and 2. In-tree or own repo, as Necro said. |
| 4 | Named events (API 24) and the driver's `om5m2.ui_*` events | 0004, 0018 (events) | Needs 1. |

Then the general fixes, one PR each, in any order once 1-4 are in (they do not depend on each other):

| PR | Topic | From |
|---|---|---|
| 5 | Log warnings and errors to the card at the next write | 0005 |
| 6 | No card file opened while USB Storage owns the card | 0006 |
| 7 | Power-down states 0x200c / 0x2001 / 0x2002 | 0007 |
| 8 | The rescue for a frozen state (lever off) | 0008 |
| 9 | Grain headers from one index file | 0009 |
| 10 | CREATPRF at boot: pictures after ready, packed pictures, none under a screen, the profile before the pictures | 0010-0013 |
| 11 | Boot timing in the log | 0014 |
| 12 | The full-screen drawing without the firmware's range cache routine (the photo walk restarts) | 0023 (with 13) |
| 13 | `core.draw`, a general screen drawing service | 0016-0018 (drawing part) |
| 14 | `om5m2.settings` and `om5m2.still` | 0018, 0025 |
| 15 | The ISP owner's extras (API 25) | 0015 |
| 16 | The profile in force from core's start, its picture mode rebuilt at the GUI's first read | 0025 (profile part), 0026 (rebuild) |

Offered only if Necro wants them (Caduceus needs them, but they are large and he said he will move the DSP effects
into extensions himself):

- `core.stills_fx` (versions 1-3: grain, Bloom, Halation, masks, clarity, shape steps, Star Light, Soft Focus, Blur on
  another kind of still) and `core.stills_ready` - 0020, 0021, 0022, 0024 (holders from the start), 0027. Until then
  they stay in this queue.
- `tools/hookcheck.py` (0019) - a tool, outside the core queue; offered on its own if he asks.
