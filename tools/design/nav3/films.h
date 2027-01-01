/* Mock-up only (docs/STUDIO-NAVIGATION-2.md): OM Kit's 32 films as settings of Studio's own. The values: filmfit_data.h, made
 * by tools/filmfit (D341); only Solarised's are made up, which no slider reaches */
#ifndef NAV_FILMS_H
#define NAV_FILMS_H
#define NAV_FILMS 32
struct nav_film { const char *name; unsigned rgb; int mono; const char *stem; };
static const struct nav_film nav_films[NAV_FILMS]={
 {"Aerocolor",0xd9a03c,0,"AEROCLR"},
 {"ColorPlus",0xe8b12e,0,"CPLUS2SC"},
 {"E100 Day",0x3d7fd0,0,"E100DAY"},
 {"E100 Night",0x2b4a94,0,"E100NIGHT"},
 {"Ektar 100",0xd8432f,0,"EKTAR"},
 {"Eterna 500",0x4f8f8a,0,"ETERNA"},
 {"Fuji C200",0x3f9a58,0,"C200"},
 {"Gold 200",0xe9b820,0,"GOLD"},
 {"K64 Expired",0xb8643c,0,"KCHR50S"},
 {"K64 Warm",0xd2572e,0,"KCHRW"},
 {"Natura 1600",0x6fae4a,0,"NATURA"},
 {"Portra 160",0xc78fb0,0,"PORTRA160"},
 {"Portra 400",0xa874b4,0,"PORTRA400"},
 {"Portra 800",0x7f5aa8,0,"PORTRA800"},
 {"Pro 400H",0x58a878,0,"PRO400H"},
 {"Solarised",0xe04fc0,0,"PSYSOLAR"},
 {"Superia 200",0x3fa84a,0,"SUPERIA"},
 {"UltraMax 400",0xf0a020,0,"ULTRAMAX"},
 {"Vision3 200T",0x3f78c8,0,"VIS3200T"},
 {"Vision3 250D",0xe08838,0,"VIS3250D"},
 {"X-Tra 400",0x2f9a48,0,"XTRA400"},
 {"X-Tra Exp",0x7a8a40,0,"XTRA400EXP"},
 {"X-Tra Scan",0x56b068,0,"XTRA400SCAN"},
 {"Double-X",0xa8a294,1,"KDK5222HC"},
 {"HP5 Plus",0xc9ccd0,1,"HP5SC"},
 {"Old Ortho",0xb6b0a2,1,"OLDORTHO"},
 {"Ortho Toned",0xb09468,1,"OLDORTHOT"},
 {"Ortho Under",0x8c887e,1,"OLDORTHOUXP"},
 {"SFX 200",0xb0b4bc,1,"SFX200"},
 {"Tri-X 400",0xd8c070,1,"TRIX"},
 {"Tri-X HC",0xc8a850,1,"TRIXHC"},
 {"Tri-X SHC",0xb89030,1,"TRIXSHC"},
};
static const struct nav_fit { const char *stem; unsigned char parts; signed char sat,mix[6],hue[12],light[12],cell[12],bw[2],rgb[15]; unsigned char curve[8]; } nav_fit[]={
#include "filmfit_data.h"
 {"PSYSOLAR",0,8,{4,-3,0,0,0,4},{2,0,0,0,0,0,2,2,0,0,3,3},{0,0,0,0,0,0,-1,-1,0,1,0,0},{3,-2,4,5,5,4,3,3,2,-3,-4,2},{3,-1},{0,4,0,-2,0, 0,-3,0,1,0, 0,4,0,-2,0},{60,70,110,170,190,150,120,100}},
};
#define NAV_ORIGS (NAV_FILMS+2)             /* ... a LUT and a LookLab recipe */
/* A recipe's RX_FILM: what it starts from (its place in nav_orig + 1); RX_FILM + 2: Saturation, -20 (none) .. 10, 5 % a step */
enum { NP_ALL, NP_WB, NP_TONE, NP_COLOUR, NP_GRADE, NP_FINISH, NP_COUNT };      /* a recipe's parts, as the tools' row has them */
enum { NM_NONE, NM_FILM, NM_LUT };          /* what a recipe's mark says it starts from */
/* By colour item: 0 a recipe of its own, 1 as it came, 2 edited; + 4 not a film (a LUT, a LookLab recipe) */
static int (*nav_of)(int item);
/* The sources a part can be taken from: 0 none, the films and imports as they came, then your recipes */
static int (*nav_sources)(void), (*nav_from)(int part);         /* nav_from: the one a part of the recipe in the tools is from, -1 none of them */
static const char *(*nav_source)(int i);
static const unsigned char *lib_film_row;    /* by colour item: 1 a film or an import, listed after yours from A to Z; 2 one taken off the lists (Add recipes has it); 0 yours */
/* Favourites and the groups the photographer makes: names of recipes, films and the camera's modes alike, in the order they were put in */
#define NAV_SETS 7
#define NAV_HOLD 24
struct nav_set { char name[16]; int n; char who[NAV_HOLD][24]; };
static struct nav_set nav_sets[NAV_SETS]={{"Favourites",0,{{0}}}};
static int nav_nsets=1,nav_open;             /* nav_open: 1 + the one the dial is on, 0 one of the camera's four lists */
static int nav_naming;                      /* a group's name is being written: 1 + the group; nav_nsets + 1 a new one */
/* The dial's stops: the groups, then these */
enum { NK_COLOUR, NK_MONO, NK_ART, NK_STOCK, NK_COUNT };
static const char *const nav_kinds[NK_COUNT]={"Colour","Mono","Art","Stock"};
static int nav_last[NAV_SETS+NK_COUNT];     /* by group, then by list: 1 + the item it was left on (items below 0: as they are); 0 none */
static int (*nav_items)(int set,short *out), (*nav_stop)(void), (*nav_stop_any)(int stop), (*nav_in)(int item,int set);   /* nav_in: set -1 any */
static const char *(*nav_name)(int item);
#endif
