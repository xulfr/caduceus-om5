#include "mono.h"
#include "effects.h"

/* Monochrome Profile p's settings (pmkey.h, API 32): the camera's own refresh copies these for picture mode 57 + p */
static const u16 mono_base[MC_COUNT] = {1007, 1012, 1003, 999, 994, 990, 1017, 1021, 1022, 1023};
static const signed char mono_lo[MC_COUNT] = {0, 0, 0, 0, -2, -2, -5, -7, -7, -7};
static const signed char mono_hi[MC_COUNT] = {8, 3, 4, 3, 2, 2, 5, 7, 7, 7};
static const signed char mono_neutral[MC_COUNT] = {0, 2, 0, 0, 0, 0, 0, 0, 0, 0}; /* stock: level 2 (hsl.s: 1011 = 2) */
/* The filter values in the order the camera's own mono_dial steps them (its descriptor list from None: research/
 * OM5II-MONO-FILTER-CP-2026-11-17.md) */
static const signed char mono_filter_order[9] = {0, 1, 2, 3, 6, 7, 8, 4, 5};
static const char *const mono_filters[9] = {"None", "Yellow", "Orange", "Red", "Green", "Yellow-Green", "Magenta", "Blue",
                                       "Cyan"};
/* Toning as Monotone's Picture Tone row lists it (the shared row 0x83); not yet seen on the camera */
static const char *const mono_tonings[5] = {"None", "Sepia", "Blue", "Purple", "Green"};
static const char *const mono_grains[4] = {"Off", "Low", "Standard", "High"};
static const char *const mono_labels[MC_COUNT] = {"Colour filter", "Filter level", "Toning", "Film grain", "Contrast",
                                             "Sharpness", "Shading", "Highlights", "Midtones", "Shadows"};
static const char *const mono_paths[2] = {"MONOA.DAT", "MONOB.DAT"};

