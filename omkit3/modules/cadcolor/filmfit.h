/* A film taken apart (omkit3/DECISIONS.md D341): the four parts of its colour tables, each either the film's own, to the
 * byte, or Studio's sliders over the camera's own tables (RX_PARTS, recipemix.h). Opening a part sets its sliders to what the
 * film does there (filmfit_data.h: fitted to OMKit's bundled films by tools/filmfit), so an edit starts from the film and a
 * slider at 0 is the camera's own. Nothing is opened until a part is edited: a film as it comes stays exact.
 *
 * Plain C, also built on the host (tests/test_filmfit.c) */
#ifndef FILMFIT_H
#define FILMFIT_H

#include "recipemix.h"
#include "film.h"

/* One more part of a recipe that has nothing of a film's: the tints, their balance and the colour grade */
#define FF_GRADING 16

/* The parts (enum film_part) of film id that have slider values: 0 for a film file of the photographer's own, and for one
 * no slider reaches (Solarised); a film a recipe brought has those LookLab gave it (film.h). Such a part can be switched or swapped, not opened */
int ff_has(u32 id);
/* Opens these parts of r's film, those that are still the film's and have values: what r sets goes over them. A black and white
 * film's colour mix and saturation open together. The parts opened */
int ff_open(struct recipe *r, int parts);
/* r as its sliders should show it: every part that can be opened, opened. r is as it was */
void ff_shown(const struct recipe *r, struct recipe *out);
/* r gets one part (enum film_part, FF_GRADING) of `from`, in place of its own. Exact where r has the same film, or none yet (it
 * then takes that film's, and keeps its other parts); else as sliders. 1 - done, 0 - not possible: that film's part has no
 * values, r is as it was */
int ff_take(struct recipe *r, const struct recipe *from, int part);
/* Where a part of r comes from: FF_CAMERA nothing is set, FF_FILM a film's as it is (*id: also one taken over as sliders and not
 * changed since), FF_OWN anything else */
enum ff_source { FF_CAMERA, FF_FILM, FF_OWN };
int ff_source(const struct recipe *r, int part, u32 *id);

#endif
