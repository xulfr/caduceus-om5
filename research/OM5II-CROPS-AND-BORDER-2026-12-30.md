# Crop modes and a border on the OM-5 Mark II (2026-12-30)

Question: can the OM-5 Mark II do what caduceus-om3 v0.42.1 does with its crop modes (XPan, 21:9, 5:4, with frame lines and focus
inside) and its borders? Yes, all of it, each by a way of its own. E148 1.100, static analysis, checked against the image's own
tables on the host; Studio's side also in OM-Emu. **Nothing here is camera-tested**, and the emulator develops no picture.

The working details are with the code: `docs/platform/om5m2/crop.md` and `border.md` in patches 0080 and 0081. What is worth
knowing beyond them:

- **The photo's shape** is one byte of the shooting parameters, S+28820, 1 to 9. The menus' setting (269) offers 1 to 4 and 9, but
  every size table (JPEG sizes, crops, previews, the RAW's AspectFrame) has nine rows and nothing checks for a menu value. So a new
  shape is a row, not a hook in each reader. Rows 6 (7:6) and 7 (6:5) are free: no menu, no ART filter and no scene mode gives them.
- **Frame lines** come from a style number that the chooser at 0x60eb095f stores; 0x60eb0c2b is its one way out. The style table has
  rows that it marks as off, with room for a rectangle each. Viewfinder Styles 1 and 2 use another table, left alone.
- **Initialised data has a second address.** What the image holds from 0x60257800 to at least 0x60282300 is copied to RAM (+ 0x1bdb2c0) when the camera
  starts, and only the copy is read. The style table (0x61e51ffc, read at 0x60df0e06) and sixteen of the size tables are there. The
  first build wrote to the image's own copy: no error, and no frame lines in OM-Emu. A table without any reference to its address
  in the code is a sign of this; so look for its bytes in the emulator's RAM.
- **Focus** has two users of the shape: the grid the user moves in (0x612523a8) and the autofocus's window (0x607d637e). The shape's row
  gives the rows of targets. A 65:24 crop of a 16:9 grid keeps rows 3 to 7 (counted from 0 on the 4:3 grid).
- **The border** is painted, not masked, on a still: the JPEG is encoded straight from the last pass, so the buffer before it (0x1000)
  is the last place where the picture can be changed. That buffer is the whole 4:3 frame: the crop is cut from it later, so the
  border has to know the shape.
- **The OM-3's way does not carry over.** Its addresses, its size tables and its pass to the outputs are others; only the idea and
  the list of shapes are the same.

Limits, by design or left: RAW alone, High Res Shot and movies keep the camera's shape and have no border; the live histogram and the
phone's picture follow the base shape; other programs may call XPan 7:6 and 21:9 6:5 where they read the shape's name; the first
second or two after power-on, before core loads, takes the base shape.

Left open for the camera: whether the camera's playback shows the long shapes as they are, burst and bracketing with a crop, and how
the soft inner edge of the border looks in Live View.
