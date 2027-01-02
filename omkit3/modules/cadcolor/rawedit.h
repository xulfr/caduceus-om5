/* Recipes on a RAW in Play (part of cadcolor.c, as stripkeys.h; CADDRV's event "caddrv.raw_edit", ext/caddrv/raw.c).
 * On the Yes / No preview of the camera's RAW Data Edit > Current the front dial goes through one of Studio's lists, the
 * rear dial to the next list (Colour, Mono): your recipes and the films in the order Studio shows them, before the first one
 * "the profile in use" (the camera's own heading). The look goes to CADDRV (raw_look) and into `preview`, as a strip
 * look over Live View does; no profile, no camera setting and no file changes. That is without Studio's own screens over the
 * preview ([CADCOLOR] raw_studio = off, or a camera that did not show them); with them the dials open those, below */
#define RAW_LISTS 2
static struct lib_list raw_list;
static int raw_tab, raw_row[RAW_LISTS], raw_n;  /* the list, the row in each: -1 the profile in use; the rows it has */
static u32 raw_done;                        /* core task: the look whose tables are in force */

static const u8 raw_tabs[RAW_LISTS] = {LT_COLOUR, LT_MONO};
static const char *const raw_words[RAW_LISTS] = {"Colour: ", "Mono: "};

/* The recipes of list t into raw_list: raw_n of them, the first at raw_list.row[0] */
static void raw_build(int t)
{
    struct lib_kind c, m;
    int split = lib_split, n = 0;

    lib_split = 1;                          /* no Settings row */
    lib_group_n = -1;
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

/* ... and its tables */
static void raw_tables(const struct recipe *r, prof_t *p)
{
    unpack(r->v, p);
    p->mono_on = 0;
    p->curve = r->curve;
    base_from(p, r->x);
    film_cells(&r->look, p->cells);
    shift_of(&r->look, &p->shot_ab, &p->shot_gm);
    rest_from(p, r->x, r->v[EV_SHARP]);
    p->wb_ab = p->wb_gm = 0;                /* the camera develops with the recipe's own white balance */
    p->wb_kr = p->wb_kb = 0;
}

static void raw_colour(int i, caddrv_raw *o)
{
    static struct recipe r;                 /* static: the GUI task's stack */

    resolve(i, &r);
    raw_of(&r, o);
    raw_tables(&r, &preview);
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

/* ---- Studio over that preview (D390): the strip's own lists and tools, on a draft for this photo alone ----
 * A dial, INFO or the record button on the Yes / No opens it (a visit, OMK_UI_RAWEDIT), the keys are stripkeys.h's. The picture is the
 * camera's preview: the record button has it made again with what the strip is on, OK takes that (and has it made if it is not
 * yet) and goes back to the Yes / No, which saves it; MENU goes back too, with the look of the preview. What the strip does to the
 * look stays in the draft: no recipe, profile or setting changes (rs_on in ws_commit, drafts.h, preview_follow).
 * All of the strip's own state is changed for this one's while it is up, and back after it (rs_swap): Studio over Live View is as it was left */
struct rs_look { caddrv_raw o; prof_t p; int mono; };
static struct rs_look rs_want, rs_given;    /* of what the strip is on; of the preview */
static int rs_have;                         /* rs_given is there; else the preview is the profile's in use */
static int rs_kept;                         /* the state aside is this edit's: open where it was */
static int rs_busy, rs_studio = 1;          /* a preview is being made; [CADCOLOR] raw_studio */
static int rs_item = -1;                    /* where its lists were left, from one photo to the next */
static char rs_said[64];

#define RS_STATE(X) X(style) X(wsd) X(sk_first) X(mono) X(sk_mfirst) X(view) X(mono_item) X(mono_visit) X(no_dest) X(lib_scroll) \
    X(mono_scroll) X(tab_item) X(ws_channel) X(ws_zone) X(sk_went) X(ws_keep) X(ws_named) X(ws_id) X(sk_ack) X(sk_drop) X(tail) X(grp_open) \
    X(grp_last) X(grp_naming) X(np) X(ws_dest) X(ws_seen_id) X(cp_keep_due)
static struct {
#define X(v) __typeof__(v) v##_;
    RS_STATE(X)
#undef X
} rs_aside;

static void rs_exchange(void *a, void *b, u32 n)
{
    u8 *p = a, *q = b;

    for (u32 i = 0; i < n; i++) {
        u8 t = p[i];
        p[i] = q[i];
        q[i] = t;
    }
}
static void rs_swap(void)
{
#define X(v) rs_exchange(&v, &rs_aside.v##_, sizeof(v));
    RS_STATE(X)
#undef X
}

/* What the strip is on, into rs_want. 0 - nothing to develop with */
static int rs_look_now(void)
{
    static struct recipe r;                 /* static: the GUI task's stack */
    int it = sk_item();

    for (u32 i = 0; i < sizeof(rs_want); i++)
        ((u8 *)&rs_want)[i] = 0;
    if (sk_lib() && (it < 0 || it >= nlooks + MONO_PRESETS + (int)mono_lib.count))
        return 0;
    rs_want.mono = mono_visit;
    if (mono_visit) {
        raw_of_mono(sk_lib() ? mono_at(&mono_lib, mono_item) : &mono.draft, &rs_want.o);
        return 1;
    }
    if (sk_lib())
        resolve(it, &r);
    else
        ws_value(&wsd, &r);
    raw_of(&r, &rs_want.o);
    raw_tables(&r, &rs_want.p);
    return 1;
}
static int rs_stale(void)
{
    const u8 *a = (const u8 *)&rs_want, *b = (const u8 *)&rs_given;
    u32 i;

    if (!rs_look_now())
        return 0;
    for (i = 0; i < sizeof(rs_want) && a[i] == b[i]; i++)
        ;
    return !rs_have || i < sizeof(rs_want);
}

/* Before a frame: the record button's sign, and the look the preview has */
static void rs_style(void)
{
    static const char iso[] = "A photo keeps the ISO it was taken with";
    int stale = rs_stale();

    style.photo_can = style.photo_on = style.photo_cover = style.photo_view = style.photo_close = 0;
    style.photo_name = style.photo_say = 0;
    style.wb_pending = 0;
    style.photo_sign = SK.sub && SK.sub != SB_CARD ? 0 : 1 + stale;
    style.photo_note = SK.sub == SB_CARD ? 0 : rs_said;
    if (!sk_lib() && !SK.more && (mono_visit ? mono.tool == MT_ISO : style.ws_tool == WT_ISO))
        sk_say(iso);
    else if (style.message == iso || mono.message == iso)
        sk_say(0);
}

static void rs_says(const char *name, int edited)
{
    u32 n = 0;

    rs_said[0] = 0;
    put_text(rs_said, sizeof(rs_said), &n, "Preview: ");
    put_text(rs_said, sizeof(rs_said), &n, name);
    while (n && rs_said[n - 1] == ' ')
        rs_said[--n] = 0;
    if (edited)
        put_text(rs_said, sizeof(rs_said), &n, ", edited");
}

/* The camera's preview with what the strip is on. 1 - it has it (now, or already) */
static int rs_give(void)
{
    static char title[40];
    const char *name;
    int edited, it = sk_item();
    u32 n = 0, gen;

    if (!rs_stale())
        return 1;
    if (rs_busy) {
        sk_say("Still developing: press again");
        return 0;
    }
    edited = sk_changed();
    name = mono_visit ? mono_at(&mono_lib, sk_lib() ? mono_item : mono.source < 0 ? 0 : mono.source)->name :
           looks[sk_lib() ? it : wsd.src < 0 ? 0 : wsd.src].name;
    rs_says(name, edited);
    title[0] = 0;
    put_text(title, sizeof(title), &n, raw_words[lib.tab == LT_MONO]);
    put_text(title, sizeof(title), &n, rs_said + 9);        /* past "Preview: " */
    raw_gen = 0;
    for (int i = 0; i <= LOOK_NAME; i++)
        raw_name[i] = i < LOOK_NAME ? name[i] : 0;
    preview = rs_want.p;
    preview_k = rs_want.mono ? -1 : (int)raw_slot(0);
    raw_mono_on = rs_want.mono;
    dirty = 1;
    gen = cad->raw_look(self, &rs_want.o, title);
    raw_gen = gen;
    rs_have = gen != 0;
    if (!gen) {
        rs_says("profile in use", 0);
        sk_say("Not possible with this recipe");
        api->log(self, OMK_LOG_WARN, "raw edit: %s refused", title);
        return 0;
    }
    rs_given = rs_want;
    show_soon();
    OMK_LOG_D(api, self, "raw edit: %s", title);
    return 1;
}
/* The record button: the preview, and the strip in one line so that the photo is seen; again, with nothing new, the strip back.
 * The dials go on as they are in the one line, Up, Down and MENU open it */
static void rs_update(void)
{
    int stale = rs_stale();

    if (rs_give() && !SK.rail && !SK.sub)
        SK.fold = stale || !SK.fold;
}

static void rs_closed(void)
{
    rs_item = sk_lib() ? sk_item() : mono_visit ? nlooks + mono.source : wsd.src;
    visit = 0;
    rs_on = 0;
    lib_raw = 0;
    rs_swap();
    rs_kept = 1;
    if (style.strip.on)
        sk_probe();
}
static void rs_over(u32 gen, u32 reason, void *ctx)     /* ended by CADDRV: the edit left, the shutter, sleep */
{
    (void)reason;
    (void)ctx;
    if (rs_on && gen == visit)
        rs_closed();
}
static void rs_end(void)
{
    u32 gen = visit;

    rs_closed();
    cad->visit_end(self, gen);
}
static int rs_use(void)                     /* OK: 1 - the visit is over */
{
    if (!rs_give())
        return 0;
    rs_end();
    return 1;
}

static int rs_open(void)
{
    int home[2], it = rs_item, tab;

    if (!rs_studio || !raw_on || rs_on || visit || !studio_on || !style.strip.on)
        return 0;
    collect_job();
    mono_collect();
    if (!save_free() || studio_apply_job || ws_commit_due)
        return 0;                           /* a recipe is still being saved: the next time */
    lib_raw = 1;
    for (tab = 0; tab < RAW_LISTS; tab++) {     /* the recipe it was on, else the first there is */
        raw_build(tab);
        if (it < 0 && raw_n)
            it = raw_list.row[0];
        if (lib_find(&raw_list, it) >= 0)
            break;
        if (tab == RAW_LISTS - 1 && it >= 0 && it == rs_item) {
            it = rs_item = -1;
            tab = -1;
        }
    }
    if (tab == RAW_LISTS) {
        lib_raw = 0;
        return 0;
    }
    visit = cad->visit_begin(self, OMK_UI_RAWEDIT, rs_over, 0);
    if (!visit) {
        lib_raw = 0;
        return 0;
    }
    ph_choose(0, 0);
    home[0] = style.home[0];
    home[1] = style.home[1];
    if (!rs_kept) {                         /* from Studio as it is */
#define X(v) { const u8 *a = (const u8 *)&v; u8 *b = (u8 *)&rs_aside.v##_; for (u32 i = 0; i < sizeof(v); i++) b[i] = a[i]; }
        RS_STATE(X)
#undef X
    } else
        rs_swap();
    rs_on = 1;
    SK.hide = SH_SHOWN;
    style.home[0] = home[0];
    style.home[1] = home[1];
    style.strip.on = 1;
    style.message = mono.message = 0;
    tail = 0;
    if (!rs_kept) {
        rs_kept = 1;
        no_dest = 1;
        view.open = 1;
        view.slot = 0;
        view.count = nlooks;
        view.applied = -1;
        view.cursor = colour_first();
        style.page = ST_LIBRARY;
        style.sheet = SH_NONE;
        style.editing = -1;
        style.renaming = 0;
        style.stock_ed = 0;
        SK.sub = SB_NONE;
        SK.rail = SK.more = SK.fold = SK.stk = SK.adding = SK.opts = 0;
        SK.opt = -1;
        ws_keep = 0;
        wsd.dirty = 0;
        grp_open = grp_naming = 0;
        for (int i = 0; i < GR_SETS + NK_COUNT; i++)
            grp_last[i] = 0;
        for (int i = 0; i < LIB_TABS_ALL; i++)
            tab_item[i] = -100;
        mono_open(&mono, &mono_lib, 0, -1);
        mono_visit = 0;
        lib_scroll = mono_scroll = 0;
        library_focus(it);
        if (!rs_have)
            rs_says("profile in use", 0);
    }
    if (mono_visit ? mono_draw() : shelf_draw()) {      /* the camera's Yes / No stays as it is, with today's dials */
        rs_end();
        api->log(self, OMK_LOG_WARN, "raw edit: Studio not shown over it: the dials alone");
        return 0;
    }
    OMK_LOG_D(api, self, "raw edit: Studio over the preview (visit %u)", visit);
    return 1;
}

static void rs_key(const omk_ev_raw_edit *d)
{
    omk_ev_pm_key k;

    for (u32 i = 0; i < sizeof(k); i++)
        ((u8 *)&k)[i] = 0;
    k.key = d->key;
    k.steps = d->steps;
    k.x = d->x;
    k.y = d->y;
    if (k.key == OMK_KEY_TOUCH)
        strip_touch(&k);
    else
        strip_keys(&k);
}

static void raw_over(void)
{
    if (!raw_on)
        return;
    if (rs_on)
        rs_end();
    rs_kept = rs_have = 0;
    raw_gen = 0;
    raw_mono_on = 0;
    if (!visit)
        preview_k = -1;
    raw_on = 0;
    dirty = 1;
}

/* The entry "Current" of Play's RAW Data Edit, which leads into Studio, by that name */
static void raw_entry_name(void)
{
    static int named;                       /* 1 given, 0 the camera's, -1 refused */
    int want = rs_studio && studio_on && style.strip.on;

    if (named < 0 || named == want || cad->version < 14 || !cad->pm_name)
        return;
    named = cad->pm_name(self, OMK_NAME_RAW_CURRENT, want ? "Studio" : 0) ? -1 : want;
}

static void on_raw(omk_ev *ev, void *data, void *ctx)
{
    const omk_ev_raw_edit *d = data;

    (void)ctx;
    rs_busy = d->busy != 0;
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
    } else if (d->what == OMK_RAW_KEY && rs_on) {
        rs_key(d);
    } else if (d->what == OMK_RAW_KEY || d->what == OMK_RAW_SHOWN || (d->what == OMK_RAW_DIAL && d->steps)) {
        if (rs_open() || (d->what == OMK_RAW_DIAL && (d->busy || raw_dial(d))))
            return;                         /* busy: a turn without Studio is not counted */
        api->next(ev);
    } else {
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
