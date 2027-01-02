# Roadmap

What is still ahead for Caduceus on the OM-5 Mark II (firmware 1.1). There are no dates.

The released version is [v0.3.0-alpha1](releases/v0.3.0-alpha1/README.md). Much more has been built since and is not
released yet. What has changed is in the [changelog](CHANGELOG.md).

## Next: the next alpha

Everything for it is built and on a test card. Most of it has only run on a computer, not on a camera.

- Test it on a camera and fix what that finds.
- Make a release candidate.
- Finish the release: version number, release notes, install and safety pages, and credit for the pictures the bird
  model learnt from.

It brings, among other things:

- one recipe file for Studio and [LookLab](https://xulfr.github.io/caduceus-om5/looklab/), with films and LUTs as recipes
- your own recipe groups, fewer and larger tools, and a new way of moving around Studio
- recipes on photos already taken, including a new JPEG from a RAW in playback
- bird detection autofocus, with a button to lock on to one bird
- 5:4, 21:9 and XPan in the camera's Aspect setting, and borders
- a recipe's own ISO, and focus stacking with more lenses
- a Studio list without the picture modes you have unticked, and a fix for settings not coming back after MENU

## Later

Wanted or worth a look, not started.

| Idea | Notes |
|---|---|
| Save a RAW edit as a new recipe | Today the changes made to a RAW in playback apply to that photo only |
| Press and hold to hide Studio's controls | To look at the picture without them. No button is free for it yet |
| Glow and vignette in Live View | Grain shows in Live View; these show only in the photo ([research](research/LIVE-VIEW-EFFECTS-2026-12-11.md)) |
| One recipe format across Caduceus cameras | Proposed in [issue 4](https://github.com/xulfr/caduceus-om5/issues/4), not decided. LookLab already opens and saves OM-3 and E-P7 files |
| Share our core changes with [OMKit](https://github.com/necrostaz/omkit) | So that less of Caduceus is kept as patches of its own |

## To check

Things we do not know yet.

- How accurate the colour adjustments are. It has never been measured.
- Whether film grain with ART bracketing restarts the camera. It does on the OM-3.
- Focus peaking was once seen to drop the recipe from Live View. The cause was not found.

## On hold or not planned

| Item | State |
|---|---|
| Better bird detection, and detection of other animals | On hold. There is a first animal detector, for testing only |
| Graduated ND (Live GND) | Not planned for now ([research](research/OM5II-LIVE-GND-SUBJECT-DETECT-2026-12-08.md)) |
| Copying logs and updates over the camera's Wi-Fi | Dropped: connecting was too much trouble |
| The original OM-5 | Parked. There is no working version ([note](docs/OM5_PREALPHA.md)) |

## Helping

Camera reports are the most useful thing: [open an issue](https://github.com/xulfr/caduceus-om5/issues/new) with what
you did, what you saw, and `OMKIT/LOG/CORE.LOG` from the card. For code, keep builds reproducible
(`omkit/expected.json`) and upstream credits intact, and say whether a result comes from a camera or the emulator.

The older, detailed roadmap is [kept as history](docs/archive/ROADMAP-2026-12.md).
