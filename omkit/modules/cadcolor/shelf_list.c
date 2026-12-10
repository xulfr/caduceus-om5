/* Display list records (CANI, core API 28 ui_draw) and the roll font's text, Codex's portable builder */
#include "../../../firmware/om5ii/cardblock/c/shelf/display.c"

/* The width in pixels of s at cap height cap, before any squeeze: display_type's run scale (Studio's right-aligned
 * values) */
int display_advance(int cap, const char *s)
{
    int a = 0;
    for (; *s; s++)
        a += rf_adv[glyph(*s)];
    return a * (4 * cap * 256 / RF_CAP) / 1024;
}
