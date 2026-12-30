/* D230..D233: the ISO of the recipe in force on the camera, the photographer's own kept and given back (isohold.h). Part of
 * cadcolor.c; the core task's. The writing itself is CADDRV's (iso_set), in the GUI task as the camera's own dial does it */
static struct iso_hold iso_acc;
static int iso_on;                          /* [CADCOLOR] iso; off: what is held is still given back */
static int iso_dirty;                       /* the account changed since ISO.DAT was written */

static int iso_write(void)
{
    u8 b[IH_BYTES];
    omk_file *f = api->file_open(self, IH_FILE, "w");
    u32 w = 0;

    ih_write(&iso_acc, b);
    if (f) {
        w = api->file_write(f, b, sizeof(b));
        api->file_close(f);
    }
    iso_dirty = 0;                          /* not asked again and again of a card that refuses */
    if (w != sizeof(b))
        api->log(self, OMK_LOG_WARN, "iso: %s not written: your own ISO is kept until power-off only", IH_FILE);
    return w == sizeof(b);
}

/* Boot: the account from before the power-off */
static void iso_read(void)
{
    u8 b[IH_BYTES + 1];
    omk_file *f = boot_there(IH_FILE) ? api->file_open(self, IH_FILE, "r") : 0;
    u32 n = 0;

    iso_on = api->cfg_bool(self, "iso", 1);
    if (f) {
        n = api->file_read(f, b, sizeof(b));
        api->file_close(f);
    }
    if (!ih_read(b, n, &iso_acc) && f)
        api->log(self, OMK_LOG_WARN, "iso: %s not read (%u bytes)", IH_FILE, n);
}

static void sk_iso(int now, int yours);
static void iso_step(void)
{
    u32 custom = cad->pm_custom ? cad->pm_custom() : 0, p, k;
    const char *name = 0;
    int cur, want = 0, value = 0;
    struct iso_hold next;
    enum ih_act act;
    u32 key;

    if (iso_dirty && !visit && !api->card_busy())
        iso_write();
    if (!cad->iso_get || raw_on || (visit && sp_active) || (custom_on && custom != cm_t.last))
        return;                             /* a RAW in Play; a stock mode only shown; custom_poll has not seen the dial yet */
    cur = cad->iso_get();
    sk_iso(cur, custom <= CM_SLOTS && iso_acc.m[custom].held ? iso_acc.m[custom].user : -1);
    if (cur < 0)
        return;                             /* a movie, AUTO, SCN: as it is until a stills mode is back */
    p = found_mode();
    k = OMK_PROF_NUM(p) - 1;
    if (iso_on && p != OMK_PROF_NONE && p < 0x20 && k < PROFILES) {
        if (OMK_PROF_IS_MONO(p))
            want = mono_fx[k][MFX_ISO];
        else if (own[k].on) {
            want = own_x[k][RX_ISO];
            name = held[k].name;
        }
    }
    want = rx_iso_camera(want);
    key = ih_key(p, name, LOOK_NAME, want);
    next = iso_acc;                         /* decided on a copy: nothing is changed while the card is not free */
    act = ih_see(&next, custom, cur, want, key, &value);
    if (act == IH_NONE) {
        iso_acc = next;
        return;
    }
    if (act == IH_TAKE && api->card_busy())
        return;                             /* theirs is on the card before the recipe's is put over it */
    ih_done(&next, custom, act, cur, want, key);
    iso_acc = next;
    if (act == IH_TAKE)
        iso_write();
    else
        iso_dirty = 1;
    if (cad->iso_set(self, custom, value))
        api->log(self, OMK_LOG_WARN, "iso: %d not taken", value);
    else
        api->log(self, OMK_LOG_INFO, act == IH_BACK ? "iso: your own back: %d" : "iso: the recipe's: %d (yours is %d)", value,
                 iso_acc.m[custom].user);
}
