"""Formed revJ enclosure. Millimetres. STEP/DXF outputs are engineering drafts.
Run in a Python environment with cadquery, shapely, ezdxf and matplotlib.
"""
from pathlib import Path
import json, math, csv, hashlib
import cadquery as cq
from cadquery import Vector as V
import ezdxf
import numpy as np
from shapely.geometry import Polygon
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[2]
P=json.loads((HERE/'design_parameters.json').read_text());OUT=HERE/'draft';OUT.mkdir(exist_ok=True)
source=json.loads((HERE/'source/live-panels.json').read_text())
placements={p['id']:p for p in json.loads((ROOT/'tools/board-explorer/assets/housing-32_16.json').read_text())['plates']}
t=P['thickness_mm'];r=P['inside_bend_radius_mm_provisional'];R=r+t
xmin=P['x_min_mm'];xmax=P['x_max_mm'];yf=P['pcb_y_front_mm'];yb=P['pcb_y_rear_mm'];zb=P['bottom_outside_z_mm'];zt=P['top_outside_z_mm'];g=P['joint_gap_mm']
# World in source viewer = (X, height, PCB-Y). Here = (X, PCB-Y, height).
def world(p,q):
 return tuple(p['origin'][j]+q[0]*p['ux'][j]+q[1]*p['uy'][j]+p['engraveW']*p['uz'][j] for j in (0,2,1))
def cutloop(shape,pts,normal,length=8):
 n=V(*normal)
 # Preserve analytic circular holes, rather than a faceted approximation.
 ax=int(np.argmax(np.abs(normal)));ij=[j for j in range(3) if j!=ax]
 xy=np.array([[p[j] for j in ij] for p in pts]);aa=np.column_stack([2*xy[:,0],2*xy[:,1],np.ones(len(xy))]);q=np.linalg.lstsq(aa,np.sum(xy*xy,axis=1),rcond=None)[0]
 rr=math.sqrt(max(0,q[2]+q[0]**2+q[1]**2));err=np.max(np.abs(np.linalg.norm(xy-q[:2],axis=1)-rr))
 if err<1e-5 and rr>.01:
  center=list(pts[0]);center[ij[0]]=q[0];center[ij[1]]=q[1]
  return shape.cut(cq.Solid.makeCylinder(rr,length,V(*center)-n*(length/2),n))
 vs=[V(*p)-n*(length/2) for p in pts]
 w=cq.Wire.makePolygon(vs+[vs[0]])
 return shape.cut(cq.Solid.extrudeLinear(w,[],n*length))
def cylinder(x,y,z,rad,h):return cq.Solid.makeCylinder(rad,h,V(x,y,z),V(0,0,1))
def box(x0,y0,z0,dx,dy,dz):return cq.Solid.makeBox(dx,dy,dz,V(x0,y0,z0))
def export(shape,path):cq.exporters.export(shape.mirror('XZ'),str(path))
# Upper part: front and rear bends with real circular inside/outside bend surfaces.
a=yf+R;b=yb-R;c=zt-R;lo=zb+t+g;s2=math.sqrt(.5)
w=(cq.Workplane('YZ',origin=(xmin+g,0,0)).moveTo(yf,lo).lineTo(yf,c)
 .threePointArc((a-R*s2,c+R*s2),(a,zt)).lineTo(b,zt)
 .threePointArc((b+R*s2,c+R*s2),(yb,c)).lineTo(yb,lo).lineTo(yb-t,lo).lineTo(yb-t,c)
 .threePointArc((b+r*s2,c+r*s2),(b,zt-t)).lineTo(a,zt-t)
 .threePointArc((a-r*s2,c+r*s2),(yf+t,c)).lineTo(yf+t,lo).close())
upper=w.extrude(xmax-xmin-2*g).val()
# Lower part: left and right wall bends; walls stop short of upper end returns.
cl=xmin+R;cr=xmax-R;cz=zb+R;hi=zt-t-g
w=(cq.Workplane('XZ',origin=(0,yb-t-g,0)).moveTo(xmin,hi).lineTo(xmin,cz)
 .threePointArc((cl-R*s2,cz-R*s2),(cl,zb)).lineTo(cr,zb)
 .threePointArc((cr+R*s2,cz-R*s2),(xmax,cz)).lineTo(xmax,hi).lineTo(xmax-t,hi).lineTo(xmax-t,cz)
 .threePointArc((cr+r*s2,cz-r*s2),(cr,zb+t)).lineTo(cl,zb+t)
 .threePointArc((cl-r*s2,cz-r*s2),(xmin+t,cz)).lineTo(xmin+t,hi).close())
