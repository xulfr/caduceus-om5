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

Not cut yet, on purpose: PRs 2-4 (broker, extensions, events) build on the registry's final shape, so they are cut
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
