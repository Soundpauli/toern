"""Direction-independent curve keys for retaining unchanged Fusion entities."""
import json,math

def curve_key(g):
 def p(p):return tuple(round(x,5) for x in p[:2])
 t=g['type']
 if t=='Line3D':return (t,tuple(sorted((p(g['start']),p(g['end'])))))
 if t=='Circle3D':return(t,p(g['center']),round(g['radius'],5))
 if t=='Arc3D':
  a,b,c=g['start'],g['mid'],g['end']
  if 'center' in g:cx,cy=g['center'][:2];r=g['radius']
  else:
   ax,ay=a[:2];bx,by=b[:2];ex,ey=c[:2]
   aa=ax*ax+ay*ay;bb=bx*bx+by*by;cc=ex*ex+ey*ey
   d=2*(ax*(by-ey)+bx*(ey-ay)+ex*(ay-by))
   cx=(aa*(by-ey)+bb*(ey-ay)+cc*(ay-by))/d
   cy=(aa*(ex-bx)+bb*(ax-ex)+cc*(bx-ax))/d
   r=math.hypot(ax-cx,ay-cy)
  ends=tuple(sorted((p(a),p(c))));u,v=ends
  side=(v[0]-u[0])*(b[1]-u[1])-(v[1]-u[1])*(b[0]-u[0])
  return(t,ends,round(cx,3),round(cy,3),round(r,3),side>0)
 return(t,json.dumps(g,sort_keys=True))
