import numpy as np,glob,os,struct
def block(path):
    b=open(path,'rb').read()
    if path.endswith('.ispb'): return b
    n,=struct.unpack_from('<H',b,16);d,=struct.unpack_from('<I',b,24)
    for i in range(n):
        e=b[d+16*i:d+16*i+16]
        if e[:4]==b'ISPB':
            o,s=struct.unpack_from('<II',e,4);return b[o:o+s]
def parts(b):
    a=lambda o,n,t='<i2':np.frombuffer(b,t,n,o).astype(int)
    return dict(m=a(8,9).reshape(3,3),k=a(28,2),g=a(32,768).reshape(3,256),t=a(1568,256),mask=a(2080,1)[0],
      rec=np.stack([np.r_[a(2088+24*i,6,'<u2'),a(2088+24*i+18,3)] for i in range(12)]),prof=a(2376,12*7*16).reshape(12,7,16))
