from pathlib import Path
import json,csv,math
import numpy as np
import ezdxf
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle,Circle
H=Path(__file__).resolve().parent;D=H/'draft';p=json.loads((H/'design_parameters.json').read_text());features=json.loads((D/'source-hole-register.json').read_text())
doc=ezdxf.new('R2010');doc.units=4
for n,c in [('FORMED_OUTLINE',7),('HOLES',3),('DIMENSIONS',2),('NOTES_DO_NOT_CUT',1)]:doc.layers.new(n,dxfattribs={'color':c})
ms=doc.modelspace()
def text(s,x,y,h=2.5):ms.add_text(s,dxfattribs={'height':h,'layer':'NOTES_DO_NOT_CUT'}).set_placement((x,y))
def loop(xy,layer='FORMED_OUTLINE'):ms.add_lwpolyline(xy,close=True,dxfattribs={'layer':layer})
def rect(x,y,w,h):loop([(x,y),(x+w,y),(x+w,y+h),(x,y+h)])
def dim(a,b,base,angle=0):
 dd=ms.add_linear_dim(base=base,p1=a,p2=b,angle=angle,dimstyle='EZDXF',override={'dimtxt':2.5,'dimasz':1.5,'dimdec':3},dxfattribs={'layer':'DIMENSIONS'});dd.render()
def circle(x,y,r):ms.add_circle((x,y),r,dxfattribs={'layer':'HOLES'})
# First-angle placement is explicitly avoided: each view has a labelled independent datum.
text('TOERN revJ A02 | FORMED REFERENCE DRAWINGS | ENGINEERING DRAFT',0,295,4)
text('NOT A FLAT PATTERN — DO NOT USE THESE VIEWS AS LASER CUT CONTOURS',0,287,3)
text('Units mm. Nominal geometry. Sheet 1.5; inside bends R1.5 PROVISIONAL. Supplier must agree bend compensation.',0,280)
# Top-view coordinates: drawing x = KiCad X - 28, drawing y = 99.56 - KiCad Y.
top=lambda q:(q[0]-28+10,99.56-q[1]+70)
rect(10,70,166,182);text('TOP — outer envelope; X=KiCad X, Y=-KiCad Y',10,262)
for f in features:
 if f['source_panel'] if 'source_panel' in f else False:
  if f['source_panel']!='COMMON_1':continue
 elif not f['id'].startswith('TOUCH-PROJECTED'):continue
 loop([top(q) for q in f['points_internal_mm']],'HOLES')
cx,cy=p['matrix_center_pcb_xy_mm'];ow,od=p['matrix_opening_mm'];x0,y0=top((cx-ow/2,cy+od/2));rect(x0,y0,ow,od)
for xy in p['window_screws_pcb_xy_mm']:
 x,y=top(xy);circle(x,y,1.35)
dim((10,70),(176,70),(10,60));dim((176,70),(176,252),(184,70),90)
text('Sight aperture 160 x 80.6; 4 x diameter 2.7 through; M2.5 screws / nuts below acrylic',10,55)
# Plain bottom: no PCB or through-body window mounting holes.
rect(220,70,166,182);text('BOTTOM — plain base; owner handles PCB mounting',220,262)
text('No added PCB standoffs, mounting holes or through-body posts',220,55)
# Back and side views with preserved source connector positions.
views=[('32_16_3','REAR — audio / SD',10,15,lambda q:(q[0]-28,q[2]+4.5),166),('32_16_5','LEFT — audio / dual USB-C',10,-45,lambda q:(q[1]+82.44,q[2]+4.5),182),('32_16_4','RIGHT — MIDI / sync / switch',220,-45,lambda q:(99.56-q[1],q[2]+4.5),182)]
for ident,title,x,y,fn,width in views:
 rect(x,y,width,29.975);text(title,x,y+34)
 for f in features:
  if f.get('source_panel')==ident:loop([(x+fn(q)[0],y+fn(q)[1]) for q in f['points_internal_mm']],'HOLES')
 dim((x,y),(x+width,y),(x,y-8));dim((x+width,y),(x+width,y+29.975),(x+width+7,y),90)
