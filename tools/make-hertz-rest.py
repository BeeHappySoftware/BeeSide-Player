#!/usr/bin/env python3
# Optional developer tool: convert supplied rest art/GIF to embedded BGRA frames.
# Frames share a common crop to preserve motion.
from PIL import Image, ImageSequence
from pathlib import Path
import sys
import numpy as np
from scipy.ndimage import binary_propagation, binary_fill_holes, label
root=Path(__file__).resolve().parents[1]
source=Image.open(sys.argv[1] if len(sys.argv)>1 else root/'artwork/hertz-rest-original.gif')
frames=[]
for im in ImageSequence.Iterator(source):
    a=np.array(im.convert('RGBA'))
    if a[:,:,3].min()==255:
        r,g,b=[a[:,:,i].astype(int) for i in range(3)]
        bg=(r>190)&(g>165)&(b>130)&(r-g<35)&(g-b<42)
        seed=np.zeros(bg.shape,bool);seed[0,:]=bg[0,:];seed[-1,:]=bg[-1,:];seed[:,0]=bg[:,0];seed[:,-1]=bg[:,-1]
        outside=binary_propagation(seed,mask=bg)
        mask=binary_fill_holes(~outside)
        groups,n=label(mask)
        counts=np.bincount(groups.ravel());counts[0]=0
        if n: mask=groups==counts.argmax()
        a[:,:,3]=mask.astype('uint8')*255
    frames.append(Image.fromarray(a))
boxes=[f.getbbox() for f in frames if f.getbbox()]
box=(min(b[0] for b in boxes),min(b[1] for b in boxes),max(b[2] for b in boxes),max(b[3] for b in boxes))
out=['#pragma once','#include "HertzSprites.h"','namespace Hertz {']
for i,im in enumerate(frames):
    im=im.crop(box);im.thumbnail((160,120),Image.Resampling.LANCZOS)
    if i==0: im.save(root/'artwork/hertz-rest-preview.png')
    a=np.array(im)[:,:,[2,1,0,3]].flatten();out.append(f'inline constexpr uint8_t rest{i}[] = {{')
    out.extend(','.join(map(str,a[j:j+64]))+',' for j in range(0,len(a),64));out.append('};')
out.append('inline constexpr Sprite restFrames[] = {');out.extend(f'{{{im.width},{im.height},rest{i}}},' for i in range(len(frames)));out.extend(['};',f'inline constexpr int restCount={len(frames)};','}'])
(root/'src/HertzRest.h').write_text('\n'.join(out)+'\n')
