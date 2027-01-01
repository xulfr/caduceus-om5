#define main fit_main
#include "fit.c"
#undef main
/* ev stockdir scene A B : dE between two blocks, and percentiles */
int main(int c,char**a){char n[300];rd(a[3],film);for(int i=0;i<4081;i++){double x=i/4080.;dec[i]=x<=.04045?x/12.92:pow((x+.055)/1.055,2.4);}
 FILE*f=fopen(a[2],"rb");fseek(f,0,2);ns=ftell(f)/6;rewind(f);sc=malloc(ns*6);fread(sc,6,ns,f);fclose(f);tl=malloc(ns*24);dl=malloc(ns*8);struct pc_look L;pc_load(&L,film);for(int i=0;i<ns;i++){s32 y[3];pc_forward(&L,sc[i],y);lab(y,tl+3*i);}
 U8 b[OMK_ISPB_SIZE];for(int k=4;k<c;k++){rd(a[k],b);rep(a[k],b);}(void)n;return 0;}
