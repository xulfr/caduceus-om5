/* fit Studio's sliders to film blocks. fit FILM scene.bin mode out */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "photocol.h"
#include "colmap.h"
#include "recipemix.h"
#include "film.h"
typedef unsigned char U8;
static U8 cp[OMK_ISPB_SIZE], satb[11][OMK_ISPB_SIZE], film[OMK_ISPB_SIZE];
static u16 (*sc)[3]; static int ns; static double *tl,*w8; /* target lab */
/* parameters */
enum{P_HUE=0,P_LIGHT=12,P_SAT=24,P_MIX=36,P_TINT=42,P_BAL=48,P_BLK,P_WHT,P_RGB=51,P_CUR=66,P_KB=74,P_KR,P_AB,P_GM,P_N};
static const int cin[8]={0,16,40,72,112,160,208,255};
static int lo[P_N],hi[P_N],on[P_N];
static int usefilmtone, usefilmsec, usefilmmat;
static void rd(const char*n,U8*b){FILE*f=fopen(n,"rb");if(!f||fread(b,1,OMK_ISPB_SIZE,f)!=OMK_ISPB_SIZE){fprintf(stderr,"%s\n",n);exit(1);}fclose(f);}
static void p16(U8*p,int v){p[0]=v;p[1]=v>>8;}
static void build(const int*v,U8*b){
  signed char h[12],l[12],s[12],m[6],t[6],rgb[15];static s16 d[3][256];u16 cam[768],tone[256],nodes[256];
  memcpy(b,cp,OMK_ISPB_SIZE);
  for(int i=0;i<12;i++){h[i]=v[P_HUE+i];l[i]=v[P_LIGHT+i];s[i]=v[P_SAT+i];}
  for(int i=0;i<6;i++){m[i]=v[P_MIX+i];t[i]=v[P_TINT+i];}
  for(int i=0;i<15;i++)rgb[i]=v[P_RGB+i];
  for(u32 r=0;r<12;r++){u32 c=col_record_colour(r);U8*rec=b+OMK_ISPB_SECTORS+24*r;
    memcpy(rec+OMK_ISPB_REC_CHROMA,satb[s[c]+5]+OMK_ISPB_SECTORS+24*r+OMK_ISPB_REC_CHROMA,2);
    p16(rec+OMK_ISPB_REC_HUE,col_hue_field(h[c]));p16(rec+OMK_ISPB_REC_LUMA,col_light_field(l[c]));}
  if(usefilmsec)memcpy(b+OMK_ISPB_SECTOR_MASK,film+OMK_ISPB_SECTOR_MASK,OMK_ISPB_SIZE-OMK_ISPB_SECTOR_MASK);
  col_put_mix_wb_k(b,m,v[P_AB],v[P_GM],128,128);
  if(usefilmmat)memcpy(b+8,film+8,18);
  if(usefilmtone)memcpy(b+OMK_ISPB_GAMMA,film+OMK_ISPB_GAMMA,2048);
  else{
    memcpy(cam,cp+OMK_ISPB_GAMMA,1536);memcpy(tone,cp+OMK_ISPB_TONE,512);
    memset(d,0,sizeof d);col_tone_deltas(t,0,v[P_BLK],v[P_WHT],v[P_BAL],d);col_rgb_deltas(rgb,d);col_put_gamma(b,cam,(const s16(*)[256])d);
    struct rx_curve c={8,{0}};for(int i=0;i<8;i++){c.pt[2*i]=cin[i];c.pt[2*i+1]=v[P_CUR+i];}
    rc_nodes(&c,tone,nodes);col_put_tone(b,nodes);}
  p16(b+OMK_ISPB_CB,v[P_KB]);p16(b+OMK_ISPB_CR,v[P_KR]);
}
static double dec[4081*1+1];
static double fl(double t){return t>0.008856?cbrt(t):7.787*t+16./116;}
static void lab(const s32 ycc[3],double*o){s32 q[3];pc_to_rgb(ycc,q);double c[3];for(int i=0;i<3;i++){int k=q[i]<0?0:q[i]>4080?4080:q[i];c[i]=dec[k];}
  double X=(.4124*c[0]+.3576*c[1]+.1805*c[2])/.95047,Y=.2126*c[0]+.7152*c[1]+.0722*c[2],Z=(.0193*c[0]+.1192*c[1]+.9505*c[2])/1.08883;
  X=fl(X);Y=fl(Y);Z=fl(Z);o[0]=116*Y-16;o[1]=500*(X-Y);o[2]=200*(Y-Z);}
