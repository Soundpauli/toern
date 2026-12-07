"""Apply the approved cable slits to both native desktop SD-slot walls."""
import adsk.core, adsk.fusion, importlib.util, json, os, traceback
HERE=os.path.dirname(__file__)
HOUSING=os.path.dirname(os.path.dirname(HERE))
OUT=os.path.dirname(HERE)
REVISION='sd_wall_cable_slits_34p8_38p8_42p8_round8_20261207'
def run(context):
 app=adsk.core.Application.get();ui=app.userInterface
 try:
  module_spec=importlib.util.spec_from_file_location('desktop_export',os.path.join(OUT,'IconScaleUpdate','IconScaleUpdate.py'))
  exporter=importlib.util.module_from_spec(module_spec);module_spec.loader.exec_module(exporter)
  design=adsk.fusion.Design.cast(app.activeProduct);root=design.rootComponent
  assert app.activeDocument.name.startswith('toern_final_v3_v118'),'Wrong housing document'
  plan=json.load(open(os.path.join(HERE,'plan.json')))
  sketches={s.name:s for s in root.sketches if s.name.upper() in ('COMMON','16_16','32_16')}
  assert len(sketches)==3
  if not root.attributes.itemByName('TOERN',REVISION):
   assert design.exportManager.execute(design.exportManager.createFusionArchiveExportOptions('/tmp/toern_before_cable_slit_reposition.f3d'))
   before={name:exporter.record(sk) for name,sk in sketches.items()}
   # Read each sketch once, then resolve original curves by geometry.
   def geometrykey(g):
    fields={'Line3D':('start','end'),'Arc3D':('center','radius','start','end')}[g['type']]
    def rounded(v):return tuple(round(x,4) for x in v) if isinstance(v,list) else round(v,4)
    if g['type']=='Line3D':return (g['type'],)+tuple(sorted((rounded(g['start']),rounded(g['end']))))
    return (g['type'],)+tuple(rounded(g[k]) for k in fields)
   resolved=[]
   for item in plan['sketches']:
    sk=sketches[item['name']];lookup={}
    for i in range(sk.sketchCurves.count):
     c=sk.sketchCurves.item(i)
     if isinstance(c,(adsk.fusion.SketchLine,adsk.fusion.SketchArc)) and not c.isFixed and not c.isConstruction:
      lookup.setdefault(geometrykey(exporter.geom(c.geometry)),[]).append(c)
    entities=[]
    for old in item['remove']:
     matches=lookup.get(geometrykey(old),[])
     assert len(matches)==1,'Expected one source curve'
     entities.append(matches[0])
    resolved.append((item,sk,entities))
   for item,sk,entities in resolved:
    sk.isComputeDeferred=True
    for c in entities:c.deleteMe()
    for a,b in item['add_lines']:
     sk.sketchCurves.sketchLines.addByTwoPoints(adsk.core.Point3D.create(a[0]/10,a[1]/10,0),adsk.core.Point3D.create(b[0]/10,b[1]/10,0))
    for arc in item['add_arcs']:
     def point(a):return adsk.core.Point3D.create(a[0]/10,a[1]/10,0)
     sk.sketchCurves.sketchArcs.addByThreePoints(point(arc['start']),point(arc['mid']),point(arc['end']))
   for item,sk,entities in resolved:sk.isComputeDeferred=False
   design.computeAll()
   after={name:exporter.record(sk) for name,sk in sketches.items()}
   assert before['COMMON']==after['COMMON'],'Shared panels changed'
   for name in ('16_16','32_16'):
    assert before[name]['texts']==after[name]['texts'],'Text changed'
    assert [c for c in before[name]['curves'] if c['fixed'] or c['construction']]==[c for c in after[name]['curves'] if c['fixed'] or c['construction']],'Engraving changed'
   root.attributes.add('TOERN',REVISION,json.dumps({k:v for k,v in plan.items() if k!='sketches'}))
  result={'document':app.activeDocument.name,'sketches':[exporter.record(s) for s in sketches.values()]}
  with open(os.path.join(OUT,'fusion_geometry.json'),'w') as f:json.dump(result,f,indent=2)
  assert design.exportManager.execute(design.exportManager.createFusionArchiveExportOptions(os.path.join(HOUSING,'toern_final_v3_modular.f3d')))
  with open(os.path.join(HERE,'status.txt'),'w') as f:f.write('OK: Three 1.7 mm cable slits at 34.8/38.8/42.8 mm, 8 mm below recessed top edge, in both desktop variants; native source and archive exported.')
  ui.messageBox('Added three 1.7 mm cable slits to each SD-slot wall at 34.8, 38.8 and 42.8 mm from outside-view left. Slits end 8 mm below the recessed top edge. Archive and geometry exported.')
 except:
  with open(os.path.join(HERE,'status.txt'),'w') as f:f.write(traceback.format_exc())
  ui.messageBox(traceback.format_exc())
