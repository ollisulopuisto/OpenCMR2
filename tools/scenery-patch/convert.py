# SPDX-License-Identifier: GPL-3.0-or-later
from pathlib import Path
from PIL import Image,ImageDraw
import numpy as np,math,json


# Full-canvas source-fit contract. No restored artwork is bundled or fetched.
TREE_CANDIDATES={('frahit.bfl','tre_md1'),('frahit.bfl','tre_md4'),('finhit.bfl','tre_fir1')}
# Additional fixed-cutout mappings reviewed at four angles and against actual
# Finland1/France1 full-canvas cards. Shell defaults stay unchanged.
CROSSED_CANDIDATES={(archive,name) for archive,names in (
 ('finhit.bfl',('tre_fir2','tre_fr3')),('finlot.bfl',('tre_fir2','tre_fr3')),
 ('frahit.bfl',('tre_md2',)),('fralot.bfl',('tre_md2',))) for name in names}
# Asset paths in the manifest use forward slashes on every platform: the game rejects a backslash as unsafe (SafePath in
# game/SceneryPackFormat.h), so on Windows every prepared tree and spectator used to be thrown away.
root=None
def crown_profile(alpha):
 # Species-independent crown/stem split from the alpha mask alone. A row is crown while it is at least 22% as wide as the widest row;
 # everything below the last such row is stem. Returns (crown_bottom fraction, last opaque row).
 h=alpha.shape[0];widths=(alpha>=128).sum(axis=1);opaque=np.where(widths>0)[0]
 if len(opaque)<4:raise ValueError('Empty source alpha')
 wide=np.where(widths>=max(2,0.22*widths.max()))[0]
 return float(min(.95,max(.45,(wide.max()+1)/h))),int(opaque.max())

def is_sparse(alpha):
 # Sparse crowns (conifers, thin birches): less than half of the crown's bounding box is opaque. A smooth shell would be mostly holes,
 # so these use the crossed-plane form, which keeps the source branches intact.
 cb,_=crown_profile(alpha);crown=alpha[:round(alpha.shape[0]*cb)]>=128
 cols=np.where(crown.any(0))[0];ys=np.where(crown.any(1))[0]
 if len(cols)<2 or len(ys)<2:return True
 return crown.sum()/((cols.max()-cols.min()+1)*(ys.max()-ys.min()+1))<.50

def atlas_silhouette_indices(rows, height):
 # In quarter-pixel units, only advance after the midpoint: ties keep the earlier row.
 silhouette_y=[row[0]*4 for row in rows]
 ri=0
 for iy in range(height):
  while ri+1<len(rows) and 2*iy>silhouette_y[ri]+silhouette_y[ri+1]:ri+=1
  yield ri

class NoStemData(ValueError):
 pass

