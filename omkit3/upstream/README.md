# PRs prepared for OM Kit (necrostaz/omkit)

Cut 2026-12-18 from OM Kit `main` at cb0eab7 (upstream had not moved since our pin). Each file is one PR, one commit,
author `caduceus-omkit` (anonymous). Each applies on its own to `main`, and all of them together too; `make test`
passes for each and for all together, and PR 1 also builds `CORE.BIN` for om5m2 (debug and release). Nothing has been
opened on GitHub: the owner says when.

To open one: `git checkout -b <name> origin/main && git am omkit3/upstream/<file>.patch`, push to a fork, open the PR.

| File | PR (UPSTREAM-ORDER.md) | Notes |
|---|---|---|
| `01-registry.patch` | 1, service registry (API 23) | Necro asked for this first. Final state from 0001, 0018, 0026: names, table copies, refusals (-3) after a failed provider, `core.*` / `<platform>.*` names, `drv_platform()`. Modules only; extensions come with PR 3. |
| `05-log-to-card.patch` | 5 | 0005 as is. |
| `06-usb-card.patch` | 6 | 0006 as is. |
| `07-power-down-states.patch` | 7 | 0007, comment made neutral (no module names). |
| `08-frozen-rescue.patch` | 8 | 0008, comments made neutral. |
| `09-grain-index.patch` | 9 | 0009, comment made neutral. |

Not cut yet, on purpose: PRs 2-4 (broker, extensions, events) build on the registry's final shape, so they are cut
after Necro reviews PR 1. PRs 10-16 touch the files that 2-4 change (module.c, drv.c, main.c) and follow them.
