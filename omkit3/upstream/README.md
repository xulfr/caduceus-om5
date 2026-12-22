# PRs prepared for OM Kit (necrostaz/omkit)

Cut 2026-12-18 from OM Kit `main` at cb0eab7 (upstream had not moved since our pin). Each file is one PR, one commit,
author `caduceus-omkit` (anonymous). Each applies on its own to `main`, and all of them together too; `make test`
passes for each and for all together, and PR 1 also builds `CORE.BIN` for om5m2 (debug and release). Nothing has been
opened on GitHub: the owner says when.

To open one: `git checkout -b <name> origin/main && git am omkit3/upstream/<file>.patch`, push to a fork, open the PR.

| File | PR (UPSTREAM-ORDER.md) | Notes |
|---|---|---|
| `01-registry.patch` | 1, service registry (API 23) | Necro asked for this first. No CHANGELOG change (CONTRIBUTING 2: the maintainers write it). Final state from 0001, 0018, 0026: names, table copies, refusals (-3) after a failed provider, `core.*` / `<platform>.*` names, `drv_platform()`. Modules only; extensions come with PR 3. |
| `05-log-to-card.patch` | 5 | 0005 as is. |
| `06-usb-card.patch` | 6 | 0006 as is. |
| `07-power-down-states.patch` | 7 | 0007, comment made neutral (no module names). |
| `08-frozen-rescue.patch` | 8 | 0008, comments made neutral. |
| `09-grain-index.patch` | 9 | 0009, comment made neutral. |

Opened 2026-12-18 from the fork xulfr/omkit: PR 1 = necrostaz/omkit#7 (branch svc-registry; Necro's review done in
ccd6cc7, folded into our queue as 0031); 05 = #8 (log-warn-flush), 06 = #9 (usb-card), 07 = #10 (power-down-states),
08 = #11 (frozen-rescue), 09 = #12 (grain-header-index; the fork's old `grain-index` branch is unused, the session could not
delete it). PR text in the project folder omkit-proposal/prs/.

Combined 2026-12-18 20:55 at the owner's request: 05-09 are one PR, necrostaz/omkit#13 "General fixes" (fork branch
general-fixes, one commit per fix, unchanged; text prs/05-fixes.md); #8-#12 closed pointing to it. Named PRs from now on:
Registry (#7), Fixes (#13), Hook broker, Extensions and events, then Boot (10+11), Drawing (12+13),
Settings and profile (14+15+16).

Cut 2026-12-18 evening, stacked on PR 1 (branches on the fork; raise each once the one below merges, so its diff is
its own): `02-broker.patch` (fork branch hook-broker, on svc-registry) and `03-extensions-events.patch` (extensions-events,
on hook-broker). PR 3 joins Necro's parts 3 and 4: the extension table carries ev_declare/ev_raise, and without events an
extension could only share a site as a second owner. Left out of them for later PRs: the driver's om5m2.ui_* events,
om5m2.settings / om5m2.still / core.draw (PR 13/14/16), the stills services, boot timing (PR 11), the guard marks.
make test passes on each (both kinds), CORE.BIN builds.

Earlier note (before the cut): PRs 2-4 (broker, extensions, events) build on the registry's final shape, so they are cut
after Necro reviews PR 1. PRs 10-16 touch the files that 2-4 change (module.c, drv.c, main.c) and follow them.

## Discussion 5, read again 2026-12-18 ~17:00 UK

Two posts since Necro's 17 Dec answer. nsud-dev: finding RAM across cameras is the hard part (about 55 KB free on the
E-M5 III); subject detection wants two 11 MiB contiguous buffers the image engine can reach, given back after use; offers
an E-M5 III port; will PR a hook checker; will bring the Mods menu once the extension loader exists. Necro (18 Dec): the
base for a RAM service is core's image work heap lease (`fxlease.c`, `fxphase.c`: contiguous, engine-visible, never the
camera's reserve, skipped with a warning when there is no room, one still long today; live view needs longer leases).
E-M5 III port welcome as a maintained PR; hook checker and menu welcome.

Effect here: PR 1 unchanged (the menu would be a registry user; `<platform>.*` names suit a second platform). Our
`tools/hookcheck.py` (0019) is not offered: nsud-dev's checker goes in, we compare notes on its PR. PR 2's "RAM region
registry" is kept to core's own arena and guard marks; longer leases on the work heap are a separate RAM service, to be
designed with Necro and nsud-dev rather than offered by us.

Cut 2026-12-18 late evening (the owner: queue them all, open Boot now, the stacked ones as drafts once Registry merges):
- `10-boot.patch` = necrostaz/omkit#16 "Faster start" (fork branch boot-start, on main; CREATPRF pictures after ready
  and packed, no picture under a screen (a first one allowed), the profile before the pictures, boot timing). Opened.
- `12-drawing.patch` (fork branch draw-service, on extensions-events): core.draw, the strip and the whole screen; the
  range-cache fix folded in (the code was never upstream). Not raised.
- `14-settings.patch` (fork branch settings-profile, on extensions-events): ISP extras (API 25), om5m2 UI events,
  om5m2.still, om5m2.settings, the profile from core's start (store CORE key 7, log_hold). Not raised; touches
  drv_offers like drawing (one-line rebase for whichever merges second).
- `03b-extensions-comment.patch`: a comment fix pushed to extensions-events (#15).
Not cut: the stills services (only if Necro asks), guard marks / name checks / withdrawn-table refusal (Necro part 2).

## The maintainer's reviews, addressed 2026-12-21

Registry (#7) merged upstream as e50e014. The fork branches are now the source of each PR; the patch files in this
folder are the first cut and are not updated any more.

| PR | Fork branch | State |
|---|---|---|
| General fixes (#13) | `general-fixes` | review done in new commits (rescue reverted, to come back as its own PR) |
| Boot (#16) | `boot` (new, clean history from main) | replaces `boot-start`/#16, which needs closing with a link; three commits, core's own first |
| Hook broker (#14) | `hook-broker` | review done (aae6adc) after a merge of main |
| Extensions and events (#15) | `extensions-events` | review done (5c33080, 48f8f9c); core's whole site list; safe mode moved out |
| Safe mode (new) | `safe-mode` (on extensions-events) | rebuilt in core's store; to open as a draft after #15 |
| Drawing | `draw-service` (on extensions-events) | moved onto the review; core.draw's sites listed |
| Settings and profile | `settings-profile` (on extensions-events) | moved onto the review |

Replies and the two new PR texts: project folder `omkit-proposal/reviews/2026-12-21-replies.md`. Our own queue took
the same changes as patch 0032 (DECISIONS.md D78).

2026-12-21, second round: the four open PRs (Extensions and events, Safe mode, Drawing, Settings and profile) were
answered on the fork's branches and folded back as patch 0033 (DECISIONS.md D79); the Drawing emulator cases and what they found as patch 0034 (D80). The fork is the source from here on;
the patch files above are as first cut.

2026-12-22, fourth round: Extensions and events and Safe mode are merged. Drawing (`draw-service`, be064aa) and Settings and
profile (`settings-profile`, 2eaa7d5) have main merged in and the review done, folded back as patch 0036 (DECISIONS.md D92).
Both stay drafts until the owner's camera run (CAMERA-TRIAL.md, first section). They conflict with each other in `drv_offers` and a
few neighbours: the second to merge takes main in again, keeping both sides. Replies: project folder
`omkit-proposal/reviews/2026-12-22-round4-replies.md`.