text('CORNER RELIEFS AND BEND SURFACES: use formed STEP model. All original connector apertures copied from live Fusion.',0,-70)
text('MATERIAL / FINISH: EN AW-5754 H111 proposed; satin natural anodising. Deburr all edges. Cosmetic surfaces to be agreed.',0,-78)
text('WINDOW: 4 x M2.5 x 8 screws inserted from outside/top; 4 x separate M2.5 hex nuts below the acrylic.',0,-86)
text('Acrylic 162.4 x 102.4 x 3.2; 4 x diameter 3.0 screw holes; 2 x diameter 6 touch-stud relief. Acrylic sits beneath the metal frame.',0,-94)
text('PENDING: shell closure, owner PCB mounting, matrix/encoder stack, plug access, prototype and fabricator DFM.',0,-102)
file=D/'formed-drawings-NOT-A-CUT-FILE.dxf';doc.saveas(file);assert not ezdxf.readfile(file).audit().has_errors
# Portable preview of the same view data.
fig,axs=plt.subplots(2,2,figsize=(14,11),gridspec_kw={'height_ratios':[2.6,1]});fig.patch.set_facecolor('#f6f5f1')
for ax in axs.flat:ax.set_aspect('equal');ax.set_facecolor('#f6f5f1');ax.tick_params(labelsize=8);ax.grid(alpha=.12)
ax=axs[0,0];ax.add_patch(Rectangle((28,-82.44),166,182,fill=False,lw=1.5));ax.add_patch(Rectangle((cx-ow/2,cy-od/2),ow,od,facecolor='#242a30',edgecolor='black'))
for f in features:
 if f.get('source_panel')=='COMMON_1' or f['id'].startswith('TOUCH-PROJECTED'):
  a=np.array(f['points_internal_mm']);ax.plot(a[:,0],a[:,1],color='#42526a',lw=.8)
for x,y in p['window_screws_pcb_xy_mm']:ax.add_patch(Circle((x,y),1.35,fill=False,color='#c26934'))
ax.set_xlim(20,202);ax.set_ylim(-90,108);ax.invert_yaxis();ax.set_title('TOP | 166 x 182 mm | metal frame + recessed acrylic',loc='left',fontsize=11)
ax.set_xlabel('KiCad X [mm]');ax.set_ylabel('KiCad Y [mm]')
ax=axs[0,1];ax.add_patch(Rectangle((28,-82.44),166,182,fill=False,lw=1.5))
ax.set_xlim(20,202);ax.set_ylim(-90,108);ax.invert_yaxis();ax.set_title('BOTTOM | plain base; no added PCB mounting hardware',loc='left',fontsize=11);ax.set_xlabel('KiCad X [mm]')
for ax,(ident,title,x,y,fn,width) in zip(axs[1,:],views[1:]):
 ax.add_patch(Rectangle((0,0),width,29.975,fill=False,lw=1.5))
 for f in features:
  if f.get('source_panel')==ident:
   a=np.array([fn(q) for q in f['points_internal_mm']]);ax.plot(a[:,0],a[:,1],color='#42526a',lw=.8)
 ax.set_xlim(-4,width+4);ax.set_ylim(-4,34);ax.set_title(title+' | source layout; clearance corrections applied',loc='left',fontsize=11);ax.set_xlabel('Length [mm]');ax.set_ylabel('Height [mm]')
fig.suptitle('TOERN revJ A02 — FORMED ENCLOSURE / ENGINEERING DRAFT',fontsize=17,x=.05,ha='left');fig.text(.05,.025,'1.5 mm aluminium; R1.5 bends provisional. Not a laser-cut pattern. See STEP and validation reports. All dimensions in mm.',fontsize=10)
fig.tight_layout(rect=(.03,.06,.98,.95));fig.savefig(D/'formed-drawings.png',dpi=180);fig.savefig(D/'formed-drawings.svg');plt.close(fig)
print('Verified dimensioned formed-view DXF; wrote SVG and PNG previews.')
