/* The recipe of the photos taken from now on, written by the camera into each of them (omkit3/DECISIONS.md D130; the text:
 * photonote.h): part of cadcolor.c, included after same_name. Core puts it into the EXIF of every JPEG and ORF while
 * the camera makes them (exif_comment), CADDRV into that of a JPEG made from a RAW in Play (raw_note). It is what
 * publish() makes the tables from, given in the same step. A photo in another picture mode gets it too: whoever reads it
 * compares the mode (ph_noted, photoshow.h) */
static int note_on;                         /* [CADCOLOR] remember = on (the default) */
static char note_text[PN_MAX + 1], note_raw[PN_MAX + 1];   /* the last ones given */
static char raw_name[LOOK_NAME + 1];        /* rawedit.h: the recipe of its look */
static const prof_t *note_from;             /* what note_text was made from, with ... */
static prof_t note_prof;
static u32 note_wanted;
static char note_name[LOOK_NAME + 1];
static int note_hold;                       /* the tables are for a photo's RAW under Studio (photoraw.h), not for photos: the
                                               note stays that of what Live View has */

/* p's note, with the profile's number and the recipe's name; 0 - none (nothing of ours in the photo, or black and white) */
static int note_make(u32 wanted, const prof_t *p, const char *name, char out[PN_MAX + 1])
{
    static struct pn_note n;                /* static: the core task's stack */
    u32 i;

    out[0] = 0;
    if (p->mono_on)
        return 0;
    for (i = 0; i < sizeof(n); i++)
        ((u8 *)&n)[i] = 0;
    for (i = 0; i < LOOK_NAME && name[i]; i++)
        n.name[i] = name[i];
    if (!i && !any_set(p) && !p->shot_ab && !p->shot_gm && !p->look_sharp && !col_any(p->look_x, RX_COUNT) &&
        !col_any(p->cells, FILM_CELLS))
        return 0;
    n.slot = (u8)(wanted == OMK_PROF_CC ? 0 : slot_of(wanted) + 1);
    for (i = 0; i < 12; i++) {
        n.hue[i] = p->hue[i];
        n.light[i] = p->light[i];
    }
    for (i = 0; i < COL_MIX; i++)
        n.mix[i] = p->mix[i];
    for (i = 0; i < COL_TINTS; i++)
        n.tints[i] = p->tints[i];
    n.balance = p->balance;
    n.blacks = p->blacks;
    n.whites = p->whites;
    n.ab = p->shot_ab;
    n.gm = p->shot_gm;
    for (i = 0; i < 3 && base_on(p); i++)
        n.base[i] = p->base[i];
    for (i = 0; i < RX_RGB_N; i++)
        n.rgb[i] = p->rgb[i];
    for (i = 0; i < RX_GRADE_N; i++)
        n.grade[i] = p->grade[i];
    for (i = 0; i < FILM_CELLS; i++)
        n.cells[i] = p->cells[i];
    if (p->film && p->film != film_bad && film_find(films, films_n, p->film) >= 0)
        n.film = p->film;                   /* else the tables have none of it either */
    if (p->curve.n && !rc_check(&p->curve))
        n.curve = p->curve;
    n.whole = PN_ALL;                       /* D240 */
    n.sharp = p->look_sharp;
    pn_x_get(p->look_x, &n);
    return pn_write(&n, out);
}

static int note_same(const char *a, const char *b)
{
    for (; *a && *a == *b; a++, b++)
        ;
    return *a == *b;
}
static void note_copy(char *to, const char *from)
{
    while ((*to++ = *from++) != 0)
        ;
}

/* Core task, from publish(): the note for `wanted`'s photos, given where it changed */
static void note_put(u32 wanted)
{
    static char t[PN_MAX + 1];              /* static: the core task's stack */
    const prof_t *p = 0;
    const char *raw;

    if (!note_on || note_hold)
        return;
    t[0] = 0;
    if (wanted == OMK_PROF_NONE && !cc_home && !(raw_on && raw_mono_on)) {
        u32 m = mode_now();                 /* a recipe of camera settings alone has no tables: its name and shift count */

        if (m != OMK_PROF_NONE && m != OMK_PROF_CC && !OMK_PROF_IS_MONO(m) && OMK_PROF_NUM(m) >= 1 && OMK_PROF_NUM(m) <= PROFILES)
            wanted = m;
    }
    if (wanted != OMK_PROF_NONE && !(tables_refused && !dirty)) {
        u32 k = slot_of(wanted);
        const u8 *a, *b;
        char name[LOOK_NAME + 1];
        u32 i;

        p = settings(k + 1);
        for (i = 0; i < LOOK_NAME; i++)     /* a visit's draft has no name yet */
            name[i] = p != &preview ? held[k].name[i] : raw_on ? raw_name[i] : 0;
        name[LOOK_NAME] = 0;
        a = (const u8 *)p;
        b = (const u8 *)&note_prof;
        for (i = 0; i < sizeof(*p) && a[i] == b[i]; i++)
            ;
        if (p != note_from || wanted != note_wanted || i < sizeof(*p) || !same_name(name, note_name) ||
            p->film) {                      /* else as it was: made once a change, not at every step */
            note_prof = *p;
            note_wanted = wanted;
            note_copy(note_name, name);
            note_make(wanted, &note_prof, name, t);
        } else
            note_copy(t, note_text);
    }
    note_from = p;
    if (!note_same(t, note_text) && !api->exif_comment(self, t[0] ? t : 0)) {
        note_copy(note_text, t);
        OMK_LOG_D(api, self, "photos' note: %s", t[0] ? t : "none");
    }
    raw = shown_partial ? "" : note_text;   /* a RAW's development does not wait for the part still to come */
    if (cad->raw_note && !note_same(raw, note_raw)) {
        note_copy(note_raw, raw);
        cad->raw_note(self, raw);
    }
}
