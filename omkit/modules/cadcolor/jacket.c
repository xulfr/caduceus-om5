/* A recipe's jacket colour from its name (Studio's library rows), as Codex's shelf drew it
 * (firmware/om5ii/cardblock/c/shelf/draw.c). The rest of that compact panel left with the shelf on 2026-12-10 */
#include "../../../firmware/om5ii/cardblock/c/shelf/draw.h"

/* Called on the GUI task. Bank order never changes the jacket. */
unsigned int shelf_jacket(const char *name)
{
    static const struct shelf_look house[] = {
        {"Portra 400",0xa66e38}, {"Portra 160",0x937847}, {"Gold 200",0xcc8e2a},
        {"Ektar 100",0xa43526}, {"Kodachrome64",0x96512d}, {"CineStill800",0x476a75},
        {"Velvia 50",0x62694b}, {"Provia 100F",0x477765}, {"Pro 400H",0x607b69},
        {"Superia 400",0x506944}
    };
    static const unsigned int inks[] = {0xa04b34,0xae7734,0x536f62,0x8d544c,0x536882,0x6c617d,0x92763c};
    unsigned int hash = 0;
    for (int i=0; i<12 && name[i]; i++)
        hash = hash*31 + (unsigned char)name[i];
    for (unsigned int i=0;i<sizeof(house)/sizeof(house[0]);i++) {
        int k=0;
        while (k<12 && name[k] && name[k]==house[i].name[k]) k++;
        if (k==12 || name[k]==house[i].name[k]) return house[i].colour;
    }
    return inks[hash % (sizeof(inks)/sizeof(inks[0]))];
}
