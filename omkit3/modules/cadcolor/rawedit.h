/* Recipes on a RAW in Play (part of cadcolor.c, as stripkeys.h; CADDRV's event "caddrv.raw_edit", ext/caddrv/raw.c).
 * On the Yes / No preview of the camera's RAW Data Edit > Current the front dial goes through one of Studio's lists, the
 * rear dial to the next list (Colour, Film, Mono): the films, and your recipes in the order Studio shows them, before the first one
 * "the profile in use" (the camera's own heading). The look goes to CADDRV (raw_look) and into `preview`, as a strip
 * look over Live View does; no profile, no camera setting and no file changes */
#define RAW_LISTS 3
static struct lib_list raw_list;
static int raw_tab, raw_row[RAW_LISTS], raw_n;  /* the list, the row in each: -1 the profile in use; the rows it has */
static u32 raw_done;                        /* core task: the look whose tables are in force */

static const u8 raw_tabs[RAW_LISTS] = {LT_COLOUR, LT_FILM, LT_MONO};
static const char *const raw_words[RAW_LISTS] = {"Colour: ", "Film: ", "Mono: "};

/* The recipes of list t into raw_list: raw_n of them, the first at raw_list.row[0] */
static void raw_build(int t)
{
    struct lib_kind c, m;
    int split = lib_split, n = 0;

    lib_split = 1;                          /* no Settings row */
    lib_kinds(&c, &m);
    lib_build(&raw_list, raw_tabs[t], &c, &m, 0);
    if (raw_list.tab != raw_tabs[t])
        raw_list.n = 0;                     /* none of this kind */
    lib_split = split;
    for (int i = 0; i < raw_list.n; i++)
        if (raw_list.row[i] >= 0 && raw_list.row[i] < nlooks + MONO_PRESETS + (int)mono_lib.count)
            raw_list.row[n++] = raw_list.row[i];
    raw_n = n;
}

/* The home profile of a kind: its number is the one the look's shot carries (its settings stay) */
static u32 raw_slot(int mono)
{
    int k = style.home[mono];
    return k >= 0 && k < PROFILES ? (u32)k : HOME_DEFAULT;
}

/* A recipe as a development takes it, its colour tables apart (GUI task) */
static void raw_of(const struct recipe *r, caddrv_raw *o)
{
    u16 cells[LOOK_CELLS];
    s16 v[LOOK_CELLS];
    u32 k = raw_slot(0);

    look_cells(&r->look, k, cells, v);      /* 12 saturations, Contrast, Sharpness, Highlights, Midtones, Shadows */
    for (int j = 0; j < 12; j++)
        o->sat[j] = v[j];
    o->contrast = v[12];
    o->sharp = r->v[EV_SHARP];               /* below -2 too, as prof_sharp */
    o->high = v[14];
    o->mid = v[15];
    o->shadow = v[16];
    o->prof = OMK_PROF_COLOR(k + 1);
    o->wb = (s16)rx_wb_camera(r->x[RX_WB]);
    o->kelvin = (s16)(o->wb >= 0 && r->x[RX_WB] == RXW_KELVIN ? rx_kelvin(r->x[RX_KELVIN]) : 0);
    o->wb_shift = r->look.wb_on != 0;
    o->wb_ab = r->look.wb_ab;
    o->wb_gm = r->look.wb_gm;
    o->fx = fx_of(r->x);
}

static void raw_colour(int i, caddrv_raw *o)
{
    static struct recipe r;                 /* static: the GUI task's stack */

    resolve(i, &r);
    raw_of(&r, o);
    unpack(r.v, &preview);
    preview.mono_on = 0;
    preview.curve = r.curve;
    base_from(&preview, r.x);
    film_cells(&r.look, preview.cells);
    shift_of(&r.look, &preview.shot_ab, &preview.shot_gm);
    rest_from(&preview, r.x, r.v[EV_SHARP]);
    preview.wb_ab = preview.wb_gm = 0;      /* the camera develops with the recipe's own white balance */
    preview.wb_kr = preview.wb_kb = 0;
}

static void raw_of_mono(const struct mono_look *l, caddrv_raw *o)
{
    signed char fx[MFX_N];

    o->filter = l->v[MC_FILTER];
    o->level = l->v[MC_LEVEL];
    o->toning = l->v[MC_TONING];
    o->grain = l->v[MC_GRAIN];
    o->contrast = l->v[MC_CONTRAST];
    o->sharp = l->v[MC_SHARP];
    o->shading = l->v[MC_SHADING];
    o->high = l->v[MC_HIGH];
    o->mid = l->v[MC_MID];
    o->shadow = l->v[MC_SHADOW];
    o->prof = OMK_PROF_MONO(raw_slot(1) + 1);
    o->wb = -1;
    mono_fx_values(l, fx);
    o->fx = mono_fx_of(fx);
}

