/* Mock-up only (docs/STUDIO-NAVIGATION-2.md): OM Kit's 32 films as settings of Studio's own. Every number here is made up */
#ifndef NAV_FILMS_H
#define NAV_FILMS_H
#define NAV_FILMS 32
struct nav_film { const char *name; unsigned rgb; int mono; signed char con,hi,mid,lo,warm; short gain; signed char r,g,b,sat[12]; };
/* sat: Yellow, through orange, red, magenta, blue, cyan, to green. gain: the whole picture's saturation, in % */
static const struct nav_film nav_films[NAV_FILMS]={
 {"Aerocolor",0xd9a03c,0, 2,1,0,-2, 3,105, 2,0,-2,{2,2,2,1,0,-1,-2,-1,0,0,-1,0}},
 {"ColorPlus",0xe8b12e,0, 1,0,1,0, 4,100, 2,1,-2,{2,2,1,0,-1,-1,-1,-1,-1,-1,0,1}},
 {"E100 Day",0x3d7fd0,0, 2,2,0,-2, -2,118, -1,0,2,{1,1,2,1,1,2,3,3,2,1,1,1}},
 {"E100 Night",0x2b4a94,0, 2,1,-1,-3, -4,108, -2,0,3,{0,0,1,1,2,3,3,2,1,0,0,0}},
 {"Ektar 100",0xd8432f,0, 2,1,0,-2, 1,126, 1,0,0,{2,3,4,3,1,2,3,3,2,1,1,1}},
 {"Eterna 500",0x4f8f8a,0, -2,-2,1,3, -2,76, -1,1,1,{-1,-1,-1,-2,-2,-1,0,1,1,0,-1,-1}},
 {"Fuji C200",0x3f9a58,0, 1,0,0,0, 0,104, -1,2,0,{0,0,0,1,0,0,1,1,2,2,2,1}},
 {"Gold 200",0xe9b820,0, 1,1,1,0, 5,110, 3,1,-3,{3,3,2,1,0,-1,-1,-1,-1,0,1,2}},
 {"K64 Expired",0xb8643c,0, 1,-2,1,2, 4,72, 3,-1,1,{0,1,2,2,1,-1,-2,-2,-2,-2,-2,-1}},
 {"K64 Warm",0xd2572e,0, 2,1,0,-3, 4,112, 2,0,-1,{1,2,4,3,1,0,1,1,0,-1,-1,0}},
 {"Natura 1600",0x6fae4a,0, 0,-1,2,1, 0,94, 0,1,1,{0,0,0,0,0,0,0,1,1,1,1,0}},
 {"Portra 160",0xc78fb0,0, -1,-1,1,1, 2,88, 1,0,0,{-1,0,0,0,0,-1,-1,-1,-1,-2,-2,-1}},
 {"Portra 400",0xa874b4,0, 0,-1,2,1, 3,94, 2,1,-1,{-1,1,0,0,0,-1,-1,-1,0,-2,-2,-1}},
 {"Portra 800",0x7f5aa8,0, 1,-1,1,2, 3,102, 2,0,0,{0,2,1,1,0,0,0,-1,-1,-2,-1,0}},
 {"Pro 400H",0x58a878,0, -1,-1,2,2, -1,84, -1,2,1,{-1,-1,-1,-1,0,0,1,1,2,1,0,-1}},
 {"Solarised",0xe04fc0,0, 2,-7,0,5, 0,140, 4,-3,4,{3,-2,4,5,5,4,3,3,2,-3,-4,2}},
 {"Superia 200",0x3fa84a,0, 1,0,0,0, 0,108, 0,2,-1,{1,0,1,1,0,0,1,1,1,2,3,2}},
 {"UltraMax 400",0xf0a020,0, 1,1,1,-1, 3,114, 2,0,-1,{2,2,2,1,0,1,2,1,0,0,1,1}},
 {"Vision3 200T",0x3f78c8,0, -1,-2,1,2, -5,90, -2,0,3,{0,1,0,0,0,1,2,2,2,0,-1,-1}},
 {"Vision3 250D",0xe08838,0, -1,-2,1,2, 1,92, 1,0,0,{0,1,1,0,-1,0,0,1,1,0,-1,0}},
 {"X-Tra 400",0x2f9a48,0, 1,0,0,0, -1,110, 0,2,0,{0,0,1,2,1,0,1,1,2,2,2,1}},
 {"X-Tra Exp",0x7a8a40,0, 0,-3,2,3, 1,70, 1,3,1,{0,-1,-1,0,1,0,-2,-2,-1,0,1,1}},
 {"X-Tra Scan",0x56b068,0, 2,1,0,-1, -2,112, -1,2,1,{1,0,1,1,1,1,2,2,2,2,2,1}},
 {"Double-X",0xa8a294,1, 1,0,0,-1, 0,0, 0,0,0,{0,0,0,0,0,0,0,0,0,0,0,0}},
 {"HP5 Plus",0xc9ccd0,1, 0,-1,1,1, 0,0, 0,0,0,{0,0,0,0,0,0,0,0,0,0,0,0}},
 {"Old Ortho",0xb6b0a2,1, 2,2,0,-3, 0,0, 0,0,0,{0,0,0,0,0,0,0,0,0,0,0,0}},
 {"Ortho Toned",0xb09468,1, 1,1,0,-1, 0,0, 3,1,-2,{0,0,0,0,0,0,0,0,0,0,0,0}},
 {"Ortho Under",0x8c887e,1, 2,-2,-4,-4, 0,0, 0,0,0,{0,0,0,0,0,0,0,0,0,0,0,0}},
 {"SFX 200",0xb0b4bc,1, 2,4,0,-4, 0,0, 0,0,0,{0,0,0,0,0,0,0,0,0,0,0,0}},
 {"Tri-X 400",0xd8c070,1, 1,1,0,-2, 0,0, 0,0,0,{0,0,0,0,0,0,0,0,0,0,0,0}},
 {"Tri-X HC",0xc8a850,1, 2,2,0,-4, 0,0, 0,0,0,{0,0,0,0,0,0,0,0,0,0,0,0}},
 {"Tri-X SHC",0xb89030,1, 2,5,0,-7, 0,0, 0,0,0,{0,0,0,0,0,0,0,0,0,0,0,0}},
};
#define NAV_ORIGS (NAV_FILMS+2)             /* ... a LUT and a LookLab recipe */
/* A recipe's RX_FILM: what it starts from (its place in nav_orig + 1); RX_FILM + 2: Saturation, -10 (none) .. 10 */
enum { NP_ALL, NP_WB, NP_TONE, NP_COLOUR, NP_GRADE, NP_FINISH, NP_COUNT };      /* a recipe's parts, as the tools' row has them */
enum { NM_NONE, NM_FILM, NM_LUT };          /* what a recipe's mark says it starts from */
/* By colour item: 0 a recipe of its own, 1 as it came, 2 edited; + 4 not a film (a LUT, a LookLab recipe) */
static int (*nav_of)(int item);
/* The sources a part can be taken from: 0 none, the films and imports as they came, then your recipes */
static int (*nav_sources)(void), (*nav_from)(int part);         /* nav_from: the one a part of the recipe in the tools is from, -1 none of them */
static const char *(*nav_source)(int i);
static const unsigned char *lib_film_row;    /* by colour item, 1: among the films, after yours */
#endif
