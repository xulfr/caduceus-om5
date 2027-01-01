# Film fit: Studio's sliders from a film's colour tables

Where `omkit3/modules/cadcolor/filmfit_data.h` comes from: Studio's sliders set to what each of OMKit's bundled films does (omkit3 D341).
C, built on CADCOLOR's own sources, so the model is the one Studio uses (`photocol.c`, `colmap.c`, `recipemix.c`, `film.c`).

- `stock.mjs`: the camera's own tables for a Colour Profile, from OM-Emu. OM's data: never commit them, nor put them on the site.
- `pix.py N | scene cp.ispb > scene.bin`: test colours (LookLab's samples, greys, patches) as light in front of the colour stage.
- `fit FILM scene.bin STOCK MODES`: integer coordinate descent with random restarts. Modes: `A` today's sliders, `B` with Cb/Cr gains,
  `C` the film's tone kept, `M` `S` `T` one part alone (matrix, sectors, gamma and tone). Prints mean dE2000, 95th percentile, % above 3.
- `table.py FIT FILMS SCENE STOCK`: every film's parts (`M` `S` `U`, or `N` `U`), written as `filmfit_data.h`. Run it again when OMKit's films change.
- `ev`, `ev2`: distances between blocks; each part switched off, strength, edits over what the sliders miss.

Build: `gcc -O3 -ffast-math -I../../omkit3/modules/cadcolor -I../../omkit3/ext/caddrv -IOMKIT/src/sdk/include fit.c` with the four
sources above and `looks.c -lm`. A film's block is the `ISPB` section of its `.ISP` (`ispb.py`).

Stages, in order: light (linear, white balanced, after the camera's matrix, 0..1 = 1.06 x RAW white); 3 x 3 matrix Q7, clipped at 0 and
1; gamma per channel, 256 nodes at i/255, out 0..4095; BT.601 Y Cb Cr with the gains (144 and 182 of 256 are 1); tone on Y alone, 256
nodes at i/256, out 0..1023; twelve sectors in two banks of six, added up; to sRGB-encoded R G B.
