#include <stdio.h>
#include <stdlib.h>
#include "photocol.h"
int main(int c,char**a){static unsigned char b[OMK_ISPB_SIZE],p[3];FILE*f=fopen(a[1],"rb");fread(b,1,sizeof b,f);fclose(f);struct pc_look l;pc_load(&l,b);
 while(fread(p,1,3,stdin)==3){u32 q[3]={p[0]*16,p[1]*16,p[2]*16};s32 y[3];u16 s[3];pc_to_ycc(q,y);pc_back(&l,y,s);fwrite(s,2,3,stdout);}return 0;}