wall_depth=yb-yf-2*(t+g)
lower=w.extrude(wall_depth).val()
# Flat bottom extensions beneath front/rear returns, keeping corner seam clear.
for yy in [yf,yb-t-g]:lower=lower.fuse(box(cl,yy,zb,cr-cl,t+g,t))
# Corner relief under the upper return bends; retain 0.2 mm nominal clearance.
for vv in [yf+t+g,b]:
 lower=lower.cut(box(xmin-1,vv,c-g,xmax-xmin+2,R,5))
# Preserve original live Fusion connector and control loops in assembled coordinates.
features=[]
for ident in ['COMMON_1','32_16_5','32_16_4','32_16_3']:
 p=placements[ident];loops=source[ident]['holes']
 for i,h in enumerate(loops):
  pts=[world(p,q) for q in h];n=tuple(p['uz'][j] for j in (0,2,1))
  # The current revJ S1 STEP handle rises 0.17 mm above the original slot.
  # Increase its height by 0.5 mm on each edge (4.5 -> 5.5 mm).
  corrected=ident=='32_16_4' and i==0
  # The preserved explorer's Neutrik barrels do not quite clear the old diameter-12 apertures.
  jack_corrected=(ident=='32_16_5' and i in (0,1)) or (ident=='32_16_3' and i in (0,1))
  if jack_corrected:
   ax=int(np.argmax(np.abs(n)));ij=[j for j in range(3) if j!=ax];center=np.mean(np.array(pts),axis=0);pts=[]
   for angle in np.linspace(0,2*math.pi,65)[:-1]:
    q=center.copy();q[ij[0]]+=6.5*math.cos(angle);q[ij[1]]+=6.5*math.sin(angle);pts.append(tuple(q))
  if corrected:
   mid=(min(q[2] for q in pts)+max(q[2] for q in pts))/2
   pts=[(x,y,z+(.5 if z>mid else -.5)) for x,y,z in pts]
  if ident=='COMMON_1':upper=cutloop(upper,pts,n)
  elif ident=='32_16_3':upper=cutloop(upper,pts,n)
  else:lower=cutloop(lower,pts,n)
  features.append({'id':ident+'-H'+str(i+1),'source_panel':ident,'points_internal_mm':pts,'operation':'THROUGH CUT','origin':('Fusion jack aperture enlarged diameter 12 to 13 for preserved explorer barrel clearance' if jack_corrected else ('Fusion S1 slot enlarged vertically 0.5 mm per edge for revJ STEP clearance' if corrected else 'live Fusion panel hole'))})
# Project both angled-bezel touch holes vertically onto the new flat control face.
p=placements['COMMON_2']
for i,h in enumerate(source['COMMON_2']['holes']):
 projected=[world(p,q) for q in h]
 x=(min(q[0] for q in projected)+max(q[0] for q in projected))/2;y=(min(q[1] for q in projected)+max(q[1] for q in projected))/2
 radius=(max(q[0] for q in projected)-min(q[0] for q in projected))/2
 pts=[(x+radius*math.cos(a),y+radius*math.sin(a),zt) for a in np.linspace(0,2*math.pi,65)[:-1]]
 upper=cutloop(upper,pts,(0,0,1))
 features.append({'id':'TOUCH-PROJECTED-'+str(i+1),'points_internal_mm':pts,'operation':'THROUGH CUT','origin':'Fusion bezel hole projected to new top height'})
# Matrix sight aperture and external fasteners.
cx,cy=P['matrix_center_pcb_xy_mm'];ow,od=P['matrix_opening_mm'];aw,ad=P['acrylic_size_mm'];at=P['acrylic_thickness_mm']
upper=upper.cut(box(cx-ow/2,cy-od/2,zt-t-1,ow,od,t+2))
acrylic_top=zt-t-P['acrylic_top_clearance_mm'];acrylic_bottom=acrylic_top-at
acrylic=box(cx-aw/2,cy-ad/2,acrylic_bottom,aw,ad,at)
# Purchased window fasteners: outside screw heads, separate nuts below acrylic.
# Fastener meshes are nominal envelopes; purchased threads are not modelled.
window_screws=[];window_nuts=[]
for x,y in P['window_screws_pcb_xy_mm']:
 upper=upper.cut(cylinder(x,y,zt-t-1,P['window_screw_clearance_mm']/2,t+2))
 acrylic=acrylic.cut(cylinder(x,y,acrylic_bottom-1,P['acrylic_screw_clearance_mm']/2,at+2))
 shaft=cylinder(x,y,zt-8,1.25,8)
 head=cylinder(x,y,zt,2.25,1.6)
 screw=shaft.fuse(head).cut(box(x-2.4,y-.35,zt+1.1,4.8,.7,1))
 window_screws.append(screw)
 across_flats=5.0;radius=across_flats/math.sqrt(3)
 ring=[(x+radius*math.cos(i*math.pi/3),y+radius*math.sin(i*math.pi/3)) for i in range(6)]
 nut=cq.Workplane('XY',origin=(0,0,acrylic_bottom-2)).polyline(ring).close().extrude(2).val()
 nut=nut.cut(cylinder(x,y,acrylic_bottom-3,1.25,4));window_nuts.append(nut)
