# Test plan (round 45 debug card, CADCOLOR 0.51; core 0072)

Debug card. Send `OMKIT/LOG/CORE.LOG` after. Restart/freeze: note what you did, carry on.
Detail: `docs/CAMERA-DAY-CHECKLIST.md` section V (items 10-12).

New: Colour grade (was Split tone), as RapidRaw's. RGB curves (round 41) and round 40's points if not done.

## 0. Rail (new)
- Order: Base, White balance, Tone curve, HSL, Channel mix, Colour grade, Detail. "Colour" now "HSL"; grade icon = 3 wheels.

## 1. Colour grade
- Column H M S All: Up/Down, trash round it, tap a tag.
- Highlights warm, Shadows cool: Live View follows? Blending 0 / 100: handover crisper / softer?
- Luminance on one zone: only that part brighter/darker? All: a cast everywhere; its Luminance the mids.
- Wheel view (INFO): dots, rear dial round, front saturation.
- An older recipe with split tone: looks the same as before?

## 2. RGB curves (round 41)
- Tone curve column RGB R G B; R midtones +5 redder mids; Save, reopen kept; a shot matches.

## 3. Round 40
- Contrast: points stay at their values. Stock: MENU Back everywhere. OK flash shorter? SCP at power-on.

## 4. ART effects, mask dump (round 45, ~1 min, Live View only)
- Thanks for round 44's log: it showed how the effects run in Live View. This one dumps their masks.
- Slowly, ~5 s each: Pin Hole I; Pop Art I with Art Effect Pin Hole, then Frame, then White Edge; Gentle Sepia
  with Pin Hole. Send CORE.LOG (lines "mask effect pass").

Report: number + OK / not OK + one line.
