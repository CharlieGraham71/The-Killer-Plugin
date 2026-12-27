"""Adds the glow, contrast and dark corners to a render: glow.py <in> <out> <size>"""
import sys,numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter as G
i,o,s=sys.argv[1:4]; im=Image.open(i).convert('RGB'); s=int(s); im=im.resize((s,round(s*im.height/im.width)),Image.LANCZOS); a=(np.asarray(im)/255.)**2.2; h,w=a.shape[:2]
mx=a.max(2,keepdims=True); mn=a.min(2,keepdims=True); hot=a*np.clip((mx-.35)/.5,0,1)*(.35+.65*(mx-mn)/(mx+1e-6)); g=sum(k*np.stack([G(hot[...,c],w*f) for c in range(3)],2) for f,k in ((.0035,.55),(.012,.55),(.04,.6)))
a=1-(1-np.clip(a,0,1))*np.exp(-g*.6); yy,xx=np.mgrid[0:h,0:w]; v=1-.55*np.clip(np.hypot((xx/w-.5),(yy/h-.46))/.72,0,1)**2.6; a=(a*v[...,None])**(1/2.2); a=np.clip(a+.05*np.sin((a-.5)*2*np.pi)*-1*-1,0,1)
Image.fromarray((a*255).round().astype('uint8')).save(o)
