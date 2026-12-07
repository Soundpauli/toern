"""Render the four affected panels in their assembled outside-view orientations."""
from pathlib import Path
import json,sys,importlib.util
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from shapely.geometry import LineString,Polygon
from shapely.ops import polygonize,unary_union
HERE=Path(__file__).resolve().parent;ROOT=HERE.parents[3];LEGACY=HERE.parent/'HoleOutlines'
sys.path.insert(0,str(HERE.parent));import nest_plate as n
sp=importlib.util.spec_from_file_location('housing',ROOT/'tools/board-explorer/build-housing.py');m=importlib.util.module_from_spec(sp);sp.loader.exec_module(m)
sp=importlib.util.spec_from_file_location('top',LEGACY/'add-top-icons.py');top=importlib.util.module_from_spec(sp);sp.loader.exec_module(top)
def main(prepared=False):
 source=json.load(open(HERE.parents[1]/'32_16/maritime/source/fusion_geometry.json' if prepared else HERE.parent/'fusion_geometry.json'))
 plans=json.load(open(HERE/'outlines.json'))
 sketches={s['name']:s for s in source['sketches']}
 if prepared:
  for p in plans['sketches']:
   s=sketches[p['name']];s['curves']=[c for c in s['curves'] if not c['fixed'] or c['construction']]+[top.full_curve(c) if len(c.get('start',c.get('center',[])))==2 else c for c in p['fixed_reference']+p['outline_curves']];s['texts']=p['text_reference']
 panels={}
 for name,s in sketches.items():
  cuts=[c for c in s['curves'] if not c['fixed'] and not c['construction']]
  pieces=list(polygonize(unary_union([n.line(c) for c in cuts])));shells=[Polygon(p.exterior) for p in pieces]
  outer=sorted([p for p in shells if not any(q.area>p.area+.01 and q.buffer(.001).covers(p) for q in shells)],key=lambda p:(p.bounds[1],p.bounds[0]))
  engr=[c for c in s['curves'] if c['fixed'] and not c['construction']]+[c for t in s['texts'] for c in t['curves']]
  for i,p in enumerate(outer,1):panels[f'{name}_{i}']=(p,[c for c in cuts if p.buffer(.001).covers(n.line(c))],[c for c in engr if p.buffer(.001).covers(n.line(c))])
 fig,axs=plt.subplots(4,1,figsize=(14,11),gridspec_kw={'height_ratios':[3,1,1.3,1.3]},layout='constrained')
 settings=[('COMMON_1','Encoder deck · encoders undecorated · Touch 4: heart at 9 o’clock / Touch 5: fn at 3 o’clock','top'),('COMMON_2','Touch 1: menu at 9 o’clock · Touch 2: eye at 3 o’clock','bezel'),('32_16_3','SD wall · Touch 3: REC','rear'),('32_16_4','Clock icon · ON/OFF below switch','right')]
 for ax,(name,title,frame) in zip(axs,settings):
  p,cuts,engr=panels[name]
  def convert(ps):return [(-y,x) for x,y in ps] if frame=='top' else ([(x,-y) for x,y in ps] if frame=='bezel' else ([(-x,-y) for x,y in ps] if frame=='right' else ps))
  ps=convert(list(p.exterior.coords));ax.fill(*zip(*ps),color='#f4f1e9')
  for curves,color,lw in [(cuts,'#646b70',.7),(engr,'#19755f',.75)]:
   for c in curves:
    ps=convert(n.points(c));ax.plot(*zip(*ps),color=color,lw=lw)
  ax.set_title(title,fontsize=11);ax.set_aspect('equal');ax.axis('off');ax.margins(.03)
 fig.suptitle('TŒRN · default functional artwork · touch-symbol circles retained',fontsize=15)
 path=HERE/('prepared-preview.png' if prepared else 'preview.png');fig.savefig(path,dpi=180);print(path)
if __name__=='__main__':main('--prepared' in sys.argv)