static double de2000(const double*a,const double*b){
  double C1=hypot(a[1],a[2]),C2=hypot(b[1],b[2]),Cm=(C1+C2)/2,c7=pow(Cm,7),G=.5*(1-sqrt(c7/(c7+6103515625.)));
  double a1=a[1]*(1+G),a2=b[1]*(1+G);C1=hypot(a1,a[2]);C2=hypot(a2,b[2]);double h1=atan2(a[2],a1),h2=atan2(b[2],a2),dh=h2-h1;
  if(C1*C2==0)dh=0;else if(dh>M_PI)dh-=2*M_PI;else if(dh<-M_PI)dh+=2*M_PI;
  double dL=b[0]-a[0],dC=C2-C1,dH=2*sqrt(C1*C2)*sin(dh/2),Lm=(a[0]+b[0])/2,Cp=(C1+C2)/2,hm;
  if(C1*C2==0)hm=h1+h2;else{hm=(h1+h2)/2;if(fabs(h1-h2)>M_PI)hm+=hm<M_PI?M_PI:-M_PI;}
  double T=1-.17*cos(hm-M_PI/6)+.24*cos(2*hm)+.32*cos(3*hm+M_PI/30)-.2*cos(4*hm-63*M_PI/180),hd=hm*180/M_PI;if(hd<0)hd+=360;
  double x=(hd-275)/25,dt=30*exp(-x*x),c77=pow(Cp,7),RC=2*sqrt(c77/(c77+6103515625.)),L5=(Lm-50)*(Lm-50);
  double SL=1+.015*L5/sqrt(20+L5),SC=1+.045*Cp,SH=1+.015*Cp*T,RT=-sin(2*dt*M_PI/180)*RC;
  dL/=SL;dC/=SC;dH/=SH;return sqrt(fmax(0,dL*dL+dC*dC+dH*dH+RT*dC*dH));}
static double *dl;
static double score(const U8*b,int stats){struct pc_look L;pc_load(&L,b);double s=0,o[3];s32 y[3];
  for(int i=0;i<ns;i++){pc_forward(&L,sc[i],y);lab(y,o);double e;
    if(stats){e=de2000(tl+3*i,o);dl[i]=e;s+=e;}
    else{const double*t=tl+3*i;double C=hypot(t[1],t[2]),dL=o[0]-t[0],C2=hypot(o[1],o[2]),dC=C2-C,da=o[1]-t[1],db=o[2]-t[2],dH2=da*da+db*db-dC*dC;if(dH2<0)dH2=0;
      dC/=1+.045*C;dH2/=(1+.015*C)*(1+.015*C);e=sqrt(dL*dL+dC*dC+dH2);s+=e+.06*e*e;}}
  return s/ns;}
/* what a step off 0 costs: among sliders that do as well, the plainer ones */
#ifndef PEN
#define PEN .006
#endif
#ifndef TPEN
#define TPEN PEN
#endif
static int neutral_of(int p){if(p>=P_CUR&&p<P_CUR+8)return cin[p-P_CUR];return p==P_KB?158:p==P_KR?200:0;}
static double obj(const int*v){U8 b[OMK_ISPB_SIZE];for(int i=1;i<8;i++)if(v[P_CUR+i]<v[P_CUR+i-1])return 1e9;build(v,b);double s=score(b,0);
  for(int i=0;i<P_CUR;i++)if(!(i>=P_TINT&&i<P_BAL&&!((i-P_TINT)&1)))s+=(i>=P_TINT&&i<P_BAL?TPEN:PEN)*abs(v[i]);return s;}
static void rep(const char*n,const U8*b){double s=score(b,1);int c3=0;
  double*q=malloc(ns*8);memcpy(q,dl,ns*8);int cmp(const void*,const void*);qsort(q,ns,8,cmp);for(int i=0;i<ns;i++)c3+=q[i]>3;
  printf("%s %.2f %.2f %.0f\n",n,s,q[ns*95/100],100.*c3/ns);free(q);}
