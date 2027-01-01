import numpy as np,glob,os,colorsys,sys
from PIL import Image
rng=np.random.default_rng(1);out=[]
n=int(sys.argv[1])
for f in sorted(glob.glob(os.path.join(os.path.dirname(__file__),'../../looklab/samples/*.jpg'))):
    im=np.asarray(Image.open(f).convert('RGB').resize((160,120))).reshape(-1,3);c=im.max(1).astype(int)-im.min(1)
    w=np.ones(len(im))+c/40;out.append(im[rng.choice(len(im),n,False,w/w.sum())])
out.append(np.repeat(np.arange(0,256,15)[:,None],3,1))
pat=[[int(255*x) for x in colorsys.hls_to_rgb(h/12,l,s)] for h in range(12) for l in(.3,.55,.75) for s in(.35,.7)]
out.append(np.array(pat))
sys.stdout.buffer.write(np.concatenate(out).astype('u1').tobytes())
