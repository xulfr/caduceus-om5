/* iso.c: which values are the camera's, and when the one asked for is written */
#include <stdio.h>
#include "../iso.c"

static u32 iso = 0, custom, mode_ok = 1, writes, cpu;
static int refuse, bad, line;
const omk_api *api;
omk_mod *self;
#define CHECK(c) do { if (!(c) && !bad) { bad = 1; line = __LINE__; } } while (0)

static u32 cpu_now(void) { return cpu; }
static void log_line(omk_mod *m, int level, const char *fmt, ...) { (void)m; (void)level; (void)fmt; }
u32 cad_setting_read(u32 id) { return id == ID_ISO ? iso : 0; }
int cad_still_iso_now(void) { return (int)mode_ok; }
u32 cad_pm_custom(void) { return custom; }
int cad_ui_write_value(u32 id, u32 v)
{
    if (refuse || id != ID_ISO)
        return -3;
    writes++;
    iso = v;
    cad_iso_gui();                          /* the write's own reads of the picture mode */
    return 0;
}
static omk_ext_api ext;
const omk_ext_api *x = &ext;

int main(void)
{
    static omk_api a;
    static const int list[] = {0, 1109, 1280, 1536, 1621, 1706, 1792, 1877, 1962, 2048, 2133, 2218, 2304, 2389, 2474, 2560,
                               2645, 2730, 2816, 2901, 2986, 3072, 3157, 3242, 3328};
    omk_mod *m = (omk_mod *)&a;
    u32 n = 0;

    a.log = log_line;
    api = &a;
    ext.cpu = cpu_now;
    for (int v = -5; v < 5000; v++)
        if (cad_iso_listed(v)) {
            CHECK(n < sizeof(list) / sizeof(list[0]) && list[n] == v);
            n++;
        }
    CHECK(n == sizeof(list) / sizeof(list[0]));
    CHECK(cad_iso_set(m, 0, 1300) == -1 && cad_iso_set(0, 0, 1280) == -1);
    cad_iso_gui();
    CHECK(!writes && cad_iso_get() == 0);
    CHECK(!cad_iso_set(m, 0, 1792) && !writes && cad_iso_get() == 1792);      /* on its way counts */
    cad_iso_gui();
    cad_iso_gui();
    CHECK(writes == 1 && iso == 1792 && cad_iso_get() == 1792);
    CHECK(!cad_iso_set(m, 0, 1792));                                          /* there already */
    cad_iso_gui();
    CHECK(writes == 1);
    CHECK(!cad_iso_set(m, 0, 0));                                             /* the dial goes to C1 before it is written */
    custom = 1;
    CHECK(cad_iso_get() == 1792);
    cad_iso_gui();
    custom = 0;
    cad_iso_gui();
    CHECK(writes == 1);
    mode_ok = 0;                                                              /* a movie mode: later */
    CHECK(!cad_iso_set(m, 0, 2048) && cad_iso_get() == -1);
    cad_iso_gui();
    CHECK(writes == 1);
    mode_ok = 1;
    cad_iso_gui();
    CHECK(writes == 2 && iso == 2048);
    CHECK(!cad_iso_set(m, 0, 0) && !cad_iso_set(m, 0, -1));                   /* called off */
    cad_iso_gui();
    CHECK(writes == 2);
    refuse = 1;
    CHECK(!cad_iso_set(m, 0, 0));
    cad_iso_gui();
    refuse = 0;
    cad_iso_gui();
    CHECK(writes == 2);
    cpu = 1;
    CHECK(cad_iso_set(m, 0, 0) == -2);
    if (bad)
        printf("line %d\n", line);
    else
        puts("ok");
    return bad;
}
