# Caduceus on OM Kit 0.3.0: decisions log

The owner asked (2026-12-17, 00:00) for the 0.3.0 migration to be built end to end while Necro reviews the proposal,
assuming it is approved, with no decisions sent back to him. Every choice made on his behalf is recorded here, newest
last, with the reason. Inputs: the assessment (claude.ai artifact DrTQWyudBUmCMLTX4jgZo6), the proposal for Necro
(3oTidrU9nMXxwrGUyg5Ey2), `/mnt/project-files/omkit-proposal/discussion-draft.md`.

Nothing here has run on a camera. Tests are host tests, the module tests and OM-Emu only.

| # | Decision | Why |
|---|---|---|
| D1 | Work on `claude/project-thread-c31l1v`: main with `claude/gracious-hawking-m2yccw` (round 65/66, core 0094, CADCOLOR 0.64) merged in, not rebased. | The owner: "all our om5 stuff is on a feature branch". Main alone has 34 of the 94 patches. A merge keeps both histories and needs no force-push. |
| D2 | The 0.3.0 line lives in a new folder, `omkit3/`; `omkit/` (the 0.2.0 line) is left as it is. | Rounds 66+ continue on 0.2.0 on the other branch; two folders merge without conflicts and both lines keep building. |
| D3 | Pin OM Kit `main` at `cb0eab7` (v0.3.0 + LIVEND and its fix), not the bare v0.3.0 tag. | LIVEND (API 22) replaces CADND, core 0011 and 0021; v0.3.0 alone would lose Live ND32/64. Both are Necro's released or merged work. |
| D4 | Core queue = the four proposal parts as four separate patches (registry, hook broker, extensions, named events), then the general patches offered upstream (boot timing, CREATPRF boot, grain index, log/USB/power fixes). Each patch is unsigned and written in OM Kit's style. | The agreed design; the owner stays anonymous upstream. |
| D5 | Debug tools (U11: restart's last lines, watcher task, kernel trace in dumps) are not carried to 0.3.0 for now. | Not on the agreed "offer upstream" list; round 65/66 debugging continues on 0.2.0, where they live. Easy to add later. |
| D6 | Everything Caduceus-only goes into the CADDRV extension: picture mode keys and entry, visits, strip and full-screen drawing, prof_write/read and the profile change, pm_select and the mode queries, pm_name, the screen timeout, stills sharpness below -2, the ISP extras. | The agreed design (coordinator's brief). |
| D7 | Core's own hooks get "taps": named points inside core's existing hook handlers that an extension may join, in a fixed order, through the broker. | Several Caduceus features change what core's own hooks do (the UI write wrapper, the still's parameters, the ISP writer, the renderer). The broker refuses a second owner on a site, so without taps they could only stay core patches. This is the proposal's open question 3 ("an explicit chain"), answered with the smallest form. |
| D8 | Color Creator hosting is dropped: `pm_select(OMK_PROF_CC)`, `cc_values` (core 0031, 0042, 0044) and CADCOLOR's `home = cc`. | The brief: only for the old `home = cc` option; the Colour and Monochrome Profiles are the default home since R5-21. |
| D9 | Glow, halation and clarity on profiles are left out (no base in 0.3.0: the CPU optics layer is gone). CADCOLOR keeps the values in recipes but sends none. | The brief. |
| D10 | Live ND: CADND is retired; cards use OM Kit's LIVEND. | Superseded upstream (D3). |
| D11 | The upstream patches are re-made on 0.3.0, not cherry-picked: 0060 (no profile picture under a camera screen) asks the driver's UI state (`drv_ui_state`, picture mode 0x5704 and panel 0x5911) instead of the Caduceus-only `ui_visit_any` (API 47); the grain index test is folded into 0.3.0's own `test_grain.c` as debug-only modes. | Keeps each upstream patch free of Caduceus-only API, so Necro can take it alone. |
| D12 | The queue's commits carry the author `caduceus-omkit <caduceus-omkit@localhost>` and no sign-off. | The owner stays anonymous upstream. |