def write_shell_textures(src,a,p,rows,cut,aw,ah):
 h,w=a.shape[:2]
 # Original canopy detail only, no generated foliage. The planar cap spans the central
 # half of the source crown, avoiding the transparent silhouette border and bare stem.
 Image.fromarray(a[:cut]).crop((w//4,cut//4,3*w//4,3*cut//4)).resize((256,256),Image.Resampling.LANCZOS).save(p/'cap.tga')
 # Bake a continuous cross-projection atlas, not repeated image stripes.
 # Adjacent shell faces share exactly the same texture coordinates at seams.
 color=np.array(src.convert('RGBa').resize((w*4,h*4),Image.Resampling.LANCZOS).convert('RGBA')).astype(float)/255
 hh,ww=color.shape[:2];atlas=np.zeros((ah,aw,4),np.uint8)
 ts=np.arange(aw)/aw*math.tau;co=np.cos(ts);si=np.sin(ts)
 # Smooth, symmetric source image projection for front/back and side.
 wx=np.abs(si)**4;wz=np.abs(co)**4;den=np.maximum(wx+wz,1e-8)
 # Consecutive atlas rows often share the same horizontal projection.
 projected=-1
 for iy,ri in enumerate(atlas_silhouette_indices(rows,ah)):
  if ri!=projected:
   projected=ri
   _,lo,hi=rows[ri];cx=((lo+hi)/2-w/2)/h;r=(hi-lo)/h/2
   xx=cx+r*co;zz=r*si
   u0=np.clip((.5+xx*h/w)*ww,0,ww-1).astype(int);u1=np.clip((.5+zz*h/w)*ww,0,ww-1).astype(int)
  yy=min(hh-1,round(iy/4*hh/h));ca=color[yy,u0];cb=color[yy,u1]
  alpha=(ca[:,3]*wx+cb[:,3]*wz)/den;prem=(ca[:,:3]*ca[:,3,None]*wx[:,None]+cb[:,:3]*cb[:,3,None]*wz[:,None])/den[:,None];rgb=prem/np.maximum(alpha[:,None],1e-6)
  atlas[iy,:,:3]=np.clip(rgb*255,0,255).astype('uint8');atlas[iy,:,3]=np.clip(alpha*255,0,255).astype('uint8')
 Image.fromarray(atlas).save(p/'crown.tga')
 # Lighting is off for these meshes, so the inner core's depth cue is baked: same atlas, darker rgb.
 core=atlas.copy();core[:,:,:3]=np.clip(atlas[:,:,:3].astype(float)*.55,0,255).astype('uint8')
 Image.fromarray(core).save(p/'core.tga')

def build_shell_geometry(rows,w,h,cut):
 extent=w
 RING=17 # vertices per row: 16 segments + 1 seam duplicate; the theta lookup below divides by this
 verts=[]
 for y,lo,hi in rows:
  cx=((lo+hi)/2-w/2)/h;r=(hi-lo)/extent*(w/h)/2
  for k in range(RING):
   t=k*math.tau/(RING-1);verts.append((cx+r*math.cos(t),1-y/h,r*.8*math.sin(t),y,lo,hi))
 triangles=[]
 for j in range(len(rows)-1):
  for k in range(RING-1):
   aa=j*RING+k;bb=aa+RING;triangles.extend([(aa,aa+1,bb),(aa+1,bb+1,bb)])
 # Inner core: a 0.55-scale copy of the tube with reversed winding. The bare tube is one open wall -
 # through an alpha hole you saw sky out the far side, so the crown read hollow. The core puts foliage
 # behind every hole; its open rings stay hidden inside the capped outer shell. The renderer disables
 # lighting for these meshes (SceneryPack.cpp State: SetLighting FALSE), so normals cannot darken it:
 # the depth cue is the darkened core.tga the core faces use.
 # inner0 sits on a row boundary (outer block = len(rows)*RING), so the theta lookup idx%RING stays
 # correct for inner vertices too.
 outer_tris=len(triangles)
 inner0=len(verts)
 for y,lo,hi in rows:
  cx=((lo+hi)/2-w/2)/h;r=(hi-lo)/extent*(w/h)/2*.55
  for k in range(RING):
   t=k*math.tau/(RING-1);verts.append((cx+r*math.cos(t),1-y/h,r*.8*math.sin(t),y,lo,hi))
 for j in range(len(rows)-1):
  for k in range(RING-1):
   aa=inner0+j*RING+k;bb=aa+RING;triangles.extend([(aa,bb,aa+1),(aa+1,bb,bb+1)])
 # Compute face normals in one NumPy batch rather than dispatching once per face.
 points=np.array(verts)[:,:3][triangles]
 normals=np.cross(points[:,1]-points[:,0],points[:,2]-points[:,0])
 normals/=np.maximum(np.linalg.norm(normals,axis=1),1e-12)[:,None]
 out=[];faces=[]
 for fi,(f,nm) in enumerate(zip(triangles,normals)):
  faces.append(('crown' if fi<outer_tris else 'core',len(out)+1))
  for idx in f:
   x,y,z,sy,lo,hi=verts[idx];theta=(idx%RING)/(RING-1)
   out.append(((x,y,z),(theta,min(.999,max(.001,1-sy/cut))),nm))
 # Close the tube with planar caps. Sampling one cylindrical atlas row on a radial fan
 # collapses UV area to zero and stretches it into spokes from below. A separate source
 # canopy crop maps x/z linearly: every shared point has one UV, with no polar seam.
 for ring,up in ((0,1),(len(rows)-1,-1)):
  sy,lo,hi=rows[ring];cx=((lo+hi)/2-w/2)/h;r=(hi-lo)/extent*(w/h)/2
  for k in range(RING-1):
   order=(ring*RING+k+1,ring*RING+k) if up>0 else (ring*RING+k,ring*RING+k+1)
   corners=[(cx,1-sy/h,0)]+[verts[idx][:3] for idx in order]
   q=np.array(corners);nm=np.cross(q[1]-q[0],q[2]-q[0]);nm/=max(np.linalg.norm(nm),1e-12)
   faces.append(('cap',len(out)+1))
   for x,y,z in corners:
    out.append(((x,y,z),(.5+(x-cx)/(2*r),.5+z/(2*r*.8)),nm))
 return out,faces

def tree(a,rel,adaptive=False,stem=True,*,include_shell=True,source=None):
 name=Path(a['texture']).stem
 if source is None:
  with Image.open(a['path']) as image:source=image.convert('RGBA')
 src=source;a=np.array(src);h,w=a.shape[:2];p=root/rel;p.mkdir(parents=True,exist_ok=True)
 # Source projection, not circumference repetition. Source alpha is retained.
 crown_bottom=.74 if name.startswith('tre_md') else .88
 last_row=round(h*.94)
 if adaptive:crown_bottom,last_row=crown_profile(a[:,:,3])
 cut=round(h*crown_bottom)
 # Opaque stem-only texels; no nearest-fill transparency or ground colors.
 bark=[]
 bark_rows=range(min(cut+2,last_row-2),max(cut+3,last_row-1)) if adaptive else range(round(h*.78),round(h*.94))
 for y in bark_rows:
  if y>=h:break # canopy to the last row: no stem rows exist below it
  ix=np.where(a[y,:,3]>=220)[0];ix=ix[(ix>w*.3)&(ix<w*.7)]
  if len(ix)<2:continue
  center=int(np.median(ix));half=max(1,min(3,len(ix)//4));row=a[y,max(0,center-half):center+half+1];row=row[row[:,3]>=220]
  if len(row):bark.append(row[np.linspace(0,len(row)-1,16).astype(int)])
 if not bark and stem:raise NoStemData('No opaque stem data '+name)
 # A source with no opaque stem texels and stem=False builds no stem faces; tree.mtl still names trunk.tga, so write a 1x1 fully transparent placeholder (no colour is invented, no face uses it).
 if bark:ba=np.array(bark);ba[:,:,3]=255;Image.fromarray(ba).resize((64,len(ba)*4),Image.Resampling.LANCZOS).save(p/'trunk.tga')
 else:Image.new('RGBA',(1,1),(0,0,0,0)).save(p/'trunk.tga')
 # Alpha outline shapes the shell. Model horizontal extent exactly supplied source W/H.
 rows=[]
 for y in range(0,cut,max(2,h//64)):
  ix=np.where(a[y,:,3]>=128)[0]
  if len(ix):rows.append((y,ix.min(),ix.max()+1))
 if len(rows)<2:raise ValueError("Insufficient crown silhouette "+name)
 if adaptive and len(rows)>=5:
  # Smooth the silhouette so tiered branches become one shell, not a stack of discs; the source alpha still cuts the holes.
  lo_s=np.convolve(np.pad([r[1] for r in rows],2,mode='edge'),np.ones(5)/5,mode='valid');hi_s=np.convolve(np.pad([r[2] for r in rows],2,mode='edge'),np.ones(5)/5,mode='valid')
  rows=[(r[0],int(round(l)),int(round(hh))) for r,l,hh in zip(rows,lo_s,hi_s)]
 extent=w
 out,faces=build_shell_geometry(rows,w,h,cut) if include_shell else ([],[])
 aw,ah=1024,cut*4
 if include_shell:
  write_shell_textures(src,a,p,rows,cut,aw,ah)
 # Stem diameter measured from source opaque pixels, capped at 6% source width.
 stem_rows=[y for y in (range(min(cut+2,last_row-2),max(cut+3,last_row-1)) if adaptive else range(round(h*.82),round(h*.90))) if y<h] # rows past the image do not exist (canopy to the last row)
 stemwidth=min(w*.06,np.median([np.sum(a[y,:,3]>=220) for y in stem_rows])) if stem_rows else 0
 radius=max(.005,stemwidth/extent*(w/h)/2);stemtop=1-crown_bottom+.035
 for j in range(8 if stem else 0): # a dense shrub whose canopy reaches the ground has no stem in its source; a stub would be invented
  t=j*math.tau/8;v=(j+1)*math.tau/8;q=[(radius*math.cos(t),0,radius*math.sin(t)),(radius*math.cos(t)*.7,stemtop,radius*.7*math.sin(t)),(radius*math.cos(v)*.7,stemtop,radius*.7*math.sin(v)),(radius*math.cos(v),0,radius*math.sin(v))];uv=[(0,0),(0,1),(1,1),(1,0)];nm=(math.cos((t+v)/2),0,math.sin((t+v)/2))
  for f in [(0,1,2),(0,2,3)]:faces.append(('trunk',len(out)+1));out.extend([(q[i],uv[i],nm) for i in f])
 lines=[f'# opencmr2-source-canvas-1 {w} {h}','mtllib tree.mtl']
 for kind,j in [('v',0),('vt',1),('vn',2)]:lines += [kind+' '+' '.join(f'{v:.8f}' for v in q[j]) for q in out]
 last=None
 for mat,i in faces:
  if mat!=last:lines.append('usemtl '+mat);last=mat
  lines.append('f '+' '.join(f'{k}/{k}/{k}' for k in range(i,i+3)))
 (p/'source-vertices.json').write_text(json.dumps({'schema':'source-uv-per-obj-v-1','source_canvas_wh':[w,h],'vertices':[{'obj_v':i+1,'source_uv':[.5+float(q[0][0])*h/w,1-float(q[0][1])]} for i,q in enumerate(out)]},indent=2))
 (p/'recipe.json').write_text(json.dumps({'schema':'source-canvas-tree-1','source_canvas_wh':[w,h],'source_mapping':rel.as_posix(),'method':'4x premultiplied interpolation, no new detail; continuous cross-projection atlas','triangles':len(faces),'crown_pixels':[aw,ah],'stem_radius':float(radius)},indent=2)+'\n')
 (p/'tree.obj').write_text('\n'.join(lines)+'\n');(p/'tree.mtl').write_text('newmtl crown\nKd 1 1 1\nd 1\nmap_Kd crown.tga\nnewmtl cap\nKd 1 1 1\nd 1\nmap_Kd cap.tga\nnewmtl core\nKd 1 1 1\nd 1\nmap_Kd core.tga\nnewmtl trunk\nKd 1 1 1\nd 1\nmap_Kd trunk.tga\n')
 return (rel/'tree.obj').as_posix()

def crossed_tree(a,rel,with_stem=True,*,source=None):
 # Explicit opt-in cutout candidate, not a full3Dtree or private restored art.
 if source is None:
  with Image.open(a['path']) as image:source=image.convert('RGBA')
 src=source
 asset=tree(a,rel,stem=with_stem,include_shell=False,source=src);p=root/rel
 ar=np.array(src);h,w=ar.shape[:2]
 name=Path(a['texture']).stem;broad=name.startswith('tre_md')
 if broad:
  yy,xx=np.mgrid[:h,:w];ar[(yy>h*.72)&(abs(xx-w/2)<w*.08),3]=0
  ar[round(h*.94):,:,3]=0 # discard source ground grass, not tree foliage
 Image.fromarray(ar).convert('RGBa').resize((w*4,h*4),Image.Resampling.LANCZOS).convert('RGBA').save(p/'crossed.tga')
 old=(p/'tree.obj').read_text().splitlines();op=[];ot=[];on=[];stem=[];material=''
 for line in old:
  a=line.split()
  if not a:continue
  if a[0]=='v':op.append(a[1:])
  elif a[0]=='vt':ot.append(a[1:])
  elif a[0]=='vn':on.append(a[1:])
  elif a[0]=='usemtl':material=a[1]
  elif a[0]=='f' and material=='trunk':stem.append([list(map(int,x.split('/'))) for x in a[1:]])
 points=[];uv=[];normals=[[0,0,1]];faces=[]
 for k in range(4):
  theta=k*math.pi/4;co,si=math.cos(theta),math.sin(theta);start=len(points)
  for j in range(9):
   y=j/8;depth=.025*math.sin(j*1.7+k)*min(1,y*5)
   for x in [-w/h/2,w/h/2]:points.append([x*co-depth*si,y,x*si+depth*co]);uv.append([0 if x<0 else 1,y])
  for j in range(8):
   v=start+j*2;faces.extend([(v,v+1,v+2),(v+1,v+3,v+2)])
 lines=[f'# opencmr2-source-canvas-1 {w} {h}','mtllib tree.mtl'];ff=['usemtl crown']
 for face in faces:ff.append('f '+' '.join(f'{v+1}/{v+1}/1' for v in face))
 if broad:
  ff.append('usemtl trunk')
  for face in stem:
   ids=[]
   for v,t,n in face:
    points.append(list(map(float,op[v-1])));uv.append(list(map(float,ot[t-1])));normals.append(list(map(float,on[n-1])));ids.append(f'{len(points)}/{len(uv)}/{len(normals)}')
   ff.append('f '+' '.join(ids))
 lines+=['v '+' '.join(map(str,v)) for v in points]+['vt '+' '.join(map(str,v)) for v in uv]+['vn '+' '.join(map(str,v)) for v in normals]+ff
 (p/'tree.obj').write_text('\n'.join(lines)+'\n')
 (p/'tree.mtl').write_text('newmtl crown\nKd 1 1 1\nd 1\nmap_Kd crossed.tga\nnewmtl trunk\nKd 1 1 1\nd 1\nmap_Kd trunk.tga\n')
 (p/'source-vertices.json').write_text(json.dumps({'schema':'source-uv-per-obj-v-1','source_canvas_wh':[w,h],'vertices':[{'source_uv':[.5+v[0]*h/w,1-v[1]]}for v in points]},indent=2))
 metadata=json.loads((p/'recipe.json').read_text());metadata.update(method='4x premultiplied interpolation, no new detail; fixed source-projection cutouts',crown_pixels=[w*4,h*4],geometry='four fixed intersecting cutout planes, not full3D',triangles=len(faces)+(len(stem) if broad else 0),alpha_changes='broadleaf lower central stem and bottom6% removed from canopy; separate original stem' if broad else 'original source alpha interpolated')
 (p/'recipe.json').write_text(json.dumps(metadata,indent=2)+'\n')
 for shell_only in ('crown.tga','cap.tga','core.tga'): # A prior shell attempt may have left textures.
  (p/shell_only).unlink(missing_ok=True)
 return asset

# --- Silhouette-driven volume trees (--all-trees dense crowns) ---------------------------------------------
# The smoothed shell turned narrow pines and eucalypts into rounded pillars and palms into closed blobs: it
# replaces the card's gaps with a continuous surface and smears the projection across it. A volume tree keeps
# the card as it is. One upright card plane gives the exact front silhouette, trunk and branches; crossed
# "clump" cards cut from the same texture are placed in depth around the trunk axis so the crown has volume
# from every angle. A clump sits on an opaque texel and shows the card around that texel, so seen from the
# front it lands where its own foliage is: nothing is drawn outside the card's row envelope, and gaps with
# no foliage get no clump. The silhouette class only decides depth, clump shape and droop.
def silhouette_metrics(alpha):
 m=np.asarray(alpha)>=128;h,w=m.shape;wid=m.sum(1);op=np.where(wid>0)[0]
 if len(op)<4:raise ValueError('Empty source alpha')
 top,bottom=int(op.min()),int(op.max())
 cut=round(crown_profile(alpha)[0]*h);cut=max(top+2,min(cut,bottom+1))
 crown=m[top:cut];rows=[np.where(r)[0] for r in crown];env=np.array([r.max()+1-r.min() if len(r) else 0 for r in rows],float)
 ch=cut-top;cols=np.where(crown.any(0))[0];cw=int(cols.max()-cols.min()+1)
 third=max(1,ch//3);sm=np.convolve(np.pad(env,2,mode='edge'),np.ones(5)/5,mode='valid')
 # Trunk axis: median opaque column of the stem rows, else of the lowest crown rows.
 stem=m[cut:bottom+1];xs=np.where(stem)[1] if stem.any() else np.where(m[max(top,cut-max(2,ch//8)):cut])[1]
 axis=float(np.median(xs))+.5 if len(xs) else w/2
 return {'top':top,'bottom':bottom,'cut':int(cut),'axis':axis,'crown_width':cw,
  'aspect':cw/max(1,ch),'trunk':(bottom+1-cut)/max(1,bottom+1-top),
  'taper':float(env[:third].mean()/max(1.,env[-third:].mean())),'widest':float(np.argmax(sm)/max(1,ch-1)),
  'fill':float(crown.sum()/max(1.,env.sum()))}

# depth: crown half-depth over half-width. cols: clump columns across the crown. pw/ph: clump size in columns.
# row: grid row pitch in columns. droop: maximum clump tilt in degrees. keep: least local alpha coverage.
VOLUME_CLASSES={
 'conifer':dict(depth=1.0,cols=7,pw=2.4,ph=1.5,row=.7,droop=24,keep=.30),  # wide-based taper: tiered skirts
 'columnar':dict(depth=.9,cols=5,pw=2.0,ph=2.0,row=.8,droop=10,keep=.30), # poplar/cypress/narrow pine
 'umbrella':dict(depth=.9,cols=9,pw=2.1,ph=1.5,row=.6,droop=8,keep=.30),  # acacia: wide, low, round from above
 'open':dict(depth=.85,cols=7,pw=1.9,ph=1.9,row=.8,droop=12,keep=.45),    # gappy eucalypt/broadleaf clumps
 'round':dict(depth=.85,cols=7,pw=2.0,ph=2.0,row=.8,droop=12,keep=.30),   # dense broadleaf
 'radial':dict(planes=4,cols=0),                                           # fan palm / candelabra: card planes fanned from the crown base, no clumps
}
def shape_class(m):
 # Crown down to the ground, top as wide as the base and widest in the upper part: fronds or candelabra arms
 # spreading from the base. Clumps would cut the fronds apart, so the whole card is fanned around the axis.
 # A ground-reaching card more than 1.4 times as wide as tall is a row of shrubs, not one fan.
 if m['trunk']<.12 and m['taper']>=.85 and m['widest']<.65 and m['aspect']<1.4:return 'radial'
 if m['taper']<.5 and m['widest']>=.65 and m['aspect']<1.3:return 'conifer'
 if m['aspect']<.75:return 'columnar'
 if m['aspect']>=1.5 and m['trunk']>=.3:return 'umbrella'
 if m['fill']<.85:return 'open'
 return 'round'

def volume_geometry(alpha,metrics,cls,seed):
 """Front-faithful clump volume. Returns (quads, clumps, facts). A quad is (material, corners xyz, card rect
 x0,x1,y0,y1 in pixels, clump index or -1); a clump is (centre px, py, rect, mask phase seed)."""
 m=np.asarray(alpha)>=128;h,w=m.shape;P=VOLUME_CLASSES[cls];rng=np.random.default_rng(seed)
 top,cut,axis=metrics['top'],metrics['cut'],metrics['axis']
 quads=[];clumps=[]
 def quad(material,center,udir,vdir,rect,clump=-1):
  x0,x1,y0,y1=rect;cx,cy=(x0+x1)/2,(y0+y1)/2;corners=[]
  for px,py in ((x0,y1),(x1,y1),(x1,y0),(x0,y0)):
   du,dv=(px-cx)/h,(cy-py)/h;corners.append([center[k]+udir[k]*du+vdir[k]*dv for k in range(3)])
  quads.append((material,corners,rect,clump))
 # Upright card planes through the trunk axis, the first facing front (the exact card). Eight rows each so the
 # runtime's height-weighted wind bends them smoothly.
 ax=(axis-w/2)/h;off=(w/2-axis)/h
 for yaw in (k*math.pi/P.get('planes',2) for k in range(P.get('planes',2))):
  co,si=math.cos(yaw),math.sin(yaw)
  for j in range(8):
   y0,y1=h*j/8,h*(j+1)/8;quad('crown',[ax+off*co,1-(y0+y1)/2/h,off*si],(co,0,si),(0,1,0),(0,w,y0,y1))
 if not P.get('cols'):return quads,clumps,{'class':cls,'clumps':0,'triangles':2*len(quads)}
 crown=m[top:cut];filled=crown.any(1)
 lo=np.where(filled,crown.argmax(1),0);hi=np.where(filled,w-crown[:,::-1].argmax(1),0)
 cw=metrics['crown_width'];gx=max(2.,cw/P['cols']);gy=max(2.,gx*P['row']);pw,ph=gx*P['pw'],gx*P['ph']
 integral=np.pad(m.astype(np.int64).cumsum(0).cumsum(1),((1,0),(1,0)))
 def coverage(x,y,r):
  x0,x1=max(0,int(x-r)),min(w,int(x+r)+1);y0,y1=max(0,int(y-r)),min(h,int(y+r)+1)
  return (integral[y1,x1]-integral[y0,x1]-integral[y1,x0]+integral[y0,x0])/max(1,(x1-x0)*(y1-y0))
 xmin,xmax=int(lo[filled].min()),int(hi[filled].max());y=top+gy/2
 while y<cut:
  row=[];x=xmin+gx/2
  while x<xmax:
   cx_=int(min(w-1,max(0,x+rng.uniform(-.35,.35)*gx)));cy_=int(min(cut-1,max(top,y+rng.uniform(-.35,.35)*gy)))
   if coverage(cx_,cy_,gx/2)>=P['keep'] and not m[cy_,cx_]: # snap onto the nearest opaque texel in the cell
    bx,by=max(0,int(cx_-gx/2)),max(top,int(cy_-gy/2));ys,xs=np.where(m[by:int(cy_+gy/2)+1,bx:int(cx_+gx/2)+1])
    if len(xs):k=int(np.argmin((xs+bx-cx_)**2+(ys+by-cy_)**2));cx_,cy_=int(xs[k]+bx),int(min(cut-1,ys[k]+by))
   if coverage(cx_,cy_,gx/2)>=P['keep'] and m[cy_,cx_]:row.append((cx_+.5,cy_+.5))
   x+=gx
  # Stratified depth per row, so the side view is covered as evenly as the front.
  strata=(np.arange(len(row))+.5)/max(1,len(row))*2-1;rng.shuffle(strata)
  for (px,py),s in zip(row,strata):
   r_=int(py)-top;R=max(axis-lo[r_],hi[r_]-axis,1.)
   zmax=P['depth']*R*math.sqrt(max(.15,1-((px-axis)/R)**2))
   s=float(np.clip(s+rng.uniform(-.5,.5)/max(1,len(row)),-1,1));z=math.copysign(abs(s)**.7,s)*zmax/h
   center=[(px-w/2)/h,1-py/h,z];phi=rng.uniform(0,math.pi/2);tilt=math.radians(rng.uniform(-1,1)*P['droop'])
   rect=(max(0.,px-pw/2),min(float(w),px+pw/2),max(0.,py-ph/2),min(float(h),py+ph/2));x0,x1,y0,y1=rect
   # Per crossed quad: how a card offset moves along x and z (the second quad is turned 90 degrees).
   ci=len(clumps);clumps.append({'px':px,'py':py,'rect':rect,'seed':int(rng.integers(1<<30)),'z':z*h,'tilt':(math.cos(tilt),math.sin(tilt)),
    'quads':((math.cos(phi),math.sin(phi)),(-math.sin(phi),math.cos(phi)))})
   for yaw in (phi,phi+math.pi/2):
    # Droop leans the clump in depth only (a shear, no sideways component): from the front a texel moves
    # toward the clump centre, x by the yaw cosine and y by the tilt cosine (clump_atlas keeps it in the envelope).
    co,si=math.cos(yaw),math.sin(yaw);udir=(co,0,si);vdir=(0,math.cos(tilt),math.sin(tilt))
    # Centre the quad on its rectangle so the clump's own texel (px,py) lands on the clump centre.
    du,dv=((x0+x1)/2-px)/h,(py-(y0+y1)/2)/h
    quad('clump',[center[k]+udir[k]*du+vdir[k]*dv for k in range(3)],udir,vdir,rect,ci)
  y+=gy
 return quads,clumps,{'class':cls,'clumps':len(clumps),'triangles':2*len(quads)}

def clump_atlas(card4,clumps,alpha,depth,axis,pad=8,budget=1024*1024):
 """Pack one masked tile per clump. The mask is an irregular blob that prefers to cut through the card's own
 thin or empty foliage, so a clump never shows a straight cut edge. Returns (RGBA atlas, tile UV rects)."""
 h,w=alpha.shape;opaque=alpha>=128;filled=opaque.any(1)
 lo=np.where(filled,opaque.argmax(1),w);hi=np.where(filled,w-opaque[:,::-1].argmax(1),0)
 # Card foliage grown by two texels: from the front a clump texel may only land on (or next to) card foliage,
 # so the card's gaps stay open even where a turned clump shows its patch mirrored.
 near=np.array(Image.fromarray(opaque.astype(np.uint8)*255).filter(__import__('PIL.ImageFilter',fromlist=['x']).MaxFilter(5)))>=128
 zlim=depth*np.maximum(np.maximum(axis-lo,hi-axis),0) # crown half-depth per row: depth follows the row's width
 # Twice the card resolution, less when the clumps would not fit the texture budget.
 area=sum((c['rect'][1]-c['rect'][0]+2*pad)*(c['rect'][3]-c['rect'][2]+2*pad) for c in clumps)
 scale=min(2.,math.sqrt(.8*budget/max(1.,area)))
 dens=np.asarray(Image.fromarray(alpha).filter(__import__('PIL.ImageFilter',fromlist=['x']).BoxBlur(max(1,w//64))),float)/255
 sizes=[(max(1,round((c['rect'][1]-c['rect'][0])*scale)),max(1,round((c['rect'][3]-c['rect'][2])*scale))) for c in clumps]
 width=1024 if max([w*scale]+[s[0] for s in sizes])<=1024-2*pad else 2048
 # Shelf packing in clump order: deterministic.
 placed=[];x=y=shelf=0
 for tw,th in sizes:
  if x+tw+2*pad>width:x=0;y+=shelf;shelf=0
  placed.append((x+pad,y+pad));x+=tw+2*pad;shelf=max(shelf,th+2*pad)
 height=max(16,-(-(y+shelf)//16)*16)
 atlas=np.zeros((height,width,4),np.uint8);rects=[]
 big=card4.convert('RGBa');f=card4.width/w
 for c,(tw,th),(ax_,ay_) in zip(clumps,sizes,placed):
  px,py,(x0,x1,y0,y1),phase,(ct,st)=c['px'],c['py'],c['rect'],c['seed'],c['tilt']
  tile=np.array(big.resize((tw,th),Image.Resampling.LANCZOS,box=(x0*f,y0*f,x1*f,y1*f)).convert('RGBA'))
  rng=np.random.default_rng(phase);yy,xx=np.mgrid[:th,:tw]
  sx=x0+(xx+.5)/tw*(x1-x0);sy=y0+(yy+.5)/th*(y1-y0)
  dx=(sx-px)/max(1e-6,(x1-x0)/2);dy=(sy-py)/max(1e-6,(y1-y0)/2);d=np.hypot(dx,dy);t=np.arctan2(dy,dx)
  edge=.8+sum(rng.uniform(.03,.07)*np.sin(k*t+rng.uniform(0,math.tau)) for k in (2,3,5))
  # Coarse value noise breaks the blob outline; the blurred card alpha moves the cut into thin foliage.
  noise=np.array(Image.fromarray(rng.uniform(0,255,(5,5)).astype(np.uint8)).resize((tw,th),Image.Resampling.BICUBIC),float)/127.5-1
  local=dens[np.clip(sy.astype(int),0,h-1),np.clip(sx.astype(int),0,w-1)]
  keep=(edge-d)+.5*(local-.6)+.15*noise>0
  # Never wider than the card from the front: drop texels that either crossed quad would show outside the
  # card's row envelope once its yaw and droop pull them toward the clump centre.
  # Depth likewise stays within the class depth of that row, so a clump never sticks out sideways.
  fy=np.clip((py+(sy-py)*ct).astype(int),0,h-1)
  for co,si in c['quads']:
   fx=px+(sx-px)*co;fz=c['z']+(sx-px)*si+(py-sy)*st
   keep&=(fx>=lo[fy])&(fx<=hi[fy])&near[fy,np.clip(fx.astype(int),0,w-1)]&(np.abs(fz)<=zlim[fy]+1)
  tile[:,:,3]=np.where(keep,tile[:,:,3],0).astype(np.uint8)
  atlas[ay_:ay_+th,ax_:ax_+tw]=tile;rects.append((ax_/width,ay_/height,(ax_+tw)/width,(ay_+th)/height))
 return Image.fromarray(atlas),rects

def volume_tree(a,rel,*,source=None):
 import hashlib
 if source is None:
  with Image.open(a['path']) as image:source=image.convert('RGBA')
 src=source;ar=np.array(src);h,w=ar.shape[:2];p=root/rel;p.mkdir(parents=True,exist_ok=True)
 metrics=silhouette_metrics(ar[:,:,3]);cls=shape_class(metrics)
 seed=int.from_bytes(hashlib.sha256(ar.tobytes()).digest()[:8],'little') # deterministic per card bytes
 quads,clumps,facts=volume_geometry(ar[:,:,3],metrics,cls,seed)
 # 4x by two passes of the integer source2x filter (premultiplied bilinear): unlike Lanczos it does not ring at
 # leaf edges, so the alpha-tested crown has fewer one-texel specks and pinholes (the "spotted" look).
 import importlib.util
 spec=importlib.util.spec_from_file_location('integer_filter',Path(__file__).with_name('integer_filter.py'));filt=importlib.util.module_from_spec(spec);spec.loader.exec_module(filt)
 card4=filt.levels(filt.levels(src)[0])[0];card4.save(p/'crossed.tga')
 atlas,tiles=clump_atlas(card4,clumps,ar[:,:,3],VOLUME_CLASSES[cls].get('depth',1),metrics['axis']);atlas.save(p/'clumps.tga')
 pts=[];uvs=[];normals=[];faces={'crown':[],'clump':[]}
 for material,corners,(x0,x1,y0,y1),ci in quads:
  base=len(pts);q=np.array(corners);n=np.cross(q[1]-q[0],q[2]-q[0]);n/=max(np.linalg.norm(n),1e-12);normals.append(n)
  if ci<0:tex=[(x0/w,1-y1/h),(x1/w,1-y1/h),(x1/w,1-y0/h),(x0/w,1-y0/h)]
  else:u0,v0,u1,v1=tiles[ci];tex=[(u0,1-v1),(u1,1-v1),(u1,1-v0),(u0,1-v0)]
  pts+=corners;uvs+=tex
  faces[material]+=[((base,base+1,base+2),len(normals)),((base,base+2,base+3),len(normals))]
 lines=[f'# opencmr2-source-canvas-1 {w} {h}','mtllib tree.mtl']
 lines+=['v '+' '.join(f'{c:.6f}' for c in v) for v in pts]+['vt '+' '.join(f'{c:.6f}' for c in t) for t in uvs]
 lines+=['vn '+' '.join(f'{c:.6f}' for c in n) for n in normals]
 for material in ('crown','clump'):
  if faces[material]:lines+=['usemtl '+material]+['f '+' '.join(f'{v+1}/{v+1}/{n}' for v in f) for f,n in faces[material]]
 (p/'tree.obj').write_text('\n'.join(lines)+'\n')
 (p/'tree.mtl').write_text('newmtl crown\nKd 1 1 1\nd 1\nmap_Kd crossed.tga\nnewmtl clump\nKd 1 1 1\nd 1\nmap_Kd clumps.tga\n')
 (p/'source-vertices.json').write_text(json.dumps({'schema':'source-uv-per-obj-v-1','source_canvas_wh':[w,h],'vertices':[{'obj_v':i+1,'source_uv':[.5+v[0]*h/w,1-v[1]]} for i,v in enumerate(pts)]},indent=2))
 (p/'recipe.json').write_text(json.dumps({'schema':'source-canvas-tree-1','source_canvas_wh':[w,h],'source_mapping':rel.as_posix(),
  'method':'4x integer source2x twice, no new detail; card planes plus masked card clumps in depth','geometry':'silhouette volume '+cls,
  'crown_pixels':[w*4,h*4],'clump_pixels':list(atlas.size),**facts,'metrics':{k:(round(v,4) if isinstance(v,float) else v) for k,v in metrics.items()}},indent=2)+'\n')
 for stale in ('crown.tga','cap.tga','core.tga','trunk.tga'):(p/stale).unlink(missing_ok=True)
 return (rel/'tree.obj').as_posix()

# --- Multi-tree atlases (--all-trees) ---------------------------------------------------------------------
# Some cards hold two to four trees or bushes side by side, and each stage billboard shows one of them through a
# sub-rectangle of UVs. The atlas is split into its trees, each converted on its own canvas like a single card.
# The manifest records where that canvas and the tree's alpha box sit in the atlas (placement string), so the
# runtime can match a billboard's UV rectangle to one tree (game/SceneryAtlas.h) and fit the tree to the quad.
ATLAS_INDEX='atlas-index.json'
ATLAS_RUN_SHARE=.1 # a run of columns or rows with less than this share of the region's alpha joins its neighbour
ATLAS_PAD=2        # transparent texels kept around a tree's alpha box, clipped to the atlas and to its cell
# Billboard to tree matching. Mirrors SceneryAtlas::Select: a billboard selects the one tree whose alpha box lies
# at least ATLAS_SELECT inside its UV rectangle, while no other tree has more than ATLAS_REJECT of its box inside.
ATLAS_SELECT,ATLAS_REJECT=.8,.2

def _alpha_groups(counts,share=ATLAS_RUN_SHARE):
 # Runs of occupied columns (or rows), separated by fully empty ones. A light run (a stray branch tip or speck)
 # merges into its nearer neighbour, so only gaps between substantial groups split the atlas.
 runs=[];start=None
 for i,c in enumerate(counts):
  if c and start is None:start=i
  if not c and start is not None:runs.append([start,i]);start=None
 if start is not None:runs.append([start,len(counts)])
 mass=[int(counts[a:b].sum()) for a,b in runs];total=sum(mass)
 while len(runs)>1:
  k=min(range(len(runs)),key=lambda i:mass[i])
  if mass[k]>=share*total:break
  j=1 if k==0 else k-1 if k==len(runs)-1 else (k-1 if runs[k][0]-runs[k-1][1]<=runs[k+1][0]-runs[k][1] else k+1)
  a,b=min(k,j),max(k,j);runs[a]=[runs[a][0],runs[b][1]];mass[a]+=mass[b];del runs[b];del mass[b]
 return runs

def _alpha_box(m,x0,y0,x1,y1):
 sub=m[y0:y1,x0:x1]
 if not sub.any():return None
 ys=np.where(sub.any(1))[0];xs=np.where(sub.any(0))[0]
 return (int(x0+xs.min()),int(y0+ys.min()),int(x0+xs.max()+1),int(y0+ys.max()+1))

def split_atlas(alpha,cells=None):
 """Split an atlas card into its trees. Returns [(cell, box)] in source pixels (x0,y0,x1,y1, end exclusive), in
 reading order: the cell is the part of the atlas that belongs to the tree (up to the middle of the empty gaps
 around it), the box its alpha bounding box.
 Without cells, recursive cuts along empty column/row gaps (_alpha_groups). Reviewed cells (atlas-index.json,
 normalized) are for atlases whose trees overlap in both directions so no empty gap separates them."""
 m=np.asarray(alpha)>=128;h,w=m.shape
 if cells:
  out=[]
  for c in cells:
   cell=(round(c[0]*w),round(c[1]*h),round(c[2]*w),round(c[3]*h));box=_alpha_box(m,*cell)
   if box is None:raise ValueError('Atlas cell holds no opaque texels: '+str(c))
   out.append((cell,box))
  return out
 def cut(rx0,ry0,rx1,ry1,depth):
  # Region rx0..ry1; a split hands each group the region up to the middle of the empty gaps beside it.
  box=_alpha_box(m,rx0,ry0,rx1,ry1)
  if box is None:return []
  x0,y0,x1,y1=box;sub=m[y0:y1,x0:x1]
  if depth<4:
   for axis in (0,1):
    groups=_alpha_groups(sub.sum(axis))
    if len(groups)>1:
     start,(lo,hi)=(x0,(rx0,rx1)) if axis==0 else (y0,(ry0,ry1))
     edges=[lo]+[start+(groups[i][1]+groups[i+1][0])//2 for i in range(len(groups)-1)]+[hi]
     return [t for i in range(len(groups)) for t in (cut(edges[i],ry0,edges[i+1],ry1,depth+1) if axis==0 else cut(rx0,edges[i],rx1,edges[i+1],depth+1))]
  return [((rx0,ry0,rx1,ry1),box)]
 return cut(0,0,w,h,0)

def atlas_inside(box,card):
 # Share of a tree's box area that lies inside a billboard's UV rectangle (both normalized u0,v0,u1,v1).
 area=max(0.,box[2]-box[0])*max(0.,box[3]-box[1])
 if area<=0:return 0.
 iw=max(0.,min(box[2],card[2])-max(box[0],card[0]));ih=max(0.,min(box[3],card[3])-max(box[1],card[1]))
 return iw*ih/area

def atlas_select(card,boxes):
 """Index of the tree a billboard UV rectangle selects, or -1 (no tree, or more than one): see SceneryAtlas::Select."""
 inside=[atlas_inside(b,card) for b in boxes];picked=[i for i,s in enumerate(inside) if s>=ATLAS_SELECT]
 if len(picked)!=1 or any(s>ATLAS_REJECT for i,s in enumerate(inside) if i!=picked[0]):return -1
 return picked[0]

ATLAS_MAX_SHOWN=4 # trees one billboard may show whole (SceneryAtlas::SelectAll's caller draws at most this many)
def atlas_select_all(card,boxes):
 """Every tree a billboard shows whole (see SceneryAtlas::SelectAll): one for the usual billboard, all of them for a
 billboard that shows the whole card. [] when a tree is cut (more than ATLAS_REJECT but less than ATLAS_SELECT inside),
 none is shown, or more than ATLAS_MAX_SHOWN are."""
 picked=[]
 for i,b in enumerate(boxes):
  s=atlas_inside(b,card)
  if s>=ATLAS_SELECT:picked.append(i)
  elif s>ATLAS_REJECT:return []
 return picked if len(picked)<=ATLAS_MAX_SHOWN else []

def placement(width,height,canvas,box):
 # Manifest placement for tree/tree-atlas rows: atlas size, the tree's canvas, its alpha box (pixels).
 return ','.join(str(int(v)) for v in (width,height,*canvas,*box))

def atlas_crops(decoded,cells=None):
 """Per tree: (canvas, box, RGBA crop). The crop keeps ATLAS_PAD transparent texels around the box and clears
 every texel outside the tree's own cell, so no neighbour shows on its canvas."""
 ar=np.array(decoded);h,w=ar.shape[:2];out=[]
 trees=split_atlas(ar[:,:,3],cells)
 # A reviewed atlas that no longer splits would silently become one wide tree no billboard selects.
 if len(trees)<2:raise ValueError('Atlas card does not split into trees; add reviewed cells to '+ATLAS_INDEX)
 for cell,box in trees:
  canvas=(max(0,cell[0],box[0]-ATLAS_PAD),max(0,cell[1],box[1]-ATLAS_PAD),min(w,cell[2],box[2]+ATLAS_PAD),min(h,cell[3],box[3]+ATLAS_PAD))
  crop=ar[canvas[1]:canvas[3],canvas[0]:canvas[2]].copy()
  yy,xx=np.mgrid[canvas[1]:canvas[3],canvas[0]:canvas[2]]
  crop[:,:,3]=np.where((xx>=cell[0])&(xx<cell[2])&(yy>=cell[1])&(yy<cell[3]),crop[:,:,3],0)
  out.append((canvas,box,Image.fromarray(crop)))
 return out

# multi-trunk-atlas: bare trunks (Sweden tre_sd2c) that stage billboards stack under a crown card (tre_sd2a) in one mesh.
ATLAS_CATEGORIES=('multi-tree-atlas','multi-bush-atlas','multi-trunk-atlas')
def merge_atlas_index(index,path):
 """Add the pinned atlas cards (atlas-index.json) to the source index. An atlas entry replaces a source-index entry
 for the same card (Greece tre_40/tre_sp2 were once pinned as single trees) only when the bytes agree."""
 if not path.is_file():return index
 doc=json.loads(path.read_text(encoding='utf-8'))
 if doc.get('schema')!='opencmr2-atlas-index-1':raise ValueError('Unsupported '+path.name)
 merged=dict(index)
 for key,rec in doc['atlases'].items():
  if rec.get('category') not in ATLAS_CATEGORIES:raise ValueError('Atlas entry has no atlas category: '+key)
  if key in merged and merged[key]['sha256']!=rec['sha256']:raise ValueError('Atlas entry disagrees with source-index.json: '+key)
  merged[key]={**rec,'kind':'tree'}
 return merged

def convert_card(a,rel,decoded,*,bush,archive,stem,crossed=False,trunk=False):
 """One tree or bush card (or one tree cut from an atlas) under --all-trees. Returns (asset, coverage status)."""
 # A bare trunk (the lower card of a stacked billboard): crossed planes of the card, with no crown or stem split.
 if trunk:return crossed_tree(a,rel,with_stem=False,source=decoded),'trunk-crossed'
 alpha=np.array(decoded.getchannel('A'))
 # Bushes: the source decides. A canopy that reaches the bottom rows has no stem, so none is built. The Finland bsh_01/02 textures are
 # horizontal leaf strips on a palm-like trunk: a closed shell turned them into a perforated cage in the contact sheet, so they use the crossed planes that keep the strips whole.
 # Private all-source preview rejected closed glossy blobs for the narrow birches tre_wb1/tre_gr1.
 source_cutout=stem in ('tre_wb1','tre_gr1')
 sparse=crossed or bush or source_cutout or is_sparse(alpha)
 no_stem=bush and crown_profile(alpha)[0]>=.9
 # Dense crowns: silhouette-classed volume (card planes plus card clumps). It draws the card's own stem and never invents one.
 def build(no_stem):return crossed_tree(a,rel,with_stem=not no_stem,source=decoded) if sparse else volume_tree(a,rel,source=decoded)
 try:asset=build(no_stem)
 except NoStemData: # the source has no opaque stem texels (e.g. Greece tre_40), so build the crown without inventing a stem instead of aborting the whole pack
  no_stem=True;asset=build(True)
 status=('adaptive-crossed'+('-no-stem-data' if no_stem and not bush else '')) if sparse else 'adaptive-volume-'+shape_class(silhouette_metrics(alpha))
 return asset,status

MN9A_ARM={'pivot':[68,14],'polygon':[[64,13],[69,8],[96,4],[98,11],[75,16],[70,20]]}

def _mn9a_layers(src):
 mask=Image.new('L',src.size);ImageDraw.Draw(mask).polygon([tuple(p) for p in MN9A_ARM['polygon']],fill=255)
 arm=src.copy();arm.putalpha(Image.composite(src.getchannel('A'),Image.new('L',src.size),mask))
 base=src.copy();base.putalpha(Image.composite(Image.new('L',src.size),src.getchannel('A'),mask))
 d=ImageDraw.Draw(base)
 d.polygon([(87,11),(88,8),(93,7),(98,8),(101,11),(101,14),(97,16),(92,15)],fill=(74,64,54,255))
 d.polygon([(89,11),(93,10),(99,11),(99,14),(94,16),(90,14)],fill=(129,111,94,255))
 d.polygon([(86,14),(86,11),(89,10),(91,12),(89,15)],fill=(58,50,43,255))
 return base,arm,mask

def articulated_spectator(src):
 # Exact manually authored demo recipe, only for hash-verified spc_mn9a.
 # This is four forearm poses on a 2D atlas, not a general skeleton.
 base,arm,_=_mn9a_layers(src)
 poses=[]
 for angle in [0,10,20,10]:
  im=base.copy();im.alpha_composite(arm.rotate(gained(angle),resample=Image.Resampling.BICUBIC,center=(68,14)));poses.append(im)
 return poses

# Authored masks are normalized to the original128pxFranceatlases.
# High/low source variants are hash-gated by source-index before this function.
FOREGROUND_LIMBS = {'spc_mn15a': {'angles': [0, 8, 16, 8],
               'pivot': [9, 18],
               'plate': [],
               'polygon': [[6, 17], [8, 12], [18, 7], [23, 5], [26, 7], [24, 10], [16, 12], [11, 20]]},
 'spc_mn1a': {'angles': [0, 8, 16, 8],
              'pivot': [8, 18],
              'plate': [],
              'polygon': [[4, 16], [7, 12], [18, 7], [25, 4], [28, 7], [19, 11], [11, 19]]},
 'spe_05': {'angles': [0, -5, -10, -5],
            'pivot': [34, 38],
            'plate': [],
            'polygon': [[30, 38],
                        [36, 37],
                        [36, 48],
                        [34, 55],
                        [40, 58],
                        [40, 62],
                        [32, 63],
                        [28, 58],
                        [29, 48]]},
 'spe_10': {'angles': [0, 8, 16, 8],
            'pivot': [28, 19],
            'plate': [],
            'polygon': [[25, 17], [29, 12], [39, 6], [48, 4], [50, 9], [39, 11], [32, 20]]}}
# Explicit source-space masks. One person per group, not one whole-atlas warp.
EXPANDED_LIMBS = {'spc_mn11a': {'angles': [0, -7, -14, -7],
               'donor': [-7, 0],
               'pivot': [41, 59],
               'polygon': [[39, 57],
                           [44, 58],
                           [43, 64],
                           [39, 69],
                           [38, 75],
                           [34, 77],
                           [29, 74],
                           [32, 68],
                           [37, 64]]},
 'spc_mn13a': {'angles': [0, 7, 14, 7],
               'donor': [0, -10],
               'pivot': [31, 42],
               'polygon': [[7, 38],
                           [14, 39],
                           [23, 40],
                           [33, 40],
                           [34, 44],
                           [28, 46],
                           [16, 44],
                           [7, 42]]},
 'spc_mn7a': {'angles': [0, -9, -18, -9],
              'donor': [-2, -10],
              'pivot': [43, 47],
              'polygon': [[39, 45],
                          [46, 45],
                          [46, 50],
                          [40, 56],
                          [32, 60],
                          [27, 61],
                          [25, 58],
                          [30, 55],
                          [37, 51]]},
 'spe_06': {'angles': [0, -7, -14, -7],
            'donor': [-8, 0],
            'pivot': [96, 21],
            'polygon': [[87, 8],
                        [90, 6],
                        [94, 9],
                        [96, 16],
                        [99, 20],
                        [96, 24],
                        [92, 20],
                        [90, 13]]},
 'spe_07': {'angles': [0, 8, 16, 8],
            'donor': [0, 10],
            'pivot': [76, 19],
            'polygon': [[72, 17],
                        [74, 11],
                        [84, 8],
                        [94, 7],
                        [95, 11],
                        [87, 13],
                        [79, 17],
                        [77, 21]]},
 'spe_08': {'angles': [0, -8, -16, -8],
            'donor': [0, -9],
            'pivot': [59, 49],
            'polygon': [[39, 46],
                        [44, 47],
                        [51, 47],
                        [59, 47],
                        [61, 50],
                        [55, 53],
                        [46, 52],
                        [39, 50]]},
 'spe_09': {'angles': [0, -8, -16, -8],
            'donor': [0, 10],
            'pivot': [117, 39],
            'polygon': [[101, 33],
                        [105, 30],
                        [111, 33],
                        [117, 35],
                        [120, 39],
                        [117, 42],
                        [111, 38],
                        [105, 38]]}}
FINLAND_LIMBS = {'spc_ma02': {'angles': [0, -7, -14, -7],
              'pivot': [115, 43],
              'polygon': [[113, 41],
                          [118, 43],
                          [119, 54],
                          [118, 66],
                          [116, 78],
                          [111, 77],
                          [112, 67],
                          [113, 55]]},
 'spc_ma05': {'angles': [0, 7, 14, 7],
              'pivot': [13, 42],
              'polygon': [[11, 40],
                          [16, 41],
                          [16, 49],
                          [15, 58],
                          [15, 64],
                          [11, 66],
                          [8, 63],
                          [9, 55],
                          [10, 47]]},
 'spc_ma07': {'angles': [0, 7, 14, 7],
              'pivot': [12, 43],
              'polygon': [[8, 41],
                          [15, 41],
                          [15, 51],
                          [16, 61],
                          [15, 71],
                          [10, 72],
                          [8, 66],
                          [8, 55]]},
 'spc_ma08': {'angles': [0, -7, -14, -7],
              'pivot': [116, 44],
              'polygon': [[114, 42],
                          [119, 43],
                          [120, 51],
                          [119, 61],
                          [117, 68],
                          [113, 67],
                          [114, 59],
                          [114, 50]]},
 'spc_ma11': {'angles': [0, 7, 14, 7],
              'pivot': [11, 47],
              'polygon': [[9, 47],
                          [13, 45],
                          [18, 48],
                          [23, 49],
                          [25, 52],
                          [21, 55],
                          [15, 53],
                          [10, 51]]},
 'spc_ma12': {'angles': [0, -7, -14, -7],
              'pivot': [120, 37],
              'polygon': [[117, 35],
                          [122, 36],
                          [124, 43],
                          [124, 49],
                          [120, 53],
                          [116, 51],
                          [118, 46],
                          [117, 41]]}}
FOREGROUND_LIMBS.update(FINLAND_LIMBS)
FOREGROUND_LIMBS.update(EXPANDED_LIMBS)
ANIM_GAIN=1.0  # --animation-gain: scales the spectators' sway distance and arm swing angle; 1.0 is the reviewed original

def gained(angle):
 return max(-110.0,min(110.0,angle*ANIM_GAIN))

def _limb_layers(src,name):
 # 128px source -> (base with the authored plate/donor repair, arm layer, arm mask) for one authored limb.
 if name=='spc_mn9a':return _mn9a_layers(src)
 if True:
  r=FOREGROUND_LIMBS[name];mask=Image.new('L',src.size);ImageDraw.Draw(mask).polygon([tuple(p) for p in r['polygon']],fill=255)
  arm=src.copy();arm.putalpha(Image.composite(src.getchannel('A'),Image.new('L',src.size),mask))
  base=src.copy();base.putalpha(Image.composite(Image.new('L',src.size),src.getchannel('A'),mask))
  if name in EXPANDED_LIMBS:
   dx,dy=r['donor']
   for y in range(128):
    for x in range(128):
     if mask.getpixel((x,y)) and 0<=x+dx<128 and 0<=y+dy<128:
      px=src.getpixel((x+dx,y+dy))
      if px[3] and not mask.getpixel((x+dx,y+dy)):base.putpixel((x,y),px)
   if name=='spe_07':
    base=src.copy();base.putalpha(Image.composite(Image.new('L',src.size),src.getchannel('A'),mask))
    ImageDraw.Draw(base).polygon([(87,9),(90,7),(94,8),(96,11),(95,14),(91,13)],fill=src.getpixel((93,14)))
  if name=='spe_05':
   # Continue the occluded purple-shirt neighbour behind the moving arm.
   for y in range(38,64):
    for x in range(28,41):
     if mask.getpixel((x,y)):base.putpixel((x,y),src.getpixel((x-7,y)))
  plates={
   'spe_10':([(46,8),(48,6),(51,7),(51,11),(49,13),(47,11)],(156,128,111,255)),
   'spc_mn1a':([(23,8),(24,6),(27,6),(29,8),(29,11),(26,12)],(151,125,108,255)),
   'spc_mn15a':([(21,8),(23,7),(26,8),(28,10),(26,12),(22,11)],(124,104,86,255))}
  if name in plates:
   points,color=plates[name];ImageDraw.Draw(base).polygon(points,fill=color)
 return base,arm,mask

def _fill_enclosed(base,mask,src):
 # Vacated arm texels that lie inside the body (opaque non-arm source texels within 6px on both sides, along
 # the row or the column) are filled from their opaque neighbours; where the arm stuck out into the background
 # they stay clear.
 b=np.array(base).astype(np.float32);m=np.array(mask)>0;solid=(np.array(src)[...,3]>0)&~m
 h,w=m.shape;fill=np.zeros_like(m)
 for y,x in zip(*np.nonzero(m&(b[...,3]==0))):
  if (solid[y,max(0,x-6):x].any() and solid[y,x+1:x+7].any()) or (solid[max(0,y-6):y,x].any() and solid[y+1:y+7,x].any()):fill[y,x]=True
 for _ in range(32):
  if not fill.any():break
  opaque=b[...,3]>0;acc=np.zeros((h,w,4),np.float32);n=np.zeros((h,w),np.float32)
  for dy,dx in ((-1,0),(1,0),(0,-1),(0,1)):
   sh=np.roll(np.roll(b,dy,0),dx,1);so=np.roll(np.roll(opaque,dy,0),dx,1)
   acc+=sh*so[...,None];n+=so
  ready=fill&(n>0);b[ready]=acc[ready]/n[ready][:,None];b[ready,3]=255;fill&=~ready
 return Image.fromarray(np.clip(np.rint(b),0,255).astype(np.uint8),'RGBA')

def raised_angle(pivot,polygon):
 # Rotation (PIL degrees, counter-clockwise on screen) that turns the authored forearm from its rest direction
 # (pivot -> farthest mask vertex) to pointing up, leaning 20 degrees outward. Bounded to +/-160.
 far=max(polygon,key=lambda p:(p[0]-pivot[0])**2+(p[1]-pivot[1])**2)
 vx,vy=far[0]-pivot[0],pivot[1]-far[1] # y up
 now=math.degrees(math.atan2(vy,vx));target=90-20*(1 if vx>=0 else -1)
 turn=(target-now+180)%360-180
 return max(-160.0,min(160.0,turn))

def raised_pose(src,name):
 # Cheer frame for an atlas with an authored limb: the same arm mask and pivot, turned up past the authored
 # swing. Vacated body texels are filled from neighbours. Same size rules as foreground_limb_poses.
 original_size=src.size
 if src.size!=(128,128):src=src.resize((128,128),Image.Resampling.NEAREST)
 r=MN9A_ARM if name=='spc_mn9a' else FOREGROUND_LIMBS[name]
 base,arm,mask=_limb_layers(src,name)
 im=_fill_enclosed(base,mask,src)
 im.alpha_composite(arm.rotate(raised_angle(r['pivot'],r['polygon']),resample=Image.Resampling.BICUBIC,center=tuple(r['pivot'])))
 return im.resize((original_size[0]*2,original_size[1]*2),Image.Resampling.NEAREST)

def foreground_limb_poses(src,name):
 original_size=src.size
 if src.size!=(128,128):src=src.resize((128,128),Image.Resampling.NEAREST)
 if name=='spc_mn9a':poses=articulated_spectator(src)
 else:
  r=FOREGROUND_LIMBS[name];base,arm,_=_limb_layers(src,name)
  poses=[]
  for angle in r['angles']:
   im=base.copy();im.alpha_composite(arm.rotate(gained(angle),resample=Image.Resampling.BICUBIC,center=tuple(r['pivot'])));poses.append(im)
 return [im.resize((original_size[0]*2,original_size[1]*2),Image.Resampling.NEAREST) for im in poses]

# Raised-arm cheer frames (raised_pose), only where the contact sheet review found the result credible:
# the forearm comes free of the body and nothing is left behind. Reviewed on the 128px high sources.
# Rejected: spc_ma02/ma08 (sleeve remnants), spc_ma05 (sliver along the hip), spc_ma11/ma12/spe_06/spe_09
# (held object or hand stays in front of the body), spe_05/spc_mn7a/spc_mn11a/spc_mn13a (arm crosses the
# torso: dark hole or smear), spe_08 (folded arm), spc_mn15a (hand detaches from the arm).
# The 12-frame upper-body-sway atlases have no authored arm mask and keep the engine's upper-body reach.
RAISED_REVIEWED=frozenset({'spc_ma07','spe_07','spe_10','spc_mn1a','spc_mn9a'})

def spectator_raised(a,rel):
 # Path of the raised-arm cheer frame for this atlas, or None (manifest: frames field suffix "|path").
 name=Path(a.get('texture','')).stem
 if a.get('archive') not in ('frahit.bfl','fralot.bfl','finhit.bfl','finlot.bfl') or name not in RAISED_REVIEWED:return None
 src=Image.open(a['path']).convert('RGBA');p=root/rel;p.mkdir(parents=True,exist_ok=True)
 path=p/'raised.tga';raised_pose(src,name).save(path,compression=None);return (rel/path.name).as_posix()

def spectator(a,rel):
 p=root/rel;p.mkdir(parents=True,exist_ok=True);src=Image.open(a['path']).convert('RGBA');frames=[]
 name=Path(a.get('texture','')).stem
 if a.get('archive') in ('frahit.bfl','fralot.bfl','finhit.bfl','finlot.bfl') and (name in FOREGROUND_LIMBS or name=='spc_mn9a'):
  for i,pose in enumerate(foreground_limb_poses(src,name)):
   path=p/f'frame-{i:02}.tga';pose.save(path,compression=None);frames.append((rel/path.name).as_posix())
  return frames
 src=src.resize((src.width*2,src.height*2),Image.Resampling.NEAREST);ar=np.array(src);h,w=ar.shape[:2]
 # Subtle upper-body sway: original cutout remapped, lower 30% and feet fixed. No invented limbs.
 # Sway and bob are constant across each row. Copy rectangular spans for
 # consecutive rows with the same offsets, leaving clipped pixels transparent.
 y=np.arange(h);envelope=np.clip((.70-y/h)/.70,0,1);weight=envelope**2
 for i in range(12):
  dx=np.rint(math.sin(i*math.tau/12)*max(1,w*.009)*ANIM_GAIN*weight).astype(int)
  lift=np.zeros_like(y)
  if ANIM_GAIN>1.0:
   # Above gain 1 the sway-only people also bob; the lower 30 percent and feet stay put.
   lift=np.rint(abs(math.sin(i*math.tau/12*2))*h*.012*(ANIM_GAIN-1.0)*envelope).astype(int)
  ends=np.flatnonzero((dx[1:]!=dx[:-1])|(lift[1:]!=lift[:-1]))+1
  out=np.zeros_like(ar);start=0
  for stop in (*ends,h):
   shift=int(dx[start]);up=int(lift[start]);bottom=min(stop,h-up)
   left=max(0,shift);right=min(w,w+shift)
   if bottom>start and right>left:
    out[start:bottom,left:right]=ar[start+up:bottom+up,left-shift:right-shift]
   start=stop
  path=p/f'frame-{i:02}.tga';Image.fromarray(out).save(path,compression=None);frames.append((rel/path.name).as_posix())
 return frames

def read_archive(path, name, index):
 """Read and verify supported DDS entries without writing any output."""
 import gzip, struct, hashlib
 # Bound decompression before parsing untrusted local archives.
 with gzip.open(path, 'rb') as stream:
  blob = stream.read(256 * 1024 * 1024 + 1)
 if len(blob) > 256 * 1024 * 1024 or len(blob) < 12 or blob[:4] != b'CMPR':
  raise ValueError('Unsupported BFL header or size: ' + name)
 # Parse offsets against the same bounded buffer; copy only selected members.
 b = memoryview(blob)[8:]
 directory = struct.unpack_from('<I', b, len(b)-4)[0]
 if directory > len(b)-4:
  raise ValueError('BFL directory outside file: ' + name)
 pos = directory
 data = {}
 seen = set()
 while pos < len(b)-4:
  if pos+12 > len(b)-4:
   raise ValueError('Truncated BFL directory')
  size, offset, n = struct.unpack_from('<III', b, pos)
  pos += 12
  padded = (n+3)//4*4
  if n == 0 or n > 255 or pos+padded > len(b)-4:
   raise ValueError('Invalid BFL entry name')
  leaf = b[pos:pos+n].tobytes().decode('ascii')
  pos += padded
  if '/' in leaf or chr(92) in leaf or '..' in leaf or offset+size > directory or leaf in seen:
   raise ValueError('Unsafe or duplicate BFL entry')
  seen.add(leaf)
  key = name+'/'+leaf
  if key in index:
   raw = b[offset:offset+size].tobytes()
   if hashlib.sha256(raw).hexdigest() != index[key]['sha256']:
    raise ValueError('Unsupported source texture hash: '+key+'; no output written')
   with Image.open(__import__('io').BytesIO(raw)) as image:
    if image.size != (index[key]['width'], index[key]['height']):
     raise ValueError('Unsupported source dimensions: '+key)
   data[key] = raw
 return data

def main():
 import argparse,tempfile,os
 ap=argparse.ArgumentParser(description='Local procedural asset patcher: requires verified original game files; contains no artwork. Never alters inputs.')
 ap.add_argument('--input-dir',type=Path,required=True)
 ap.add_argument('--output-dir',type=Path,required=True)
 ap.add_argument('--tree-geometry',choices=['shell','crossed'],default='shell',help='Experimental fixed cutout alternative; neither mode has native visual acceptance')
 ap.add_argument('--animation-gain',type=float,default=1.0,help='Experimental: multiply spectator sway distance and arm swing angle (1.0 to 4.0, default 1.0 = unchanged); not native-verified')
 ap.add_argument('--all-trees',action='store_true',help='Convert every individual tree texture (adaptive crown/stem). Without it only the 3 reviewed mappings are converted, with their older shell.')
 ap.add_argument('--check-only',action='store_true',help='Verify originals without creating output')
 args=ap.parse_args()
 if not 1.0<=args.animation_gain<=4.0:ap.error("--animation-gain expects 1.0..4.0")
 global ANIM_GAIN;ANIM_GAIN=args.animation_gain
 global root
 root=args.output_dir.resolve();inp=args.input_dir.resolve()
 if not inp.is_dir():ap.error('Input must be an existing directory.')
 if root==inp or inp in root.parents:ap.error('Choose output outside original game input directory.')
 if root.exists() and (not root.is_dir() or any(root.iterdir())):ap.error('Output must be new or empty; will not replace existing files.')
 index=json.loads(Path(__file__).with_name('source-index.json').read_text(encoding='utf-8'))
 index=merge_atlas_index(index,Path(__file__).with_name(ATLAS_INDEX))
 archives=sorted({key.split('/')[0] for key in index});paths={}
 # Do not traverse symlink directories or read linked files outside the owned input.
 for directory,dirs,files in os.walk(inp,followlinks=False):
  dirs[:]=[d for d in dirs if not (Path(directory)/d).is_symlink()]
  for leaf in files:
   p=Path(directory)/leaf
   if leaf.lower() in archives and not p.is_symlink():paths.setdefault(leaf.lower(),[]).append(p)
 for name in archives:
  if len(paths.get(name,[]))!=1:ap.error(f'Need exactly one {name}; found {len(paths.get(name,[]))}')
 data={}
 for i,name in enumerate(archives,1):
  print(f'Reading originals {i}/{len(archives)}: {name}',flush=True)
  data.update(read_archive(paths[name][0],name,index))
 if set(data)!=set(index):raise ValueError('Missing required DDS entries; no output written')
 if args.check_only:
  print(f'Verified {len(data)} source textures. No output written.');return
 # Publish the complete local output only after successful generation.
 root.parent.mkdir(parents=True,exist_ok=True)
 destination=root
 with tempfile.TemporaryDirectory(prefix='.cmr2-patch-',dir=root.parent) as staging:
  root=Path(staging)/'pack';root.mkdir()
  rows=['kind\tsource_archive\tsource_texture\tasset\tframes\tticks'];coverage=[];identities=[];wind_identities=[]
  with tempfile.TemporaryDirectory(prefix='cmr2-source-') as tmp:
   total=len(index)
   for i,(key,rec) in enumerate(index.items(),1):
    archive,leaf=key.split('/');a={**rec,'archive':archive,'texture':leaf};rel=Path(Path(archive).stem)/Path(leaf).stem
    print(f'Converting assets {i}/{total}: {leaf}',flush=True)
    source=Path(tmp)/archive/leaf;source.parent.mkdir(exist_ok=True);source.write_bytes(data[key]);a['path']=str(source)
    if rec.get('category')=='individual-tree' and (((archive,Path(leaf).stem) in TREE_CANDIDATES and (args.tree_geometry=='crossed' or not args.all_trees)) or (args.tree_geometry=='crossed' and (archive,Path(leaf).stem) in CROSSED_CANDIDATES)):
     asset=(crossed_tree if args.tree_geometry=='crossed' else tree)(a,Path('trees')/rel);rows.append('\t'.join(['tree',archive,leaf,asset,'','1']));status='source-fitted-interpolated'
    elif rec.get('category') in ('individual-tree','individual-bush') and args.all_trees:
     # Every individual tree (the reviewed ones too: their lathe-turned shell smeared the leaves): crown/stem split from its own alpha. Sparse crowns use crossed planes, dense ones a silhouette volume.
     with Image.open(a['path']) as image:decoded=image.convert('RGBA')
     asset,status=convert_card(a,Path('trees')/rel,decoded,bush=rec.get('category')=='individual-bush',archive=archive,stem=Path(leaf).stem,crossed=args.tree_geometry=='crossed')
     # Placement (full canvas, alpha box) lets the runtime accept a billboard that crops only empty texels off the card.
     w,h=decoded.size;box=_alpha_box(np.array(decoded.getchannel('A'))>=128,0,0,w,h)
     rows.append('\t'.join(['tree',archive,leaf,asset,placement(w,h,(0,0,w,h),box),'1']))
    elif rec.get('category') in ATLAS_CATEGORIES and args.all_trees:
     with Image.open(a['path']) as image:decoded=image.convert('RGBA')
     statuses=[]
     for k,(canvas,box,crop) in enumerate(atlas_crops(decoded,rec.get('cells'))):
      asset,sub=convert_card(a,Path('trees')/rel/f'tree{k}',crop,bush=rec['category']=='multi-bush-atlas',archive=archive,stem=Path(leaf).stem,crossed=args.tree_geometry=='crossed',trunk=rec['category']=='multi-trunk-atlas')
      rows.append('\t'.join(['tree-atlas',archive,leaf,asset,placement(decoded.width,decoded.height,canvas,box),'1']));statuses.append(sub)
     status='atlas-'+str(len(statuses))+':'+','.join(statuses)
    elif rec.get('category')=='spectator':
     frames=spectator(a,Path('spectators')/rel);raised=spectator_raised(a,Path('spectators')/rel)
     rows.append('\t'.join(['spectator',archive,leaf,frames[0],','.join(frames)+('|'+raised if raised else ''),'6' if len(frames)==4 else '5']))
     status=('articulated-forearm' if len(frames)==4 else 'upper-body-sway')+('-raised' if raised else '')
    else:status='retained-original'
    print(f'Converted {i}/{total}: {leaf} ({status})',flush=True)
    if rec.get('category')=='individual-tree':wind_identities.append('\t'.join([key,str(len(data[key])),rec['sha256']]))
    if status!='retained-original':identities.append('\t'.join([key,str(len(data[key])),rec['sha256']]))
    coverage.append({k:v for k,v in a.items() if k!='path'}|{'status':status})
  (root/'tree-wind-identities.tsv').write_text('\n'.join(wind_identities)+'\n')
  (root/'source-identities.tsv').write_text('\n'.join(identities)+'\n')
  (root/'manifest.tsv').write_text('\n'.join(rows)+'\n',encoding='utf-8')
  (root/'coverage.json').write_text(json.dumps(coverage,indent=2)+'\n',encoding='utf-8')
  if destination.exists():destination.rmdir() # fails if another process populated it
  root.rename(destination)
 root=destination
 print(f'Created {len(rows)-1} sidecar entries in {root}. Originals unchanged.')
if __name__=='__main__':main()
