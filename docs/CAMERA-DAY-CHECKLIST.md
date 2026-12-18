# Next camera day: what to check (round 33, written 2026-12-14)

Round 21 (CADCOLOR 0.24): start with **D** (round 20's fixes), then **C** where round 20 did not reach, then round 19's open items.
From CADCOLOR 0.25 (a later card): **E** (grain types) too. Round 22 (CADCOLOR 0.26): **F** (grain in Live View), then E, D.
Round 23 (CADCOLOR 0.27): **G** (round 22's notes) first, then F and E.
Round 24 (CADCOLOR 0.29, core 0056): **I** (the strip's look complete over Live View) and **H** (camera base) first, then G, F and E.
Round 25 (CADCOLOR 0.30, core 0057): **J** (the restart after OK, the look's WB while scrolling) first, then I and H.
Round 26 (CADCOLOR 0.30, core 0058): **K** (the screen after OK) first, then J, I and H.
Round 27 (CADCOLOR 0.31, core 0060): **L** (a fresh card's first minutes) first, then K and J.
Round 28 (CADCOLOR 0.32, core 0061): **M** (a half-press keeps the highlighted look) first, then L.
Round 29 (CADCOLOR 0.33, core 0062): **N** first.
Round 30 (CADCOLOR 0.35, core 0062): **O** first, then N where round 29 did not reach.
Round 31 (CADCOLOR 0.37, core 0064): **P** first, then O.
Round 32 (CADCOLOR 0.38, core 0065): **Q** first, then P.
Round 33 (CADCOLOR 0.39, core 0067; 0.40 round 33b; 0.41 round 33c): **R** first, then Q.

Everything below is host-built only. None of it has been on a camera. The owner flashes nothing: these are card files
(the `OMKIT` folder) on top of the loader already on the camera. Use the **debug** card throughout: the answers are in
`OMKIT/LOG/CORE.LOG`.

Build and pack (host, the owner asks first): `python3 omkit/build.py OUT --check` (it builds the debug core
too); then `python3 tools/profile-studio/pack-card.py OUT/card-camera card.zip` and again
with `--debug-core OUT/OMKit/build/debug/CORE.BIN` for `card-debug.zip` (log_level debug, and `[debug] enabled = on`: a
RAM log that outlives a restart, and `[debug] touch = log`). This note goes in each ZIP as `CAMERA-TRIAL.md`. Keep the recipes: copy
`STUDY2A/B.DAT`, `MONO2A/B.DAT`, `CUSTOM.DAT`, `CURRENT.DAT` and `STYLE.DAT` from the old card's `OMKIT/CADCOLOR`.

## 0. Round 15 read (host): what changed for round 16
- No crashes; the new tool screen (R5-13) looked right (owner). Two answers from the touch log (core 0046): every
  gesture reaches our hook on CPU 0 with x, y in screen pixels (0..719, 0..479), the same with the screen flipped out;
  a slide reports its point about every 16 ms. With Studio open a tap on its left part closed it: the picture mode
  screen under Studio's drawing took the touch.
- Controls (owner round 15): the rear dial changed some controls, and the D-pad could not reach some parts. CADCOLOR
  0.19 (R5-14) gives every tool one rule, below (section A).

## 0b. Round 16 first try (2026-12-11): the camera froze; battery out
Two power-ons, each log stopping about 10 s in with the core task idle (place 1, as R5-2's crashes), no Studio visit
and no touch logged. The freeze came on touching an editing screen (owner). Either R5-2 or core 0047's touch hook
dying on the first touch (before the core could log it). To tell them apart: `round16b-card-debug.zip` is round 15's
core (0046, the touch hook that ran fine) with CADCOLOR 0.19; and on the round 16 debug card, `[debug] touch = off`
installs no touch hook at all.

## A. The keys in a tool (CADCOLOR 0.19, R5-14) - check each tool and view
- **Rear dial: the tool**, anywhere (in a tool, on the rail, in Points mode, on the tools list). Never a value.
- **Up/Down: the parts of the panel, top to bottom**, stopping at the ends: the view switch (gold ring when on it), then
  (Colour) the colour row, then each control. A pair (Split's tints, Mix's channels, WB fine tune, Detail's grain, ND
  and shapes) is two stops: its first bar, then its second.
- **Left/Right: along a row** where the part is one: the view switch (the view), the colour row (the colour), H S L
  (Colour, all colours and wheel), the WB modes. Left where there is no row, or at a row's start: the rail (there
  Up/Down the tool, Right / OK / the front dial back).
- **Front dial: the part highlighted**: the view, the colour, or the value (a pair: the bar highlighted). The Base
  amount moves 5 % a click.
- Colour, all colours: the H S L row, then the colours (there Left/Right the colour, the front dial its value).
- Points mode: Left/Right the point, Up/Down moves it up and down, the front dial across. OK, hold OK, INFO, MENU as
  before. Monochrome's tools the same way (Up/Down the control; Left/Right along filter and toning's chips).
- Is anything still out of reach? Does any key do something unexpected?

## 0c. Round 16b read (host): not core 0047, not R5-2 - touch under Studio hangs the camera's screen
Round 16b (round 15's core) froze the same way: Studio open, an editing page, slides in from the left edge and two
taps on the right (the last at 568, 398). The core went on (log lines for ~10 s after, until the battery came out);
half-presses after it changed nothing and no key reached Studio's handler again. So it is no crash: the picture mode
screen under Studio's drawing took the touches and stopped taking keys. Core 0048 (round 17, both cards): a touch over
a module's whole-screen drawing is held back from the camera by default (`[core] touch = hold`; `pass` - the old way).

## B. Round 17b read: the crash is older than 0.19 - and caught in the RAM log (core 0049, round 18)
The round 15 card (CADCOLOR 0.18) mostly ran fine, then restarted itself, the RAM log kept: in a tool page, WB
changed, a half-press; 7 ms into the half-press Studio's look tables were put back for Live View (the preview
ending), the full screen came down, and 100 ms later the camera restarted (core task idle). So not 0.19 and not
touch: new colour tables in the middle of a half-press. Core 0049: no new tables during a half-press or a
transition, nor 0.5 s after (as core's card writes); the module tries again at its next step.
Round 18 (core 0049, CADCOLOR 0.20), debug card, touch AF off. Several power-ons each:
1. Studio, a tool page, change things (WB too), then half-press back to shooting. The log should say `isp: new
   tables wait for the half-press or transition to pass`. Any restart: the next power-on's log has the RAM report.
2. The same with a shot (full press) straight from the tool page.
Also: the first power-on after copying a new OMKIT folder (owner: Studio sometimes does not load): note what the
screen shows; that run's log is in CORE.LOG.

## D. Round 20 fixes (CADCOLOR 0.24, R5-17) - only on a card built from 0.24
1. Down (Edit) on a look: straight into the first tool over Live View, no list of tools first. Same from a mono look.
2. Left from a tool's first control: onto the rail (gold edge on the rail). Up/Down or the rear dial along the tools:
   each tool's whole panel shows on the right as it stands, nothing highlighted. Right or OK: into the panel (gold edge
   there). MENU on the rail: back to the strip, the change saved. Same on Monochrome.
3. Front dial everywhere in Studio: turned right moves right / up the value; say any place it still runs backwards.
4. Strip: rear dial Colour / Mono / Stock; front dial along the looks (and the Stock rows).
5. Monochrome, Toning: the ramp and its rows clear of the hints at the foot.
6. The first power-on after copying a new card: what exactly is wrong until it "beds in" (a screen? a slow start? a
   crash?), and is it right after the next restart. USB: was OMKit running when the cable went in, and which USB mode
   (Storage / MTP / Webcam)? Keep the debug card's `CORE.LOG` from that first boot. Core 0051: with the cable in, the log
   says `the card is not mounted (USB), saved later` instead of `cannot open`; after unplugging, the save lands.

## V. The tool panels redesigned (CADCOLOR 0.44, R5-39)
The panels as the mock-ups: header with view icons, footer with what the dials do, one-line controls.
1. Every tool: readable? Anything cut off or overlapping? The panel's glass still lets Live View through?
2. Colour One: the swatches (before over after, a dot on changed colours); D-pad and rear dial as before.
3. Colour All / Wheel and Split tone: Left onto the column, Up/Down along it, Right back; trash steps it downwards
   (Split: H, M, S). One colour: trash does nothing.
4. Tone curve: rear dial picks the point, front changes it, Down to Contrast, Up back. No Points row.
5. WB: mode signs; grid view Up to Kelvin, front A-B, rear G-M.
6. Touch: the view icons in the header, the column, rows and the grid.
12. (0.50) Colour grade (was Split tone): column H M S All; per zone Hue (10 degree steps), Saturation, Luminance;
   Blending, Balance. Highlights warm, Shadows cool, then Blending 0 and 100 - the handover crisper / softer in Live
   View? Luminance on a zone: brighter/darker there only? All: a cast everywhere; its Luminance the mids only. Wheel
   view: the dots, rear dial round. An older recipe with split tone looks the same as before?
11. (0.49) Tone curve's column RGB R G B: Left onto it, Up/Down, trash round it, tap a tag. R: raise its midtones -
   Live View redder in the mids (within about a second)? Its black point: red shadows? Sliders view the same values?
   Save, reopen: kept? A shot: the same as Live View?
10. (0.48) Tone curve: Contrast +1 - the curve's points stay where their values say (no point moves with 0 under it);
   no labels on the curve. Stock tab: every mode's hints end MENU Back. OK on a profile (colour, mono, stock): the
   camera's own strip flashes for less time, or not at all? Power on and go straight to the control panel's Picture
   Mode: back to shooting until Studio is ready (no camera strip), then Studio?
9. (0.47) Detail: Sharpness, Grain strength, the type tiles (faded while Off). Down onto the tiles, front dial along;
   tap a side tile. Does the grain in Live View follow?
8. (0.46) Colour One: a colour with H S L all 0 - before and after the same? Split tone: Colour track the same length
   for every colour; turning the colour with strength Off leaves it Off. Text: anything squeezed or out of line?
7. (0.45) Mono's tools and a stock mode's settings (Vivid, an ART filter): the same header, rows, footer; touch a row.

## U. Trash, WB grid dials, power-off (CADCOLOR 0.43, core 0068-0069, R5-38)
The trash button never reached Studio (the firmware's Delete action skipped the key hook); core 0069 routes it during a
visit. Every press is a step (its release never comes, so the held "Live View only" is gone).
1. Colour tool, One view: trash moves the highlight H, S, L, round. All / Wheel views: trash the H S L tab. Split tone:
   the band.
2. WB tool, grid view: front dial A-B, rear dial G-M (not through the options); F and R signs by the axis labels?
3. Trash in the camera's own screens (no Studio) still as before (Delete where it deletes)?
4. Power off with Studio open, and with a tool open: the screen goes off properly?

## T. Profile pictures at boot (camera card, R5-37)
Round 33d's freeze (run FD5EAC05) came 1.2 s after CREATPRF set its 40 pictures late (held back by Studio's screens for
50 s), as Studio's full screen started from the control panel - the same pattern as DC0A58E6, R5-28 and R5-2. The card
now sets them during start-up (`[CREATPRF] pictures = boot`).
1. Power on and open Studio from the control panel at once, repeatedly, and use it for a minute: any restart or freeze?
   The log's boot line should show CREATPRF's time larger and no "40 pictures set" line after ready.
2. Icons in the camera's strip and control panel right from the first screen?
3. USB: plug in straight after power-on - is the card readable at once?

## S. Switching between every kind of mode (CADCOLOR 0.42, R5-36)
Owner: rounds 33-33c each fixed one more case. Reviewed as a whole on the host: every mode x every path through the
strips x every way out (3042 cases, `switch_matrix`). One rule now: whatever is highlighted shows in Live View; MENU (or
Stock modes) puts everything back as found; every other way out (OK, half-press, sleep, power-off) keeps it.
1. Start on each of: Natural, Vivid, an ART filter, Color Creator, Colour Profile 1, Monochrome Profile 1. Open Studio,
   go across two or three tabs (Colour, Mono, Stock), stopping on something each time - Live View follows each?
2. MENU: the camera back on the mode you started on, its settings unchanged? Reopen: Studio on that mode?
3. Same paths, then a half-press: the last thing highlighted kept? Reopen: Studio on it?
4. Same, then let the camera sleep (or switch off) instead: the last thing kept, as a half-press?
5. INFO on a Colour Profile in the camera's own strip, Mono tab, a mono look, OK: to shooting on the Monochrome Profile
   (not back to the camera's strip)?

## R. Round 32 read: the stock mode in force, a restart (CADCOLOR 0.39, core 0066-0067, R5-35)
Round 32's log (owner: a half-press over a stock mode once not kept; once Studio opened on Portra 400 after a stock
mode; one restart). Host read: on a fresh store, until the camera's own screen had drawn the mode, Studio did not know
the stock mode in force, so scrolling Stock showed nothing and a half-press had nothing to keep (visits 1-3); Vivid was
never known. And Color Creator chosen in Stock counted as no stock mode, so Studio opened on the first look. Core 0066:
the firmware's own read of the mode answers. CADCOLOR 0.39: Color Creator in force lands on its Stock frame.
1. Fresh power-on, camera on i-Enhance or Vivid (set on the camera's own screen). Open Studio from the control panel at
   once: on Stock, on that mode? Scroll: Live View follows? Half-press: the mode kept?
2. Choose Color Creator in Stock, OK. Open Studio again: on Color Creator in Stock?
4. (0.40, owner: on i-Enhance the mono strip's Sepia did not show and a half-press went back to i-Enhance) On
   i-Enhance (or any stock mode, an ART filter): Mono tab, scroll to Sepia - Live View sepia? MENU - i-Enhance back?
   Again, half-press on Sepia - Sepia kept (Monochrome Profile)? Same on the Colour tab with a look.
5. (0.41, owner: on Portra 400 in Colour Profile 1, Hard Mono would not stick after a half-press) On a Colour
   Profile: Mono tab, a mono look - Live View follows? Half-press - kept? MENU - the Colour Profile back? And a colour
   look over a Monochrome Profile.
6. Freeze (run F1504CCD, battery pull): 3.5 s after OK on Portra 400 a half-press left the camera in the half-press
   state (app 5101) for 30 s, Live View and keys alive, every task waiting; the core's rescue then powered off. If it
   happens again: note the steps, send the log.
3. The restart (run DC0A58E6): 20 ms into opening Studio from the control panel, 2.6 s after CREATPRF had at last set
   its 40 pictures (held back 82 s by screens). If it happens again: the log now keeps the last 60 lines.

## Q. Stock modes edited (CADCOLOR 0.38, core 0065, R5-34)
Owner: each stock mode has options of its own - edit them in Studio, saved straight to the camera. Stock tab, a frame,
**Down**: a panel over Live View with that mode's own settings (the camera's own values, as its Picture Mode screen shows
them). Up/Down or the rear dial the setting; Left/Right or the front dial its value - written to the camera at once (the
picture mode rebuilt, so Live View should follow). **MENU**: the values it found back. **INFO**: the camera's defaults
(0, Gradation Normal). **OK**: kept, back to the strip. A half-press keeps them too.
- i-Enhance: Effect, Contrast, Sharpness, Saturation, Gradation. Vivid / Natural / Muted / Portrait: the last four.
- Monotone: Color filter, Toning, Contrast, Sharpness, Gradation.
- ART filters: Art effect (only the ones the filter offers); Grainy Film and Dramatic Tone II also filter and toning.
Log: "studio: stock mode ... its settings open / kept / as they were"; a refused write says "settings not written (rc)".
1. Natural, Down, Contrast +2: Live View changes? The camera's own Picture Mode screen shows Contrast +2?
2. Gradation (Auto / Normal / High Key / Low Key) as the camera's names it? Right order?
3. MENU after changes: values back (check on the camera's own screen)?
4. i-Enhance Effect; Monotone filter / toning: Live View follows?
5. An ART filter (Pop Art, Vintage): effects listed match the camera's own list for it? Effect shows on a shot?
6. Blur / Shade effects: which is top & bottom, which left & right (the names are a guess)?
7. A shot after OK: the settings in it? Power off and on: still there?

## P. Round 31: Stock for any mode, mono over Natural, focus peaking log, mono Base, taps (CADCOLOR 0.36-0.37, core 0064)
- **Stock landing**: Studio opened over a mode picked on the camera's own Picture Mode screen (Vivid, Muted, ...) lands on
  that mode in Stock (core 0063, API 48: the UI's own read of the setting), not only modes picked in Studio.
- **Mono over plain Natural**: highlighting a mono look while on Natural shows it in Live View over a Monochrome Profile
  lent for the visit (log: "Natural lent to Monochrome Profile N"). MENU gives Natural back; half-press or OK keeps it.
- **Focus peaking (R5-24)**: core 0064 (debug) logs "isp: live view jobs now type ... code ... log/hlg ...; overridden N of M"
  each time the Live View jobs change kind.
- **Mono Base** is two strips like colour (Start from / Mix with), "Its share" under; mono frames carry a filter dot.
- **Taps**: a Stock frame tapped is highlighted (as the keys); on Base (colour and mono), a frame beside the middle one steps that way.
1. Stock: pick Vivid (or any) on the camera's screen, open Studio - lands on Stock › Vivid?
2. On Natural: Mono tab, scroll - Live View mono per look? MENU - Natural back? Half-press - kept?
3. Look on, focus peaking on ~10 s, off ~10 s; send `CORE.LOG`. Peaking drops the look again?
4. Mono Base (edit a mono look › Base): two strips, filter dots; front dial steps?
5. Tap a Stock frame; tap a Base frame left / right of the middle. Any freeze?

## O. Round 29's asks: screens like the strip, the trash button (CADCOLOR 0.35)
Owner (round 28 results): the Base page and Stock felt different from the strip; H S L needed Up/Down each time;
Grain type appeared only once Grain was on. Now:
- **Stock** is a strip too: a frame per mode (a ramp in its colour; ART and I / II / III on a filter), the Picture Mode
  screen last. Left/Right or the front dial along it; Up/Down nothing; a small line top right says what it is.
- **Base**: Start from and Blend with are two short strips - the choice in the middle, the ones before and after
  beside it; the front dial steps along (the D-pad only moves, R5-15). Amount under them.
- **Trash button, a press: the next subheading tab, going round** - Colour's All and Wheel views: Hue, Saturation,
  Lightness; Split tone: Shadows, Midtones, Highlights. A small bin beside those tabs. Elsewhere (sliders) a press does
  nothing. Held: Live View only as before (the press's step undone).
- **Grain** is one control with two bars: its strength, then its type - the type always there, faded while Grain is Off.
1. Stock: does the strip feel like Colour and Mono? Live View still follows each mode?
2. Base: is it clearer which look you start from / blend with? Anything hard to reach?
3. Colour All / Wheel: trash press steps the H S L tabs, round? Held: picture only, back on release?
4. Split tone: trash press steps the bands? On other screens: a press does nothing?
5. Detail: Sharpness and Grain (two bars); type faded at Off, changeable?

## N. Round 28's notes (CADCOLOR 0.33, core 0062)
Round 28: a restart 3 s after leaving Studio by a half-press and shooting: the drawing tables went back from the core
task 0.3 s after the shot, the picture still being saved. Core 0062: only in shooting itself, no picture being made
or written. Also: Stock changes the camera's mode as you move (MENU puts back the one you had, OK and a half-press keep
it); Studio opened over a camera mode lands on it in Stock (Natural for sure; others once chosen through Studio); INFO
on Stock does nothing. Mono looks write their settings while shown (Sepia shows as Sepia) and a half-press keeps one.
Left out for now (owner): Camera base / Mix in, the stills-only effects (halation, glow, clarity, vignette, GND) and
our Live ND32/64 (CADND off) - `[CADCOLOR] camera_base`, `effects` bring them back.
1. Pick a look, OK; another, half-press back and shoot; several times. Any restart?
2. Stock: move over Natural, Vivid, an Art filter - Live View follows? MENU: back to what you had? Half-press: kept?
3. On Natural, open Studio: lands on Natural in Stock?
4. Mono strip: Sepia etc. show as they will be, before OK? Half-press keeps the highlighted one?
5. Base page: Start from, Blend with, Amount only. Detail: Sharpness, Grain, Grain type only.

## M. Round 27's notes: a half-press keeps the highlighted look (CADCOLOR 0.32)
Round 27: the fresh-card problems were gone. But scrolling from Kodachrome to Gold and half-pressing shot Gold (its
settings were in the profile for the preview), while Studio still said Kodachrome. Now a half-press (or the screen's
own timeout) over a look shown on the strip makes it the profile's look, as OK does; from Natural it chooses the home
Colour Profile too. Sleep and power-off do not. `[CADCOLOR] half_press_keeps = off` gives the old behaviour.
1. Scroll to another look, half-press, take a picture: is it that look? Open Studio again: is that look the one
   marked as applied and highlighted? The log: `the screen left over look N: Colour Profile 1 keeps it, as OK`.
2. Half-press on the look already applied, and from a sheet (More): nothing changes.
3. From plain Natural (a fresh card): scroll, half-press - the camera stays on Colour Profile 1 with that look.

## L. Round 26's notes: a fresh card's first minutes (CADCOLOR 0.31, core 0059, 0060)
Round 26: on a fresh card the first OK on the control panel's Picture Mode did nothing and the camera restarted; then
Studio opened but scrolling showed only part of each look until a first OK. Why: a fresh card has no saved profile
(the log's `store CREATPRF: no saved data`), so the camera starts on plain Natural, and a look's camera settings live in
a Colour Profile that is not in use until the first OK. That is why it happened on the first boot of each new card,
and why it was fine after one OK - not bedding in. The restart was 4.5 s after power-on, while CREATPRF was still
setting the 40 profiles' pictures, which the control panel lists (R5-2's pattern).
- Core 0059 (API 47): Studio may choose the picture mode during any key of its visit. Over plain Natural the first
  look shown puts the camera on the home Colour Profile (Colour Profile 1 until you choose one) so the whole look
  shows; OK goes home (or asks) as before; MENU (Stock modes) puts the profile's own settings back and the camera
  back on Natural. A half-press leaves it on that profile until Studio's next OK or MENU.
- Core 0060: the profiles' pictures are not changed while the control panel, the picture mode screen or a menu is
  up; CREATPRF waits and goes on after.
Use the debug card, as a fresh card: copy only `OMKIT` without the old `OMKIT/STORE` folder (keep it aside to put back).
1. Power on and open the control panel's Picture Mode at once (within 5 s), a few times (power off between): any
   restart? The log's `pictures set ... (N waits)` line says how often the pictures waited.
2. On plain Natural, open Studio and scroll: does each look show complete (colour, contrast, WB) from the first?
   The log should say `Natural lent to Colour Profile 1 for the preview`.
3. Then MENU: the camera's own screen on Natural (`Natural back`)? And OK on a look instead: Colour Profile 1 in use
   with that look (`Colour Profile 1 chosen over Natural`)?

## K. Round 25's notes (core 0058)
Round 25: no restart, but after OK the screen took about 1.5 s to go back to shooting (core 0057 waited for the
screen to close, the screen waited for core), and once, after a half-press in that time, Live View ran with no button
or the power switch answering (a battery pull). Core 0058 puts the drawing tables back at the screen's own closing
step, so OK goes back to shooting in about half a second again, as in round 23, without the swap the restarts came
from. Also seen: opened from Natural, scrolling cannot show a look's camera settings (they live in Colour Profile 1,
which is not the mode in use until the first OK) - only its colour tables.
1. OK on a look, 10 times or more: back to shooting quickly (under a second)? Any restart, hang or dead buttons?
   The log's `kind tables back` line should end `; GUI, the screen's timeout)`.
2. Half-press right after OK, a few times: does the camera always answer afterwards?

## J. Round 24's notes (CADCOLOR 0.30, core 0057)
Round 24: OK on a look from the strip, the screen went to shooting, froze for a second and the camera restarted (3 of
4 applies; round 23 once). Every run's last line was `ui: full screen over: kind tables back`: the core put the
drawing-kind tables back while the screen was still closing. Core 0057 does it only once the camera is out of the
picture mode screen and settled for 0.3 s (the strip's own handler as before, but not while it closes). Round 24 also:
the strip still did not show a look fully: with the camera's WB on Auto a look's WB preset could only show after OK.
CADCOLOR 0.30 writes the look's WB (mode, Kelvin, shift) with its other settings while it is highlighted, and puts the
camera's own back when you leave without OK (an OK on a look without a WB of its own puts it back too).
1. OK on a look from the strip, at least 10 times, on different looks, with and without scrolling first: any freeze or
   restart? The log now ends that line with `; core)` or `; GUI)`: send the log either way.
2. Camera WB on Auto: scroll the strip. Do looks with a WB (Portra, Gold...) now look as they do after OK? Check the WB
   icon on the screen after MENU out without OK: back to Auto?
3. Same as I.1-I.4 otherwise.

## I. The strip's look complete while you scroll (CADCOLOR 0.29, core 0056) - round 23's note 2
Round 23: scrolling the film strip changed Live View only partly; OK was needed. On a Colour Profile the look's
saturations, Contrast, Sharpness and Highlights / Midtones / Shadows are the profile's own settings, which only a
write gives - and the core let a module write them only on OK or INFO. Core 0056 lets a visit write them on any of its
keys; CADCOLOR 0.29 writes the highlighted look's (only those that change) and puts the profile's own back when you
leave without OK. The workspace's draft the same way.
1. On Colour Profile 1, scroll the strip slowly, then quickly, both dials and the arrows: does Live View now show each
   look fully (its saturation and contrast too) without OK? Any lag or stutter as you scroll? Any crash: send the log.
2. Scroll to another look, then MENU out (no OK): the camera's Colour Profile 1 settings are as before (check them on
   the camera's own Colour Profile editor). Same after Up (a sheet) and back.
3. Scroll to another look, then **half-press** (no OK): the log says `the visit ended over a preview: Colour Profile 1
   keeps its camera settings until the next key`. A still now has that look's saturations under the applied look's
   colours (expected, a known gap). Open the picture mode screen again: the log says nothing more, and MENU out puts
   the profile's own back. Tell us whether this matters to you (we can make a half-press keep the look instead).
4. OK on a look: applied as before; the log has `CADCOLOR wrote ... values` and no `not back yet` line.
5. `[CADCOLOR] lib_cells = off` in OMKIT.INI: the old behaviour (tables only).

## H. Camera base (CADCOLOR 0.28, core 0055, R5-25) - only on a card built from 0.28
Base now has **Camera base** (Natural, Vivid, Muted, Portrait) and **Mix in** (a second base and its share). The
camera's own choice of tone and saturation for that mode is read from the camera at run time and laid under the
recipe (nothing from the firmware is on the card). What the firmware does, so you know what to look for:
- **Vivid** = Natural's tone and colour tables with saturation one step higher. Expect only more saturation.
- **Portrait** = its own, gentler tone curves; the same colour tables. Expect softer contrast in the midtones.
- **Muted** = contrast one step lower, and its own colour tables. Only the contrast part is copied for now: Muted's
  own hues are not (they need the sector tables, later).
1. Open a recipe on Colour Profile 1, Base, Camera base: step through the four. Does Live View change as you go
   (Vivid: more colour; Portrait: softer; Muted: flatter)? Take a still with each. Compare each with the stock mode of
   that name (same scene, same exposure): close, or not?
2. Mix in: choose Vivid (the share starts at 30 %), then the rear dial for the share. Does it move smoothly between?
3. Blend two recipes with different camera bases (Blend with, Amount): the result shows Camera base and Mix in.
4. Debug log: `camera base: the camera's mode N, code 0`. Send N (the mode code the camera's Colour Profile jobs carry:
   we expect 2001..2003). Code not 0, or no line: the base is not applied - send the log. Also look for
   `colour tables on ... on a camera base`.
5. Highlight & Shadow on the camera with a base chosen: still applied on top?

## G. Round 22's notes (CADCOLOR 0.27, core 0054) - only on a card built from 0.27
1. **Recipes on Colour Profile 1** (owner: everything looked green on Color Creator). Recipes now go to Colour
   Profile 1 and mono recipes to Monochrome Profile 1. A card that already remembers Profile 2 keeps it: More ›
   Profile slots, choose Colour Profile 1 (and Monochrome Profile 1) once. Then apply a recipe. Is the green gone?
   Compare one recipe with a stock picture mode.
2. **Base page:** under the cards it says which Colour Profile the recipe is on ("On Colour Profile 1"). A Colour
   Profile is Natural's colour engine with its own 12 saturations. From 0.28 the camera base is chosen there (H).
3. **Split tone** (both views): pick a band with Left/Right on the band row, or on the band. The rear dial turns its
   colour round the wheel, the front dial sets its strength. The small knurled dial marked R or F beside each
   name shows which dial (the dial sign). Does that feel right? Should Mix's channels work the
   same way?
4. **Grain:** Detail › Grain is one control (Off, Low, Med, High), then Grain type. There is no grain colour now. Check
   film grain on a Colour Profile still, and the finer grain in Live View (F).
5. **Focus peaking** (debug card): use manual focus until peaking shows for a few seconds, then stop. In the log, look
   for `isp: live view jobs without the override: ... type ... code ...`. That line names the frames the colour
   tables skip while peaking. Send it. Two quick checks help too:
   - Peaking settings › Image Brightness Adj.: does the picture keep the recipe with it off?
   - A stock mode (Vivid): does it look different while peaking?

## F. Grain in Live View (CADCOLOR 0.26, core 0052, R5-19) - only on a card built from 0.26
The camera's own Monochrome Profile grain generator, given to a colour mode's Live View. It is per pixel: the grain
type and size are on stills only.
1. A colour recipe on Color Creator with Detail › Grain Med. The log should say
   `grain: live view of job key 9: the generator, gain 75, chroma 0`.
2. Does Live View show grain? On the debug card, the log line `grain: live view developments of job key N; the
   generator given G, written W (key K)` tells what happened:
   - **N = K, G and W counting up:** it works. Say how it looks: too strong or weak, smooth, and whether it shimmers.
   - **N is not K:** Live View uses another job key. Send the number.
   - **G = 0:** the stock pipeline gave those passes a case of its own.
3. (0.27: no grain colour any more.)
4. Low, Med, High: the strength steps should be visible. To make it stronger or weaker, `OMKIT.INI` `[grain] live = 150`
   (percent, 0 off) needs no rebuild.
5. Switch to a Monochrome Profile with its own grain: unchanged from stock. Video recording: any grain in movies?
   (Expect none: that is another job type.)
6. Any stutter or freeze in Live View: say so straight away (battery out). It runs on every frame.

7. Census for glow and vignette (debug card, core 0053). In Live View, spend about 5 s on each of:
   - a Colour Profile;
   - Art › Soft Focus;
   - Art › Pin Hole;
   - a Monochrome Profile with Shading -5.
   Then send the log. Its `grain: live view pass on CPU ...` lines list each pass's stage and stock blend case, and
   show what the ART filters add in Live View.

Glow and vignette in Live View are not built. The research note `research/LIVE-VIEW-EFFECTS-2026-12-11.md` says why and
what comes next.

## E. Grain types (CADCOLOR 0.25, R5-18) - only on a card built from 0.25
The card now carries OMKit's 11 grain tiles in `OMKIT/GRAIN`. Grain has never been on a still from Studio before.
1. Log at power-on: `effects on stills: grain service taken, 11 grain tiles, 11 of 11 grain types` and
   `grain: the look's grain by CADCOLOR: 11 tiles, slot 589888 bytes`. Any `no room for the tile slot`: say so.
2. A colour recipe on Color Creator (or a Colour Profile): Detail › Grain Med, then Grain type (it appears below Grain):
   front dial through the types. Take a still of a flat, mid-grey subject at each of two types, e.g. Tabular 400 and
   Cine 500T: the grain should look clearly different (fine vs coarse). Live View shows a per-pixel grain from 0.26 (F), not the type.
3. Grain colour Medium on one still: colour speckle in the grain.
4. Boot time: compare `ready` in the log with round 20's (2.2-2.9 s); the tiles add 11 header reads only.

## C. Studio as a filmstrip (CADCOLOR 0.23, R5-16) - only on a card built from 0.23
1. INFO on a Colour Profile: Live View full screen, the looks as frames along the foot. Left/Right or the rear dial
   move; the picture should change to each look as it is highlighted (any lag? flicker?). New look shows the profile's own.
2. INFO: the recipe card on and off. Front dial: Colour, Mono, Stock. Taps on a frame and on a tab.
3. Down on a card look, change something, MENU: saved under the same name, a gold dot on its frame. Up (More) on it:
   Restore card version - the card's look again. The same on a mono preset (Restore built-in version).
4. Mono tab from Colour Profile 2, OK: Monochrome Profile 2 is chosen (pill top right said so first).
5. Stock: chips, ART rows with I/II/III; OK chooses the mode and goes to shooting; Picture Mode screen opens the camera's.
6. Any crash: what was on screen and the last keys (the debug card's trace).

## 1. Effects on Color Creator (core 0044) - round 13: none seen
Round 13's log: the optics worker did "0 requests done" and grain said "job key 11", while Color Creator's stills are
job 9. Core 0044 gives Color Creator's effects job key 9.
- Color Creator, a recipe with Glow 5, Clarity 5, Vignette 5, a GND: take a still. Expect the effects in the JPEG.
- Log: `job key 9`, and the optics worker's requests done above 0.

## 2. Edit = in force, saved as you go (CADCOLOR 0.15, owner round 13)
No Save or Apply step. Each change shows over Live View at once and is in force on Color Creator. It is saved to the card
when you leave a tool (MENU) or the visit ends (half-press). One card write per tool visit, not per step.
- The keys inside a tool: section A. HOLD OK = reset that control, MENU = back.
- Change Contrast and Saturation: Live View follows at once (chip "Live").
- Half-press mid-edit, then INFO again: expect the same tool over Live View (no full-screen panel), the change kept.
- Power off and on: the change still there (saved), the recipe in force.
- A built-in look edited: becomes a new recipe on the first MENU back; later edits save into that one.
- Library full: "Not saved: too many recipes", the change still in force.
- Hold MENU in the workspace: the Reset sheet (this tool / every change back to the recipe as opened).

## 3. White balance (FW-4: the camera takes it only in an OK or INFO press)
- WB tool, change Mode or Fine tune: chip "INFO sets the WB"; press INFO. Expect the camera's WB to change.
  Log: `wb: mode N written, the camera reads N`. **Report the numbers** (Daylight 6, Shade 8, Cloudy 7 are inferred).
- OK anywhere in a tool also sends it. A half-press straight after a WB change: the recipe keeps it; the camera's WB
  follows at the next OK/INFO in Studio, or when the recipe is applied from the library.
- Library OK on a look: Daylight written (round 13 used the camera's WB by mistake).

## 4. Live Color Creator values (round 13: refused every time)
Saturation beyond +-2 made the core refuse the whole set (`its camera settings not given (-1)`). Now clamped.
- Edit Saturation/Contrast/Sharpness on Color Creator: no `not given` lines; Live View follows.

## 5. Next card only: mono in Color Creator (R5-9 experiment)
Not on the round-14 cards. When asked: `[CADCOLOR] cc_mono = red` in OMKIT.INI. Color Creator then renders black and
white through Studio's tables. Shoot a JPEG and a RAW: is the JPEG clean grey (no colour tint, no blotches in the sky,
skin smooth)? The RAW stays colour. Log: `experiment: Color Creator in monochrome, filter red`.
If clean: remove `cc_mono`, set `[CADCOLOR] mono_home = cc` (0.17). OK on a Monochrome recipe then stays on Color
Creator (log `color creator: monochrome <name>`); a colour recipe after it is colour again; power off and on keeps it.

## 5c. Checked round 15: the new tool screen (CADCOLOR 0.18) looked right (owner). Any lag drawing?

## 6. Still open
- R5-2 crashes soon after power-on (round 12: Studio opened 3.0-5.4 s after power-on, died 3-8 s later, each right
  after a Studio frame; opened at 10.6 s it lasted 3 minutes). A: power on, open Studio at once, scroll Looks then Art
  30 s, three times. B: wait 15 s first, the same. After a restart leave the camera on 10 s. Rename the logs
  `CORE-A.LOG`, `CORE-B.LOG`.
- R4-12 restarts in the Art list.
- Round 13's restart at ~21 s had no Studio activity before it (as R4-12).
