#pragma once
#include "studioui.h"
/* ---- the tools, a place on the row for each kind (D434); INFO goes through a place's pages ---- */
static const signed char sg_of_place[2][6][3]={{{WT_PARTS,WT_BASE,-1},{WT_WB,-1,-1},{WT_TONE,-1,-1},{WT_COLOUR,WT_MIX,-1},{WT_SPLIT,-1,-1},{WT_DETAIL,WT_FX,-1}},
    {{MT_BASE,-1,-1},{MT_TONE,-1,-1},{MT_FILTER,MT_TONING,-1},{MT_DETAIL,MT_FX,-1},{-1,-1,-1},{-1,-1,-1}}};
#define SG_N(m) ((m)?4:6)
/* Base's tiles by place: the parts a recipe of that kind has (D462). In a mono one Colour is the filter and the toning */
static const u8 np_row[2][NP_COUNT]={{NP_ALL,NP_WB,NP_TONE,NP_COLOUR,NP_GRADE,NP_FINISH,NP_ISO},{NP_ALL,NP_TONE,NP_COLOUR,NP_FINISH,NP_ISO}};
#define NP_TILES(m) ((m)?5:NP_COUNT)
/* A tool's pages in its place: the camera base is none unless [CADCOLOR] camera_base turns it on */
static inline int sg_views(int m,int t){return !m&&t==WT_BASE&&!ws_base_on?0:strip_views(m,t);}
static inline int sg_of(int m,int t){for(int g=0;g<SG_N(m);g++)for(int i=0;i<3;i++)if(sg_of_place[m][g][i]==t)return g;return 0;}
static inline int sg_pages(int m,int g){int n=0;for(int i=0;i<3;i++)if(sg_of_place[m][g][i]>=0)n+=sg_views(m,sg_of_place[m][g][i]);return n;}
static inline int sg_page(int m,int t,int view){int g=sg_of(m,t),n=0;for(int i=0;sg_of_place[m][g][i]!=t;i++)n+=sg_views(m,sg_of_place[m][g][i]);return n+view;}
static inline int sg_page_tool(int m,int g,int page,int *view)        /* the tool page `page` of a place is, and its view */
{
    for(int i=0;i<3&&sg_of_place[m][g][i]>=0;i++){int t=sg_of_place[m][g][i],n=sg_views(m,t);if(page<n){*view=page;return t;}page-=n;}
    *view=0;return sg_of_place[m][g][0];
}
static inline unsigned sg_bits(int m,unsigned used){unsigned o=0;for(int t=0;t<12;t++)if(used>>t&1)o|=1u<<sg_of(m,t);return o;}