int cmp(const void*a,const void*b){double d=*(double*)a-*(double*)b;return d<0?-1:d>0;}
static int groups[40][15],gs[40][15],gn[40],ng;
static void grp(int n,const int*p,const int*s){for(int i=0;i<n;i++){groups[ng][i]=p[i];gs[ng][i]=s?s[i]:1;}gn[ng++]=n;}
static double fit(int*v,int maxsw){double best=obj(v);
  for(int sw=0;sw<maxsw;sw++){double was=best;
    for(int p=0;p<P_N;p++){if(!on[p])continue;static const int st[]={1,-1,3,-3,8,-8,20,-20};int big=p>=P_CUR&&p<=P_KR;
      int nt=p>=P_TINT&&p<P_BAL&&!((p-P_TINT)&1)?0:(big?8:4);
      if(!nt){ /* tint colour: all with strengths */ int c0=v[p],s0=v[p+1],bc=c0,bs=s0;
        for(int c=0;c<12;c++)for(int s=s0>1?s0-1:1;s<=(s0<9?s0+2:10);s++){if(sw>1&&c!=c0&&c!=(c0+1)%12&&c!=(c0+11)%12)continue;v[p]=c;v[p+1]=s;double e=obj(v);if(e<best-1e-6){best=e;bc=c;bs=s;}}
        v[p]=bc;v[p+1]=bs;continue;}
      for(int k=0;k<nt;k++)for(;;){int o=v[p];v[p]=o+st[k];if(v[p]<lo[p]||v[p]>hi[p]){v[p]=o;break;}double e=obj(v);if(e<best-1e-6)best=e;else{v[p]=o;break;}}}
    for(int g=0;g<ng;g++)for(int sg=-1;sg<=1;sg+=2)for(;;){int o[P_N],ok=1;memcpy(o,v,sizeof o);
      for(int i=0;i<gn[g];i++){int p=groups[g][i];if(!on[p])ok=0;v[p]+=sg*gs[g][i];if(v[p]<lo[p]||v[p]>hi[p])ok=0;}
      double e=ok?obj(v):1e9;if(e<best-1e-6)best=e;else{memcpy(v,o,sizeof o);break;}}
    if(was-best<.002)break;}
  return best;}
static void rng(int a,int n,int l,int h){for(int i=a;i<a+n;i++){lo[i]=l;hi[i]=h;on[i]=1;}}
static void start(int*v){for(int i=0;i<P_N;i++)v[i]=neutral_of(i);
  /* curve from the neutrals */ struct pc_look A,F;U8 b[OMK_ISPB_SIZE];build(v,b);pc_load(&A,b);pc_load(&F,film);int prev=0;
  if(usefilmtone)return;
  for(int i=0;i<8;i++){double want=cin[i]*16368./255;int bx=0;double bd=1e9;for(int x=0;x<65536;x+=(x<4000?16:128)){u16 s[3]={x,x,x};s32 y[3];pc_forward(&A,s,y);if(fabs(y[0]-want)<bd){bd=fabs(y[0]-want);bx=x;}}
    u16 s[3]={bx,bx,bx};s32 y[3];pc_forward(&F,s,y);int q=(int)(y[0]*255./16368+.5);q=q<prev?prev:q>255?255:q;v[P_CUR+i]=q;prev=q;}}