const struct mono_look mono_presets[MONO_PRESETS] = {
    {"Neutral", {0, 2, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"Red Filter", {3, 2, 0, 0, 1, 0, 0, 0, 0, 0}},
    {"Yellow Sky", {1, 1, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"Sepia Print", {0, 2, 1, 0, -1, 0, -1, 0, 0, 1}},
    {"Grain Std", {0, 2, 0, 2, 1, 0, 0, 0, 0, 0}},
    {"Hard Mono", {2, 3, 0, 1, 2, 1, -2, 2, 0, -2}},
};

int mono_valid(const struct mono_look *l)
{
    if (!l->name[0] || l->name[LOOK_NAME])
        return 0;
    for (int i = 0; i < LOOK_NAME && l->name[i]; i++)
        if (l->name[i] < 32 || l->name[i] > 126 || l->name[i] == '@')
            return 0;
    for (int i = 0; i < MC_COUNT; i++)
        if (l->v[i] < mono_lo[i] || l->v[i] > mono_hi[i])
            return 0;
    return 1;
}

void mono_cells(const struct mono_look *l, u32 p, u16 cells[MONO_CELLS], s16 values[MONO_CELLS])
{
    for (int i = 0; i < MC_COUNT; i++) {
        cells[i] = (u16)(mono_base[i] + (i >= MC_HIGH ? 3 * p : p));
        values[i] = l->v[i];
    }
}

const char *mono_label(int control)
{
    return control >= 0 && control < MC_COUNT ? mono_labels[control] : "";
}

const char *mono_text(int control, int value, char buf[8])
{
    if (control == MC_FILTER && value >= 0 && value <= 8)
        return mono_filters[value];
    if (control == MC_TONING && value >= 0 && value <= 4)
        return mono_tonings[value];
    if (control == MC_GRAIN && value >= 0 && value <= 3)
        return mono_grains[value];
    /* "+2", "-1"; 0 as "0" except the filter level, which the camera shows as "+n" */
    int a = value < 0 ? -value : value, n = 0;
    if (value < 0)
        buf[n++] = '-';
    else if (value > 0 || control == MC_LEVEL)
        buf[n++] = '+';
    buf[n++] = (char)('0' + a % 10);
    buf[n] = 0;
    return buf;
}

int mono_step(int control, int value, int delta)
{
    if (control == MC_FILTER) {
        int at = 0;
        while (at < 9 && mono_filter_order[at] != value)
            at++;
        at = ((at % 9) + delta % 9 + 9) % 9;
        return mono_filter_order[at];
    }
    if(delta>mono_hi[control]-value)return mono_hi[control];
    if(delta<mono_lo[control]-value)return mono_lo[control];
    return value + delta;
}

/* ---- The archive: two alternating generations, as studioarchive.c ---- */

static struct mono_archive mono_scratch;

static u32 mono_checksum(const struct mono_archive *a)
{
    return looks_crc32((const u8 *)a, sizeof(*a) - sizeof(a->crc));
}

static int mono_read_slot(const omk_api *api, omk_mod *m, int slot, struct mono_archive *a)
{
    omk_file *f = api->file_open(m, mono_paths[slot], "r");
    u8 extra;

    if (!f)
        return 0;
    u32 size = api->file_read(f, a, sizeof(*a)), tail = api->file_read(f, &extra, 1);
    api->file_close(f);
    if (size != sizeof(*a) || tail || a->version != 1 || !a->generation || (int)(a->generation & 1) != slot ||
        a->count > MONO_COPIES || a->crc != mono_checksum(a) || (a->stars >> (MONO_PRESETS + a->count)))
        return -1;
    for (u32 i = 0; i < a->count; i++)
        if (!mono_valid(&a->copies[i]))
            return -1;
    return 1;
}

int mono_read(const omk_api *api, omk_mod *m, struct mono_archive *out)
{
    int first = mono_read_slot(api, m, 0, out), second = mono_read_slot(api, m, 1, &mono_scratch);

    if (second == 1 && (first != 1 || mono_scratch.generation > out->generation))
        *out = mono_scratch;
    if (first == 1 || second == 1)
        return 1;
    for (u32 i = 0; i < sizeof(*out); i++)
        ((u8 *)out)[i] = 0;
    out->version = 1;
    return !first && !second;
}

int mono_write(const omk_api *api, omk_mod *m, struct mono_archive *next)
{
    static struct mono_archive disk;

    if (api->card_busy() != 0 || next->generation == 0xffffffffu)
        return 0;
    if (!mono_read(api, m, &disk) || disk.generation != next->generation || disk.crc != next->crc)
        return 0;                           /* the card is not the one this library was read from */
    next->generation++;
    next->crc = mono_checksum(next);
    int slot = (int)(next->generation & 1);
    omk_file *f = api->file_open(m, mono_paths[slot], "w");
    if (!f)
        return 0;
    u32 n = api->file_write(f, next, sizeof(*next));
    api->file_close(f);
    return n == sizeof(*next) && mono_read_slot(api, m, slot, &disk) == 1 && disk.generation == next->generation &&
           disk.crc == next->crc;
}

/* ---- The visit ---- */

const struct mono_look *mono_at(const struct mono_archive *a, int i)
{
    return i < MONO_PRESETS ? &mono_presets[i] : &a->copies[i - MONO_PRESETS];
}

static int mono_same(const char *a, const char *b)
{
    for (int i = 0; i < LOOK_NAME; i++)
        if (a[i] != b[i])
            return 0;
        else if (!a[i])
            return 1;
    return 1;
}

void mono_open(struct mono_ui *ui, const struct mono_archive *a, int slot, int applied)
{
    ui->page = MP_LIBRARY;
    ui->count = MONO_PRESETS + (int)a->count;
    ui->cursor = applied >= 0 && applied < ui->count ? applied : 0;
    ui->slot = slot;
    ui->choice = ui->letter = ui->renaming = 0;
    ui->message = 0;
}

const char *const mono_tools[MT_COUNT]={"Base","Filter","Toning","Tone curve","Detail"};
static const int controls[MT_COUNT][5]={
    {MC_BASE}, {MC_FILTER,MC_LEVEL}, {MC_TONING}, {MC_SHADOW,MC_MID,MC_HIGH,MC_CONTRAST},
    {MC_SHARP}
};
int mono_rows(int tool)
{
    static const int count[MT_COUNT]={1,2,1,4,5};
    return count[tool];
}
int mono_control_at(int tool,int row)
{
    if(tool==MT_DETAIL && row>0){
        static const int order[]={FX_GRAIN,FX_VIGNETTE,FX_HALATION,FX_GLOW};
        int effect=order[row-1], param=studio_effects[effect].mono_control;
        return param>=0?param:MC_EFFECT_OFF+effect;
    }
    return controls[tool][row];
}
int mono_enabled(const struct mono_look *look,int control)
{
    return control<MC_EFFECT_OFF && (control!=MC_LEVEL || look->v[MC_FILTER]);
}

void mono_edit_from(struct mono_ui *ui, const struct mono_archive *a, int i)
{
    if (i >= 0)
        ui->draft = *mono_at(a, i);
    else
        for (int c = 0; c < MC_COUNT; c++)
            ui->draft.v[c] = mono_neutral[c];
    ui->source=i;ui->dirty=i<0;
    ui->base=i<0?0:i;
    ui->editing=-1;
    ui->tool=MT_BASE;
    ui->focus=0;
    for(int t=0;t<MT_COUNT;t++)ui->row[t]=0;
    ui->page = MP_EDITOR;
    /* the first "Mono NN" no recipe uses */
    for (int n = 1; n <= MONO_MAX; n++) {
        char name[LOOK_NAME + 1] = "Mono 00     ";
        int used = 0;
        name[5] = (char)('0' + n / 10);
        name[6] = (char)('0' + n % 10);
        name[7] = 0;
        for (int j = 0; j < MONO_PRESETS + (int)a->count && !used; j++)
            used = mono_same(name, mono_at(a, j)->name);
        if (!used) {
            for (int j = 0; j < LOOK_NAME; j++)
                ui->name[j] = j < 7 ? name[j] : ' ';
            ui->name[LOOK_NAME] = 0;
            return;
        }
    }
}

int mono_edit(struct mono_ui *ui, const struct mono_archive *a, int writable, int i)
{
    ui->message = 0;
    if (!writable || a->count >= MONO_COPIES) {
        ui->message = writable ? "Copy library full" : "Library read only";
        return 0;
    }
    mono_edit_from(ui, a, i);
    return 1;
}

int mono_manage_rows(const struct mono_ui *ui, int rows[MM_COUNT])
{
    int n = 0;
    rows[n++] = MM_STAR;
    rows[n++] = MM_COPY;
    if (ui->cursor >= MONO_PRESETS) {
        rows[n++] = MM_RENAME;
        rows[n++] = MM_DELETE;
    }
    rows[n++] = MM_SLOTS;
    return n;
}

static int mono_dial(u32 key)
{
    return key == OMK_KEY_DIAL_FRONT || key == OMK_KEY_DIAL_REAR;
}

enum mono_action mono_key(struct mono_ui *ui, const struct mono_archive *a, int writable, u32 key, s32 steps)
{
    static const char letters[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-";
    int delta = key == OMK_KEY_LEFT ? -1 : key == OMK_KEY_RIGHT ? 1 : mono_dial(key) ? (int)steps : 0;

    if (key == OMK_KEY_OTHER)
        return MA_PASS;
    if (key == OMK_KEY_OK_UP || key == OMK_KEY_MENU_UP || key == OMK_KEY_OK_HOLD)
        return MA_DRAW;
    switch (ui->page) {
    case MP_LIBRARY:
        if (key == OMK_KEY_MENU)
            return MA_LEAVE;
        if (key == OMK_KEY_OK)
            return MA_APPLY;
        ui->message = 0;
        if (mono_dial(key)) {
            ui->cursor = ((ui->cursor + delta) % ui->count + ui->count) % ui->count;
        } else if (key == OMK_KEY_RIGHT) {
            if(writable && ui->cursor>=MONO_PRESETS){
                mono_edit_from(ui,a,ui->cursor);
                ui->editing=ui->cursor;
            }else mono_edit(ui, a, writable, ui->cursor);
        } else if (key == OMK_KEY_INFO) {
            ui->page = MP_MANAGE;
            ui->choice = 0;
        }
        return MA_DRAW;
    case MP_EDITOR: {
        int tool=ui->tool, *row=&ui->row[tool], count=mono_rows(tool);
        int control=mono_control_at(tool,*row);
        ui->message=0;
        if(key==OMK_KEY_MENU || key==OMK_KEY_LEFT){
            if(ui->focus)ui->focus=0;
            else if(ui->dirty)return MA_LEAVE_DRAFT;
            else ui->page=MP_LIBRARY;
        }else if(key==OMK_KEY_UP || key==OMK_KEY_DOWN){
            int step=key==OMK_KEY_UP?-1:1;
            if(ui->focus)*row=(*row+count+step)%count;
            else ui->tool=(tool+MT_COUNT+step)%MT_COUNT;
        }else if(key==OMK_KEY_RIGHT){
            ui->focus=1;
        }else if(key==OMK_KEY_OK){
            if(ui->focus)ui->focus=0;
            else return MA_COMMIT;
        }else if(key==OMK_KEY_INFO && !ui->focus){
            return MA_MORE;
        }else if(mono_dial(key) && steps){
            if(!ui->focus){ui->focus=1;*row=0;control=mono_control_at(tool,0);}
            if(control==MC_BASE){
                ui->base=(ui->base+ui->count+steps%ui->count)%ui->count;
                ui->draft=*mono_at(a,ui->base);ui->dirty=1;
            }else if(mono_enabled(&ui->draft,control)){
                int next=mono_step(control,ui->draft.v[control],steps);
                if(next!=ui->draft.v[control])ui->dirty=1;
                ui->draft.v[control]=(signed char)next;
            }
        }else if(key==OMK_KEY_INFO && ui->focus && control<MC_COUNT && mono_enabled(&ui->draft,control)){
            if(ui->draft.v[control]!=mono_neutral[control])ui->dirty=1;
            ui->draft.v[control]=mono_neutral[control];
        }
        return MA_DRAW;
    }
    case MP_NAME:
        if (key == OMK_KEY_MENU) {
            ui->page = ui->renaming ? MP_MANAGE : MP_EDITOR;
            ui->renaming = 0;
            ui->message = 0;
        } else if (key == OMK_KEY_OK) {
            ui->op = ui->renaming ? MO_RENAME : MO_COPY;
            ui->op_index = ui->cursor;
            return MA_SAVE;
        } else if (key == OMK_KEY_LEFT || key == OMK_KEY_RIGHT) {
            ui->letter = (ui->letter + LOOK_NAME + delta) % LOOK_NAME;
        } else if (mono_dial(key) || key == OMK_KEY_UP || key == OMK_KEY_DOWN) {
            int n = sizeof(letters) - 1, j = 0;
            while (j < n && letters[j] != ui->name[ui->letter])
                j++;
            int d = key == OMK_KEY_UP ? 1 : key == OMK_KEY_DOWN ? -1 : (int)(steps % n);
            ui->name[ui->letter] = letters[((j + d) % n + n) % n];
        }
        return MA_DRAW;
    case MP_MANAGE:
        if (key == OMK_KEY_MENU || key == OMK_KEY_LEFT) {
            ui->page = MP_LIBRARY;
            ui->message = 0;
        } else if (key == OMK_KEY_OK) {
            int rows[MM_COUNT], n = mono_manage_rows(ui, rows), c = rows[ui->choice >= 0 && ui->choice < n ? ui->choice : 0];
            ui->message = 0;
            if (c == MM_SLOTS) {
                ui->page = MP_LIBRARY;
                return MA_SLOTS;
            }
            if (c == MM_STAR) {
                ui->page = MP_LIBRARY;
                ui->op = MO_STAR;
                ui->op_index = ui->cursor;
                return MA_SAVE;
            } else if (c == MM_COPY) {
                if(mono_edit(ui,a,writable,ui->cursor)){
                    ui->op=MO_COPY;ui->op_index=ui->cursor;ui->page=MP_MANAGE;
                    return MA_SAVE;
                }
            } else if (c == MM_DELETE) {
                ui->choice = 0;
                ui->page = MP_CONFIRM;
            } else {
                const char *name = mono_at(a, ui->cursor)->name;
                int end = 0;
                for (int j = 0; j < LOOK_NAME; j++) {
                    if (!name[j])
                        end = 1;
                    ui->name[j] = end ? ' ' : name[j];
                }
                ui->name[LOOK_NAME] = 0;
                ui->renaming = 1;
                ui->letter = 0;
                ui->page = MP_NAME;
            }
        } else if (key == OMK_KEY_UP || key == OMK_KEY_DOWN || mono_dial(key)) {
            int rows[MM_COUNT], n = mono_manage_rows(ui, rows);
            int d = key == OMK_KEY_UP ? -1 : key == OMK_KEY_DOWN ? 1 : (int)(steps % n);
            ui->choice = ((ui->choice + d) % n + n) % n;
            ui->message = 0;
        }
        return MA_DRAW;
    default:                                /* MP_CONFIRM */
        if (key == OMK_KEY_MENU || key == OMK_KEY_LEFT || (key == OMK_KEY_OK && !ui->choice)) {
            ui->page = MP_LIBRARY;
            ui->message = 0;
        } else if (key == OMK_KEY_OK) {
            ui->op = MO_DELETE;
            ui->op_index = ui->cursor;
            return MA_SAVE;
        } else if (key == OMK_KEY_UP || key == OMK_KEY_DOWN || (mono_dial(key) && steps % 2)) {
            ui->choice = !ui->choice;
        }
        return MA_DRAW;
    }
}

static int mono_take_name(struct mono_ui *ui, const struct mono_archive *a, char out[LOOK_NAME + 1], int self)
{
    int length = LOOK_NAME;

    while (length && ui->name[length - 1] == ' ')
        length--;
    if (!length) {
        ui->message = "Choose a name";
        return 0;
    }
    for (int j = 0; j <= LOOK_NAME; j++)
        out[j] = j < length ? ui->name[j] : 0;
    for (int j = 0; j < MONO_PRESETS + (int)a->count; j++)
        if (j != self && mono_same(out, mono_at(a, j)->name)) {
            ui->message = "Name already in use";
            return 0;
        }
    return 1;
}

int mono_prepare(struct mono_ui *ui, const struct mono_archive *a, struct mono_archive *next)
{
    int at = ui->op_index, c = at - MONO_PRESETS;

    *next = *a;
    if (ui->op == MO_STAR) {
        next->stars ^= 1u << at;
    } else if (ui->op == MO_COPY) {
        if (a->count >= MONO_COPIES) {
            ui->message = "Copy library full";
            return 0;
        }
        struct mono_look *l = &next->copies[next->count];
        *l = ui->draft;
        if (!mono_take_name(ui, a, l->name, -1) || !mono_valid(l))
            return 0;
        next->count++;
    } else {
        if (c < 0 || c >= (int)a->count) {
            ui->message = "Not a saved copy";
            return 0;
        }
        if (ui->op == MO_REPLACE) {
            for(int i=0;i<MC_COUNT;i++)next->copies[c].v[i]=ui->draft.v[i];
            if(!mono_valid(&next->copies[c])){
                ui->message="Settings out of range";
                return 0;
            }
        } else if (ui->op == MO_RENAME) {
            if (!mono_take_name(ui, a, next->copies[c].name, at))
                return 0;
            if (mono_same(next->copies[c].name, a->copies[c].name)) {
                ui->page = MP_LIBRARY;
                ui->renaming = 0;
                ui->message = "Name unchanged";
                return 0;
            }
        } else {
            for (u32 j = (u32)c; j + 1 < a->count; j++)
                next->copies[j] = a->copies[j + 1];
            next->count--;
            for (u32 j = 0; j < sizeof(next->copies[0]); j++)
                ((u8 *)&next->copies[next->count])[j] = 0;
            next->stars = (a->stars & ((1u << at) - 1u)) | ((a->stars >> (at + 1)) << at);
        }
    }
    ui->message = "Saving to card";
    return 1;
}

void mono_commit(struct mono_ui *ui, const struct mono_archive *old, const struct mono_archive *next, u8 applied[3],
                 char gone[3][LOOK_NAME + 1])
{
    static const char *const done[] = {"Favourite updated", "Copy saved", "Copy renamed", "Copy deleted", "Changes saved"};
    int at = ui->op_index;

    if (ui->op == MO_DELETE)
        for (int k = 0; k < 3; k++) {
            int i = (int)applied[k] - 1;
            if (i == at) {                  /* its settings stay in the profile: say so by name */
                for (int j = 0; j <= LOOK_NAME; j++)
                    gone[k][j] = mono_at(old, at)->name[j];
                applied[k] = 0;
            } else if (i > at)
                applied[k]--;
        }
    ui->count = MONO_PRESETS + (int)next->count;
    if (ui->op == MO_COPY)
        ui->cursor = ui->count - 1;
    if (ui->cursor >= ui->count)
        ui->cursor = ui->count - 1;
    if (ui->op != MO_STAR) {
        ui->page = MP_LIBRARY;
        ui->renaming = 0;
    }
    ui->message = done[ui->op];
}