/* Give the look at the lists' place. 1 - the camera has it */
static int raw_give(void)
{
    static caddrv_raw o;
    char title[32];
    const char *name = 0;
    int row = raw_row[raw_tab], item, mono = 0, n = 0;
    u32 gen;

    raw_gen = 0;
    if (row >= 0 && row < raw_n) {
        for (u32 i = 0; i < sizeof(o); i++)
            ((u8 *)&o)[i] = 0;
        item = raw_list.row[row];
        mono = item >= nlooks;
        if (mono)
            raw_of_mono(mono_at(&mono_lib, item - nlooks), &o);
        else
            raw_colour(item, &o);
        name = mono ? mono_at(&mono_lib, item - nlooks)->name : looks[item].name;
        for (const char *w = raw_words[raw_tab]; *w; w++)
            title[n++] = *w;
        for (int i = 0; i < LOOK_NAME && name[i]; i++)
            title[n++] = name[i];
        title[n] = 0;
        for (int i = 0; i <= LOOK_NAME; i++)
            raw_name[i] = i < LOOK_NAME ? name[i] : 0;
    }
    /* a monochrome shot has no tables of ours, the profile in use has its own */
    preview_k = name && !mono ? (int)raw_slot(0) : -1;
    raw_mono_on = mono;
    dirty = 1;
    gen = cad->raw_look(self, name ? &o : 0, name ? title : 0);
    raw_gen = gen;                          /* the profile in use has tables to put back too */
    if (name && gen)
        OMK_LOG_D(api, self, "raw edit: %s", title);
    else if (name)
        api->log(self, OMK_LOG_WARN, "raw edit: %s refused", title);
    return !name || gen;
}

static int raw_dial(const omk_ev_raw_edit *d)
{
    int turn = d->steps > 0 ? 1 : d->steps < 0 ? -1 : 0;

    if (!raw_on || !turn)
        return 0;
    if (d->key == OMK_KEY_DIAL_REAR) {
        for (int i = 0; i < RAW_LISTS; i++) {   /* the next list with a recipe */
            raw_tab = (raw_tab + turn + RAW_LISTS) % RAW_LISTS;
            raw_build(raw_tab);
            if (raw_n)
                break;
        }
        if (!raw_n)
            return 0;
        if (raw_row[raw_tab] < 0 || raw_row[raw_tab] >= raw_n)
            raw_row[raw_tab] = 0;
    } else if (d->key == OMK_KEY_DIAL_FRONT) {
        int all = raw_n + 1, at;            /* -1 .. raw_n - 1, round */
        if (!raw_n)
            return 0;
        at = (raw_row[raw_tab] + 1 + d->steps) % all;
        raw_row[raw_tab] = (at < 0 ? at + all : at) - 1;
    } else
        return 0;
    return raw_give();
}

static void raw_over(void)
{
    if (!raw_on)
        return;
    raw_gen = 0;
    raw_mono_on = 0;
    if (!visit)
        preview_k = -1;
    raw_on = 0;
    dirty = 1;
}

static void on_raw(omk_ev *ev, void *data, void *ctx)
{
    const omk_ev_raw_edit *d = data;

    (void)ctx;
    if (d->what == OMK_RAW_OPEN) {
        u32 p = api->prof_get();
        raw_over();
        if (visit)
            return;
        late_take();                        /* the Monochrome recipes, as a visit's start */
        for (int i = 0; i < RAW_LISTS; i++)
            raw_row[i] = -1;
        raw_tab = p != OMK_PROF_NONE && p != OMK_PROF_CC && OMK_PROF_IS_MONO(p) ? RAW_LISTS - 1 : 0;
        raw_build(raw_tab);
        raw_on = 1;
    } else if (d->what == OMK_RAW_CLOSE) {
        raw_over();
    } else if (d->what != OMK_RAW_DIAL || !raw_dial(d)) {
        api->next(ev);
    }
}

/* Core task: publish as always; then, once the RAW edit's look has its tables in force, the camera may develop. Tables
 * that wait for the camera's own gamma, tone or mode (shown_partial) do not hold it: only a development tells those, and
 * the next one is this look's. The edit's first preview, before any dial, has told them, unless it was an ART filter's */
static void raw_publish(u32 wanted)
{
    u32 g = raw_on ? raw_gen : pr.gen;      /* ... or of a photo under Studio (photoraw.h) */

    if ((raw_on && raw_mono_on) || (!raw_on && g && pr.k < 0))
        wanted = OMK_PROF_NONE;
    if (g && g != raw_done)
        dirty = 1;                          /* the preview was written under an earlier publish */
    note_hold = !raw_on && g != 0;
    publish(wanted);
    if (g && g != raw_done && g == (raw_on ? raw_gen : pr.gen) && wanted == shown && !dirty) {
        raw_done = g;
        cad->raw_ready(self, g);
    }
}
