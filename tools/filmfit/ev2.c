#define main fit_main
#include "fit.c"
#undef main
static int vp[P_N],v0[P_N];static double *ta,*tb,*tt;
static void lab_all(const U8*b,double*o){struct pc_look L;pc_load(&L,b);for(int i=0;i<ns;i++){s32 y[3];pc_forward(&L,sc[i],y);lab(y,o+3*i);}}
static double d(const double*a,const double*b){double s=0;for(int i=0;i<ns;i++)s+=de2000(a+3*i,b+3*i);return s/ns;}
static int g16(const U8*p){return (s16)(p[0]|p[1]<<8);}
static void lerp(const U8*a,const U8*b,double w,U8*o,int off,int n){for(int i=off;i<off+n;i+=2)p16(o+i,(int)lround(g16(a+i)*(1-w)+g16(b+i)*w));}
/* film tables with Studio at v: remainder scheme */
static void rem(const int*v,U8*o){U8 x[OMK_ISPB_SIZE],y[OMK_ISPB_SIZE];build(v,x);build(vp,y);memcpy(o,film,OMK_ISPB_SIZE);
  for(int i=8;i<OMK_ISPB_SECTOR_MASK;i+=2){if(i==26)continue;int q=g16(film+i)+g16(x+i)-g16(y+i);if(i>=OMK_ISPB_TONE)q=q<0?0:q>1023?1023:q;else if(i>=OMK_ISPB_GAMMA)q=q<0?0:q>4095?4095:q;else if(i>=28)q=q<0?0:q;p16(o+i,q);}
  signed char h[12],l[12],s[12];for(int i=0;i<12;i++){h[i]=v[i]-vp[i];l[i]=v[12+i]-vp[12+i];s[i]=v[24+i]-vp[24+i];h[i]=h[i]<-7?-7:h[i]>7?7:h[i];l[i]=l[i]<-7?-7:l[i]>7?7:l[i];}film_sectors(o,h,l,s);}
static void greys(const U8*b,const U8*ref,double*dL,double*tint){struct pc_look A,B;pc_load(&A,b);pc_load(&B,ref);*dL=*tint=0;for(int x=300;x<50000;x=x*1.3){u16 s[3]={x,x,x};s32 y[3];double p[3],q[3];pc_forward(&A,s,y);lab(y,p);pc_forward(&B,s,y);lab(y,q);if(fabs(p[0]-q[0])>fabs(*dL))*dL=p[0]-q[0];double c=hypot(p[1],p[2]);if(c>*tint)*tint=c;}}
int main(int c,char**a){char n[300];rd(a[1],film);sprintf(n,"%s/cp.ispb",a[3]);rd(n,cp);for(int i=-5;i<=5;i++){sprintf(n,"%s/cp_sat%d.ispb",a[3],i);rd(n,satb[i+5]);}
 for(int i=0;i<4081;i++){double x=i/4080.;dec[i]=x<=.04045?x/12.92:pow((x+.055)/1.055,2.4);}
 FILE*f=fopen(a[2],"rb");fseek(f,0,2);ns=ftell(f)/6;rewind(f);sc=malloc(ns*6);if(fread(sc,6,ns,f)!=(size_t)ns)return 1;fclose(f);ta=malloc(ns*24);tb=malloc(ns*24);tt=malloc(ns*24);double*tg=malloc(ns*24);
 int v[3][P_N];char line[2000];f=fopen(a[4],"r");int k=0;while(fgets(line,2000,f)){char*p=line;if(line[0]!=' ')continue;p+=4;for(int i=0;i<P_N;i++)v[k][i]=strtol(p,&p,10);k++;}fclose(f);
 for(int i=0;i<P_N;i++){vp[i]=i<P_MIX?v[1][i]:i<P_TINT?v[0][i]:i<P_KB?v[2][i]:i<P_AB?g16(film+28+2*(i-P_KB)):0;v0[i]=neutral_of(i);}
 U8 b[OMK_ISPB_SIZE];lab_all(film,ta);lab_all(cp,tb);build(vp,b);lab_all(b,tt);printf("P %.2f |",d(ta,tt));
 static const struct{const char*n;int at,len;}pt[]={{"mat",8,18},{"gain",28,4},{"gam",32,1536},{"tone",1568,512},{"g+t",32,2048},{"sec",2080,2984}};
 for(int i=0;i<6;i++){double L,T;memcpy(b,film,sizeof b);memcpy(b+pt[i].at,cp+pt[i].at,pt[i].len);lab_all(b,tt);greys(b,film,&L,&T);printf(" %s %.1f/%.1f L%+.0f t%.0f |",pt[i].n,d(ta,tt),d(tb,tt),L,T);}
 for(double w=.25;w<.9;w+=.25){memcpy(b,film,sizeof b);lerp(cp,film,w,b,8,OMK_ISPB_SECTOR_MASK-8);for(int r=0;r<12;r++)for(int q=18;q<24;q+=2)p16(b+2088+24*r+q,(int)lround(w*g16(film+2088+24*r+q)));lab_all(b,tt);for(int i=0;i<3*ns;i++)tg[i]=(1-w)*tb[i]+w*ta[i];printf(" %.2f",d(tg,tt));}
 rem(v0,b);lab_all(b,tt);printf(" | Z %.2f",d(tb,tt));
 srand(3);double e=0,ref=0;for(int r=0;r<12;r++){int q[P_N];memcpy(q,vp,sizeof q);for(int j=0;j<4;j++){int p=rand()%(P_RGB+15);if(p>=P_TINT&&p<P_BAL&&!((p-P_TINT)&1))p++;q[p]+=rand()&1?3:-3;int lim=p<24?7:p<36?5:p<P_TINT?7:p<P_BAL?10:p==P_BAL?5:p<P_RGB?7:10,low=p>=P_TINT&&p<P_BAL?0:-lim;q[p]=q[p]>lim?lim:q[p]<low?low:q[p];}
   U8 x[OMK_ISPB_SIZE];double*la=malloc(ns*24),*lb=malloc(ns*24);build(q,x);lab_all(x,la);build(vp,x);lab_all(x,lb);for(int i=0;i<3*ns;i++)tg[i]=ta[i]+la[i]-lb[i];rem(q,x);lab_all(x,tt);e+=d(tg,tt);ref+=d(la,lb);free(la);free(lb);}
 printf(" | edit %.2f of %.2f\n",e/12,ref/12);return 0;}