int lastA[P_N],haveA;
#ifndef RST
#define RST 12
#endif
int main(int c,char**a){ /* fit film.ispb scene.bin stockdir what */
  char n[300];rd(a[1],film);sprintf(n,"%s/cp.ispb",a[3]);rd(n,cp);for(int i=-5;i<=5;i++){sprintf(n,"%s/cp_sat%d.ispb",a[3],i);rd(n,satb[i+5]);}
  for(int i=0;i<4081;i++){double x=i/4080.;dec[i]=x<=.04045?x/12.92:pow((x+.055)/1.055,2.4);}
  FILE*f=fopen(a[2],"rb");fseek(f,0,2);ns=ftell(f)/6;rewind(f);sc=malloc(ns*6);if(fread(sc,6,ns,f)!=(size_t)ns)return 1;fclose(f);
  tl=malloc(ns*24);dl=malloc(ns*8);struct pc_look L;pc_load(&L,film);for(int i=0;i<ns;i++){s32 y[3];pc_forward(&L,sc[i],y);lab(y,tl+3*i);}
  rng(P_HUE,24,-7,7);rng(P_SAT,12,-5,5);rng(P_MIX,6,-7,7);rng(P_TINT,6,0,10);lo[P_TINT]=lo[P_TINT+2]=lo[P_TINT+4]=0;hi[P_TINT]=hi[P_TINT+2]=hi[P_TINT+4]=11;
  rng(P_BAL,1,-5,5);rng(P_BLK,2,-7,7);rng(P_RGB,15,-10,10);rng(P_CUR,8,0,255);rng(P_KB,2,0,512);on[P_KB]=on[P_KR]=0;lo[P_AB]=lo[P_GM]=hi[P_AB]=hi[P_GM]=on[P_AB]=on[P_GM]=0;
  {int p[15];for(int k=0;k<12;k++)p[k]=P_SAT+k;grp(12,p,0);for(int k=0;k<12;k++)p[k]=P_HUE+k;grp(12,p,0);for(int k=0;k<12;k++)p[k]=P_LIGHT+k;grp(12,p,0);
   for(int i=0;i<5;i++){int q[3]={P_RGB+i,P_RGB+5+i,P_RGB+10+i};grp(3,q,0);}
   for(int i=0;i<3;i++){int q[2]={P_MIX+2*i,P_MIX+2*i+1};grp(2,q,0);int s[2]={1,-1};grp(2,q,s);}
   for(int i=0;i<3;i++){int q[2]={P_MIX+2*i+1,P_MIX+2*((i+1)%3)+1};grp(2,q,0);}
   {int q[3]={P_MIX+1,P_MIX+3,P_MIX+5};grp(3,q,0);}{int q[2]={P_KB,P_KR};grp(2,q,0);int s[2]={4,5};grp(2,q,s);}
   for(int i=0;i<12;i++){int q[2]={P_HUE+i,P_HUE+(i+1)%12};grp(2,q,0);}}
  int v[P_N];U8 b[OMK_ISPB_SIZE];
  for(char*w=a[4];*w;w++){usefilmtone=usefilmsec=usefilmmat=0;on[P_KB]=on[P_KR]=0;for(int i=0;i<P_KB;i++)on[i]=1;
    char lbl[3]={*w,0};
    if(*w=='0'){rep("stock",cp);rep("self",film);continue;}
    if(*w=='A'){}                                   /* today's sliders */
    if(*w=='B')on[P_KB]=on[P_KR]=1;                 /* and a saturation tool */
    if(*w=='C'){usefilmtone=1;on[P_KB]=on[P_KR]=1;} /* film's tone kept, the rest sliders */
    if(*w=='M'){memcpy(b,film,sizeof b);start(v);for(int i=0;i<P_N;i++)on[i]=i>=P_MIX&&i<P_MIX+6;usefilmtone=usefilmsec=1;on[P_KB]=on[P_KR]=0;int kb=film[28]|film[29]<<8,kr=film[30]|film[31]<<8;start(v);v[P_KB]=kb;v[P_KR]=kr;
      s16 m[9];for(int i=0;i<9;i++)m[i]=(s16)(film[8+2*i]|film[9+2*i]<<8);for(int j=0;j<3;j++){double x=m[3*((j+1)%3)+j],y=m[3*((j+2)%3)+j];int h=lround((x-y)/8),s=lround(-(x+y)/8);v[P_MIX+2*j]=h<-7?-7:h>7?7:h;v[P_MIX+2*j+1]=s<-7?-7:s>7?7:s;}}
    if(*w=='N'){start(v);for(int i=0;i<P_N;i++)on[i]=i>=P_MIX&&i<P_MIX+6;usefilmtone=usefilmsec=1;start(v);v[P_KB]=v[P_KR]=0;} /* no colour: the matrix of a black and white film */
    if(*w=='S'){usefilmtone=usefilmmat=1;for(int i=0;i<P_N;i++)on[i]=i<P_MIX;start(v);v[P_KB]=film[28]|film[29]<<8;v[P_KR]=film[30]|film[31]<<8;}
    if(*w=='T'||*w=='U'){usefilmsec=usefilmmat=1;for(int i=0;i<P_N;i++)on[i]=i>=P_TINT&&i<P_KB;start(v);v[P_KB]=film[28]|film[29]<<8;v[P_KR]=film[30]|film[31]<<8;if(*w=='U')for(int i=P_TINT;i<P_BAL;i++)on[i]=0;} /* U: no tints */
    if(*w=='A'||*w=='B'||*w=='C')start(v);
    if(on[P_KB]){v[P_KB]=film[28]|film[29]<<8;v[P_KR]=film[30]|film[31]<<8;}
    if(*w=='B'){static int keep[P_N];extern int lastA[P_N],haveA;if(haveA){memcpy(keep,lastA,sizeof keep);memcpy(v,keep,sizeof keep);}}
    {double bb=fit(v,40);if(*w!='M'){int bv[P_N];memcpy(bv,v,sizeof bv);srand(7);for(int r=0;r<(*w=='A'||*w=='B'?RST:3);r++){memcpy(v,bv,sizeof bv);
      for(int k=0;k<14;k++){int p=rand()%P_N;if(!on[p])continue;v[p]+=rand()%7-3;if(p>=P_CUR)v[p]+=rand()%13-6;if(v[p]<lo[p])v[p]=lo[p];if(v[p]>hi[p])v[p]=hi[p];}
      for(int i=1;i<8;i++)if(v[P_CUR+i]<v[P_CUR+i-1])v[P_CUR+i]=v[P_CUR+i-1];
      double e=fit(v,25);if(e<bb-1e-6){bb=e;memcpy(bv,v,sizeof bv);}}memcpy(v,bv,sizeof bv);}}
    if(*w=='A'){extern int lastA[P_N],haveA;memcpy(lastA,v,sizeof v);haveA=1;}
    build(v,b);rep(lbl,b);printf("  v%c",*w);for(int i=0;i<P_N;i++)printf(" %d",v[i]);puts("");
    if(c>5){sprintf(n,"%s.%c.ispb",a[5],*w);f=fopen(n,"wb");fwrite(b,1,sizeof b,f);fclose(f);}}
  return 0;}
