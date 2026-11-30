import adsk.core, adsk.fusion, json, traceback, os, math
HOUSING='/Users/jank/git/toern/hardware/housing'
OUT=os.path.join(HOUSING,'exports')
def pt(p): return [p.x*10,p.y*10,p.z*10]
def geom(g):
    t=g.objectType.split('::')[-1]
    d={'type':t}
    if t=='Line3D': d.update(start=pt(g.startPoint),end=pt(g.endPoint))
    elif t=='Circle3D': d.update(center=pt(g.center),radius=g.radius*10,normal=[g.normal.x,g.normal.y,g.normal.z])
    elif t=='Arc3D':
        d.update(center=pt(g.center),radius=g.radius*10,start=pt(g.startPoint),end=pt(g.endPoint),normal=[g.normal.x,g.normal.y,g.normal.z])
        ev=g.evaluator; ok,a,b=ev.getParameterExtents(); ok,mid=ev.getPointAtParameter((a+b)/2); d['mid']=pt(mid)
    else:
        ev=g.evaluator; ok,a,b=ev.getParameterExtents(); ok,pts=ev.getStrokes(a,b,0.0001)
        if not ok: raise RuntimeError('Curve sampling failed')
        d['points']=[pt(p) for p in pts]
    return d

# Fixed engraving outlines only; labels, logo, holes and plate contours are excluded.
REGIONS=[('headphones',(5,-98,16,-88)),('audio-out',(70,-98,79,-89)),
 ('microphone',(120,-135,126,-127)),('audio-in',(142,-135,150,-127)),
 ('lightning',(259,-131,266,-122)),('down-left',(277,-123,286,-116)),
 ('up-left',(289,-123,298,-116)),('down-right',(303,-115,313,-107)),
 ('up-right',(316,-115,326,-107))]
def points(g):
 ev=g.evaluator;ok,a,b=ev.getParameterExtents();ok,ps=ev.getStrokes(a,b,0.000001)
 if not ok: raise RuntimeError('Could not measure icon')
 return [(p.x*10,p.y*10) for p in ps]
def bounds(cs):
 ps=[p for c in cs for p in points(c.geometry)]
 return [min(p[0] for p in ps),min(p[1] for p in ps),max(p[0] for p in ps),max(p[1] for p in ps)]
def record(sk):
 rec={'name':sk.name,'curves':[],'texts':[]}
 for c in sk.sketchCurves:
  d=geom(c.geometry);d.update(fixed=c.isFixed,construction=c.isConstruction);rec['curves'].append(d)
 for tx in sk.sketchTexts:rec['texts'].append({'text':tx.text,'curves':[geom(g) for g in tx.asCurves()]})
 return rec
def run(context):
 app=adsk.core.Application.get();ui=app.userInterface
 try:
  design=adsk.fusion.Design.cast(app.activeProduct);root=design.rootComponent
  sketches=[sk for sk in root.sketches if sk.name.upper() in ('COMMON','16_16','32_16')]
  if {sk.name.upper() for sk in sketches}!={'COMMON','16_16','32_16'}:raise RuntimeError('Expected desktop source sketches absent')
  manager=design.exportManager
  backup='/tmp/toern_before_icon_scale.f3d'
  if not root.attributes.itemByName('TOERN','desktop_icons_scale_080'):
   if not manager.execute(manager.createFusionArchiveExportOptions(backup)):raise RuntimeError('Backup failed')
   before=[record(sk) for sk in sketches];audit=[]
   for sk in sketches:
    if sk.name.upper()=='COMMON':continue
    for name,region in REGIONS:
     x0,y0,x1,y1=region;curves=[]
     for c in sk.sketchCurves:
      if not c.isFixed or c.isConstruction:continue
      ps=points(c.geometry)
      if all(x0<=x<=x1 and y0<=y<=y1 for x,y in ps):curves.append(c)
     if not curves:raise RuntimeError(sk.name+': missing '+name)
     box=bounds(curves);cx=(box[0]+box[2])/20;cy=(box[1]+box[3])/20
     def shrink(p):return adsk.core.Point3D.create(cx+(p.x-cx)*.8,cy+(p.y-cy)*.8,p.z)
     replacements=[]
     # Store independent geometry before removing connected sketch entities.
     gs=[c.geometry.copy() for c in curves]
     for c in curves:c.deleteMe()
     for g in gs:
      if isinstance(g,adsk.core.Line3D):
       c=sk.sketchCurves.sketchLines.addByTwoPoints(shrink(g.startPoint),shrink(g.endPoint))
      elif isinstance(g,adsk.core.Arc3D):
       ev=g.evaluator;ok,a,b=ev.getParameterExtents();ok,mid=ev.getPointAtParameter((a+b)/2)
       c=sk.sketchCurves.sketchArcs.addByThreePoints(shrink(g.startPoint),shrink(mid),shrink(g.endPoint))
      elif isinstance(g,adsk.core.Circle3D):
       c=sk.sketchCurves.sketchCircles.addByCenterRadius(shrink(g.center),g.radius*.8)
      else:raise RuntimeError('Unsupported icon geometry '+g.objectType)
      c.isFixed=True;replacements.append(c)
     afterbox=bounds(replacements)
     for axis in (0,1):
      assert abs((afterbox[axis+2]-afterbox[axis])/(box[axis+2]-box[axis])-.8)<.001
      assert abs((afterbox[axis+2]+afterbox[axis])-(box[axis+2]+box[axis]))<.002
     audit.append({'sketch':sk.name,'icon':name,'curve_count':len(gs),'before_mm':box,'after_mm':afterbox})
   design.computeAll()
   after=[record(sk) for sk in sketches]
   for a,b in zip(before,after):
    assert a['texts']==b['texts'],'Text changed'
    assert [c for c in a['curves'] if not c['fixed'] or c['construction']]==[c for c in b['curves'] if not c['fixed'] or c['construction']],'Cut geometry changed'
    assert len(a['curves'])==len(b['curves']),'Curve count changed'
   root.attributes.add('TOERN','desktop_icons_scale_080',json.dumps(audit))
   with open(os.path.join(OUT,'icon-scale-validation.json'),'w') as f:json.dump({'document':app.activeDocument.name,'factor':.8,'cut_geometry_preserved':True,'text_preserved':True,'icons':audit},f,indent=2)
  result={'document':app.activeDocument.name,'sketches':[record(sk) for sk in sketches]}
  with open(os.path.join(OUT,'fusion_geometry.json'),'w') as f:json.dump(result,f,indent=2)
  if not manager.execute(manager.createFusionArchiveExportOptions(os.path.join(HOUSING,'toern_final_v3_modular.f3d'))):raise RuntimeError('Archive export failed')
  with open(os.path.join(OUT,'icon-scale-status.txt'),'w') as f:f.write('OK: 18 desktop icons scaled to 80%; centres, cut geometry and text preserved; Fusion archive and geometry exported.')
  ui.messageBox('Desktop icons resized to 80% about their centres in 16_16 and 32_16. Fusion archive and geometry exported. All cut geometry and text preserved.')
 except:
  with open(os.path.join(OUT,'icon-scale-status.txt'),'w') as f:f.write(traceback.format_exc())
  ui.messageBox(traceback.format_exc())
