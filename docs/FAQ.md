# Questions

These answers are for the release after **v0.3.0-alpha1** ([what is new](RELEASE-NOTES-NEXT.md)). Answers about the old flashed builds are at the end.

**Is it safe?** It is an experimental alpha that has run on one camera. It is unofficial firmware, any modified firmware carries a risk, and recovery cannot be guaranteed. Read [Safety](SAFETY.md) before installing.

**Which cameras?** The OM-5 Mark II on firmware 1.1 only. The original OM-5 has a separate [pre-alpha for testers](OM5_PREALPHA.md), with no working version.

**What gets flashed?** OMKit's loader, once. Everything else is files in the `OMKIT` folder on the SD card. [Install](INSTALL-OMKIT.md).

**How do I open Studio?** **OK** (control panel), **Picture Mode**, **OK**. [Using it](USING-OMKIT.md).

**How do I add my own recipes from a computer?** Open the card's `OMKIT/CADCOLOR/RECIPES.TXT` in [LookLab](https://xulfr.github.io/caduceus-om5/looklab/), add or change recipes and save it back: [Your recipes](RECIPES.md). (v0.3.0-alpha1 reads `OMKIT/CADCOLOR/STUDIO.BIN` instead.)

**What is the difference between a film and a recipe?** A film is what you start from and never changes. A recipe is what you make.

**Are my v0.3.0-alpha1 recipes kept?** No. Copy your `OMKIT` folder to your computer before updating: [release notes](RELEASE-NOTES-NEXT.md#before-you-update-from-v030-alpha1).

**Why can't I see halation, glow or clarity on the screen?** They are applied to the photo only, and the photo takes longer to save.

**The camera froze.** It does not restart itself: take the battery out. Then send `OMKIT/LOG/CORE.LOG` with a [report](https://github.com/xulfr/caduceus-om5/issues/new).

**How do I turn it off?** Take the card out, or hold **OK** while switching on: the camera starts as stock. Holding **INFO** instead starts OMKit without extensions.

**How do I remove it?** Delete `OMKIT` from the card, then flash OM's own firmware 1.1: [Safety › Going back](SAFETY.md#going-back-to-oms-firmware).

## Old flashed builds (v0.1 and v0.2)

These answers do not apply to the current release. See also [Install, old builds](INSTALL.md) and [Using it, old builds](USING.md).

**Why only three look slots, when the OM-3 has twenty?** The OM-3's firmware had hundreds of kilobytes of room that
its project could open up and prove on a camera. The OM-5 Mark II has about six kilobytes spread over ten places.
The three slots are OM's own Color Profiles, which were still inside the firmware, hidden; a look is written into
a slot's own settings, which costs almost no code. Ten looks ride on the card and INFO swaps them in.

**Why no grain, Glow, Halation, split toning, Blacks / Whites?** No room, and each needs its own research on this
camera's image processor. Looks made for the OM-3 that use them lose those parts here.

**Do I need the card in the camera?** Only to choose a look. A chosen look is stored in the camera.

**Can I use look files from the OM-3 or the E-P7?** From the release after v0.3.0-alpha1, yes: leave them in that camera's own folder on the card, `OM3MOD` or `EP7MOD`, and choose from them in Studio (**Up**, **Add recipes**), or open them in [LookLab](https://xulfr.github.io/caduceus-om5/looklab/) and save for the OM-5. LookLab's library
has the OM-3 project's looks, adapted.

**The look's name did not appear.** The name is the title of the Picture Mode screen while the highlight is on the
strip of picture modes, and the top line of the super control panel while its Picture Mode cell is highlighted.
Names have at most 12 characters. (An empty slot's title reads "Picture Mode" after you visit the rows below, until
you move along the strip.)

**Can OM update the camera afterwards?** Yes; an official update replaces all of this.

**Who makes this?** Volunteers. It builds on Caduceus for the E-P7 (cakelesscoder) and for the OM-3
(androidfanman), and on fishcu's PEN-F research. The project is open for the community to carry on.