# Touch studs may pass through the concealed acrylic border; owner handles insulation.
p=placements['COMMON_2']
for h in source['COMMON_2']['holes']:
 pts=[world(p,q) for q in h];x=sum(q[0] for q in pts)/len(pts);y=sum(q[1] for q in pts)/len(pts)
 acrylic=acrylic.cut(cylinder(x,y,acrylic_bottom-1,3.0,at+2))
# No PCB standoffs, distance terminals, or PCB mounting holes in the base.
# No window fastener holes run through the base.
parts={'upper-shell':upper,'lower-tray':lower,'acrylic-window':acrylic}
for name,shape in parts.items():
 assert shape.isValid(),name+' invalid BRep'
 export(shape,OUT/(name+'.step'))
assembly=cq.Assembly(name='TOERN_revJ_A02_ENGINEERING_DRAFT')
assembly_parts=list(parts.items())+[(f'window-screw-{i+1}',s) for i,s in enumerate(window_screws)]+[(f'window-nut-{i+1}',s) for i,s in enumerate(window_nuts)]
for name,shape in assembly_parts:
 assembly.add(shape.mirror('XZ'),name=name,color=cq.Color(.65,.67,.7) if 'acrylic' not in name else cq.Color(.08,.08,.09,.65))
assembly.export(str(OUT/'enclosure-formed.step'))
# Cut contours of the flat acrylic part are final nominal geometry for this draft design.
doc=ezdxf.new('R2010');doc.units=4;doc.layers.new('CUT');ms=doc.modelspace()
ms.add_lwpolyline([(cx-aw/2,cy-ad/2),(cx+aw/2,cy-ad/2),(cx+aw/2,cy+ad/2),(cx-aw/2,cy+ad/2)],close=True,dxfattribs={'layer':'CUT'})
for x,y in P['window_screws_pcb_xy_mm']:ms.add_circle((x,y),P['acrylic_screw_clearance_mm']/2,dxfattribs={'layer':'CUT'})
for h in source['COMMON_2']['holes']:
 pts=[world(placements['COMMON_2'],q) for q in h];ms.add_circle((sum(q[0] for q in pts)/len(pts),sum(q[1] for q in pts)/len(pts)),3,dxfattribs={'layer':'CUT'})
doc.saveas(OUT/'acrylic-window-DRAFT.dxf');assert not ezdxf.readfile(OUT/'acrylic-window-DRAFT.dxf').audit().has_errors
# Check shells, acrylic and purchased window fasteners.
check=[]
for name,a,b in [('upper-lower',upper,lower),('upper-acrylic',upper,acrylic),('lower-acrylic',lower,acrylic)]+[(f'nut-{i+1}-acrylic',s,acrylic) for i,s in enumerate(window_nuts)]+[(f'screw-{i+1}-acrylic',s,acrylic) for i,s in enumerate(window_screws)]:
 volume=a.intersect(b).Volume();check.append({'pair':name,'overlap_mm3':volume,'pass':volume<1e-5})
# Source register gives reproducible exact coordinates; no flat metal pattern is released.
(HERE/'draft/source-hole-register.json').write_text(json.dumps(features,indent=2))
audit={'status':P['release_status'],'coordinate_system_STEP':'X=KiCad X, Y=-KiCad Y, Z=height above PCB underside','nominal_outer_mm':[xmax-xmin,yb-yf,zt-zb],'bend_radius_mm_provisional':r,'sheet_thickness_mm':t,'acrylic_top_z_mm':acrylic_top,'acrylic_bottom_z_mm':acrylic_bottom,'revision':P['revision'],'window_fixing':'4 outside screws / 4 underside nuts','pcb_standoffs_added':0,'window_posts_added':0,'base_mounting_holes_added':0,'shell_interferences':check,'source_connector_loops_copied_unchanged':len(features)-7,'four_audio_jack_apertures_diameter_mm':13.0,'S1_slot_height_correction_mm':1.0,'projected_touch_loops':2,'pcb_mount_holes':0,'pending':['Shell-to-tray closure after window-post removal; no closure hardware has been added','PCB mounting to be specified by owner, not added by this design','Fabricator bend radius, material and bend compensation','Real matrix carrier/support and complete module stack confirmation','Confirm parts absent from current KiCad STEP using real hardware','Encoder/header stack and mating plug access','Physical fit prototype before series release']}
(HERE/'draft/validation.json').write_text(json.dumps(audit,indent=2))
print(json.dumps(audit,indent=2))
