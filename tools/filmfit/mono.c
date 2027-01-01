/* mono FILM scene.bin STOCK: the camera's own Monochrome Profile settings (filter, its level, Contrast, Highlights, Midtones, Shadows) nearest to
 * a black and white film. The filters are colmap.c's estimate of the camera's, the three tone points film.c's */
#define main fit_main
#include "fit.c"
#undef main
static U8 con[5][OMK_ISPB_SIZE];
static void mk(const int*q,U8*b){signed char c[FILM_CELLS]={0};memcpy(b,cp,OMK_ISPB_SIZE);memcpy(b+OMK_ISPB_TONE,con[q[2]+2]+OMK_ISPB_TONE,512);col_put_mono(b,q[0],q[1]);p16(b+28,0);p16(b+30,0);
 c[FILM_HIGHLIGHTS]=q[3];c[FILM_MIDTONES]=q[4];c[FILM_SHADOWS]=q[5];film_tone(b,c);}
int main(int c,char**a){char n[300];(void)c;rd(a[1],film);p16(film+28,0);p16(film+30,0);sprintf(n,"%s/cp.ispb",a[3]);rd(n,cp);for(int i=-2;i<=2;i++){if(i)sprintf(n,"%s/cp_con%d.ispb",a[3],i);else sprintf(n,"%s/cp.ispb",a[3]);rd(n,con[i+2]);}
 for(int i=0;i<4081;i++){double x=i/4080.;dec[i]=x<=.04045?x/12.92:pow((x+.055)/1.055,2.4);}
 FILE*f=fopen(a[2],"rb");fseek(f,0,2);ns=ftell(f)/6;rewind(f);sc=malloc(ns*6);if(fread(sc,6,ns,f)!=(size_t)ns)return 1;fclose(f);tl=malloc(ns*24);dl=malloc(ns*8);
 struct pc_look L;pc_load(&L,film);for(int i=0;i<ns;i++){s32 y[3];pc_forward(&L,sc[i],y);lab(y,tl+3*i);}
 U8 b[OMK_ISPB_SIZE];double best=1e9;int bq[6]={0};for(int fl=0;fl<9;fl++)for(int lv=1;lv<4;lv++)for(int k=-2;k<=2;k++){int q[6]={fl,lv,k,0,0,0};mk(q,b);double e=score(b,0);
  for(int ch=1;ch;){ch=0;for(int p=3;p<6;p++)for(int s=-1;s<2;s+=2){q[p]+=s;if(abs(q[p])<=7){mk(q,b);double x=score(b,0);if(x<e-1e-6){e=x;ch=1;continue;}}q[p]-=s;}}
  if(e<best){best=e;memcpy(bq,q,sizeof q);}}
 mk(bq,b);printf("filter %d level %d contrast %d H %d M %d S %d ",bq[0],bq[1],bq[2],bq[3],bq[4],bq[5]);rep("mono",b);return 0;}
