"""Update both desktop source sketches, then export the authoritative archive/geometry.
Run once in Fusion's Scripts dialog. A document attribute makes subsequent runs export-only.
"""
import adsk.core, adsk.fusion, importlib.util, json, os, traceback
HERE=os.path.dirname(__file__)
OUT=os.path.dirname(HERE)
HOUSING=os.path.dirname(OUT)
REVISION='desktop_panel_revision_20261201'

def run(context):
 app=adsk.core.Application.get(); ui=app.userInterface
 try:
  module_spec=importlib.util.spec_from_file_location('desktop_export',os.path.join(OUT,'IconScaleUpdate','IconScaleUpdate.py'))
  ex=importlib.util.module_from_spec(module_spec);module_spec.loader.exec_module(ex)
  design=adsk.fusion.Design.cast(app.activeProduct);root=design.rootComponent
  sketches=[s for s in root.sketches if s.name.upper() in ('COMMON','16_16','32_16')]
  assert len(sketches)==3,'Expected desktop source sketches'
  spec=json.load(open(os.path.join(HERE,'outlines.json')))
  def pt(x,y):return adsk.core.Point3D.create(x/10,y/10,0)
  prior=root.attributes.itemByName('TOERN',REVISION)
  audit=json.loads(prior.value) if prior else []
  if not root.attributes.itemByName('TOERN',REVISION):
   assert design.exportManager.execute(design.exportManager.createFusionArchiveExportOptions('/tmp/toern_before_panel_revision.f3d'))
   for sk in sketches:
    if sk.name.upper()=='COMMON':continue
    before=ex.record(sk)
    original_cuts=[c for c in before['curves'] if not c['fixed'] and not c['construction']]
    sk.isComputeDeferred=True
    # Remove PJ1 and move PJ2 above the SD-reader centre.
    old=[]
    for c in sk.sketchCurves:
     if isinstance(c,adsk.fusion.SketchCircle) and not c.isFixed and not c.isConstruction:
      p=c.centerSketchPoint.geometry
      if abs(p.y*10+139.49339267172843)<.001 and abs(c.radius*10-3.15)<.001 and any(abs(p.x*10-x)<.001 for x in (88.94410562615488,100.94410562615488)):old.append(c)
    assert len(old)==2,'Expected two old rear PJ holes'
    for c in old:c.deleteMe()
    sk.sketchCurves.sketchCircles.addByCenterRadius(pt(93.74410562627344,-139.49339267172843),.315)
    for name,region in ex.REGIONS:
     x0,y0,x1,y1=region;curves=[]
     for c in sk.sketchCurves:
      if c.isFixed and not c.isConstruction and all(x0<=x<=x1 and y0<=y<=y1 for x,y in ex.points(c.geometry)):curves.append(c)
     assert curves,'Missing '+name
     box=ex.bounds(curves);cx=(box[0]+box[2])/20;cy=(box[1]+box[3])/20
     gs=[c.geometry.copy() for c in curves]
     for c in curves:c.deleteMe()
     if name in spec['icons']:continue
     def shrink(p):return adsk.core.Point3D.create(cx+(p.x-cx)*.8,cy+(p.y-cy)*.8,p.z)
     for g in gs:
      if isinstance(g,adsk.core.Line3D):c=sk.sketchCurves.sketchLines.addByTwoPoints(shrink(g.startPoint),shrink(g.endPoint))
      elif isinstance(g,adsk.core.Circle3D):c=sk.sketchCurves.sketchCircles.addByCenterRadius(shrink(g.center),g.radius*.8)
      elif isinstance(g,adsk.core.Arc3D):
       ev=g.evaluator;ok,a,b=ev.getParameterExtents();ok,m=ev.getPointAtParameter((a+b)/2)
       c=sk.sketchCurves.sketchArcs.addByThreePoints(shrink(g.startPoint),shrink(m),shrink(g.endPoint))
      else:raise RuntimeError('Unsupported icon '+g.objectType)
      c.isFixed=True
    for name,polys in spec['icons'].items():
     for poly in polys:
      for a,b in zip(poly,poly[1:]+poly[:1]):
       if abs(a[0]-b[0])+abs(a[1]-b[1])<.000001:continue
       c=sk.sketchCurves.sketchLines.addByTwoPoints(pt(*a),pt(*b));c.isFixed=True
    for t in list(sk.sketchTexts):
     if t.text in ('HOST','POWER'):t.deleteMe()
    # The left wall is rotated 180 degrees in the cutting layout.
    for label,x,y,height,flip in [('HOST',35.07466714614424,-100.20,1.7333333333,True),('POWER',48.68466714614424,-100.20,1.7333333333,True),('ON/OFF',263.7,-115.3,1.5,True)]:
     ti=sk.sketchTexts.createInput2(label,height/10)
     ti.fontName='Bebas Neue';ti.textStyle=adsk.fusion.TextStyles.TextStyleBold
     ti.setAsMultiLine(pt(x-6,y-2),pt(x+6,y+2),adsk.core.HorizontalAlignments.CenterHorizontalAlignment,adsk.core.VerticalAlignments.MiddleVerticalAlignment,0)
     ti.isHorizontalFlip=flip;ti.isVerticalFlip=flip
     tx=sk.sketchTexts.add(ti)
     ps=[p for g in tx.asCurves() for p in ex.points(g)]
     bx=(min(p[0] for p in ps)+max(p[0] for p in ps))/2;by=(min(p[1] for p in ps)+max(p[1] for p in ps))/2
     objs=adsk.core.ObjectCollection.create();objs.add(tx)
     mat=adsk.core.Matrix3D.create();mat.translation=adsk.core.Vector3D.create((x-bx)/10,(y-by)/10,0)
     sk.move(objs,mat)
     audit.append({'sketch':sk.name,'text':label,'font':tx.fontName,'style':int(tx.textStyle),'center_mm':[x,y]})
    sk.isComputeDeferred=False
    after=ex.record(sk)
    newcuts=[c for c in after['curves'] if not c['fixed'] and not c['construction']]
    assert len(newcuts)==len(original_cuts)-1,'Unexpected cut count'
   design.computeAll()
   root.attributes.add('TOERN',REVISION,json.dumps(audit))
  if not root.attributes.itemByName('TOERN',REVISION+'_switch_orientation'):
   for sk in sketches:
    if sk.name.upper()=='COMMON':continue
    for tx in sk.sketchTexts:
     if tx.text=='ON/OFF':
      # Both side walls rotate 180 degrees in the assembled enclosure.
      tx.isHorizontalFlip=True;tx.isVerticalFlip=True
      ps=[p for g in tx.asCurves() for p in ex.points(g)]
      bx=(min(p[0] for p in ps)+max(p[0] for p in ps))/2;by=(min(p[1] for p in ps)+max(p[1] for p in ps))/2
      objs=adsk.core.ObjectCollection.create();objs.add(tx)
      mat=adsk.core.Matrix3D.create();mat.translation=adsk.core.Vector3D.create((263.7-bx)/10,(-115.3-by)/10,0)
      sk.move(objs,mat)
   design.computeAll()
   root.attributes.add('TOERN',REVISION+'_switch_orientation','ON/OFF right of S1 when viewed from outside')
  adjustment=REVISION+'_clock_switch_180'
  switch_x=2*275.28918519167-263.7
  if not root.attributes.itemByName('TOERN',adjustment):
   assert design.exportManager.execute(design.exportManager.createFusionArchiveExportOptions('/tmp/toern_before_clock_switch_rotation.f3d'))
   for sk in sketches:
    if sk.name.upper()=='COMMON':continue
    before=ex.record(sk)
    curves=[c for c in sk.sketchCurves if c.isFixed and not c.isConstruction and all(285.8<x<289.4 and -112.7<y<-109.1 for x,y in ex.points(c.geometry))]
    assert curves,'Missing clock outlines'
    sk.isComputeDeferred=True
    rotated_polys=[[[2*287.5860819754017-x,2*(-110.9)-y] for x,y in poly] for poly in spec['icons']['clock']]
    def edge_key(a,b):return tuple(sorted((tuple(round(v,6) for v in a[:2]),tuple(round(v,6) for v in b[:2]))))
    expected=sorted(edge_key(a,b) for poly in rotated_polys for a,b in zip(poly,poly[1:]+poly[:1]))
    actual=sorted(edge_key(ex.pt(c.geometry.startPoint),ex.pt(c.geometry.endPoint)) for c in curves)
    if actual!=expected:
     for c in curves:c.deleteMe()
     # Set an absolute orientation; interrupted exports can safely resume.
     for rotated in rotated_polys:
      for a,b in zip(rotated,rotated[1:]+rotated[:1]):
       c=sk.sketchCurves.sketchLines.addByTwoPoints(pt(*a),pt(*b));c.isFixed=True
    labels=[t for t in sk.sketchTexts if t.text=='ON/OFF'];assert len(labels)==1
    tx=labels[0];tx.isHorizontalFlip=False;tx.isVerticalFlip=False
    ps=[p for g in tx.asCurves() for p in ex.points(g)]
    bx=(min(p[0] for p in ps)+max(p[0] for p in ps))/2;by=(min(p[1] for p in ps)+max(p[1] for p in ps))/2
    objs=adsk.core.ObjectCollection.create();objs.add(tx)
    mat=adsk.core.Matrix3D.create();mat.translation=adsk.core.Vector3D.create((switch_x-bx)/10,(-115.3-by)/10,0)
    sk.move(objs,mat);sk.isComputeDeferred=False
    after=ex.record(sk)
    with open('/tmp/toern_rotation_geometry_'+sk.name+'.json','w') as f:json.dump({'before':before,'after':after},f)
    def same(a,b):
     if isinstance(a,(float,int)) and not isinstance(a,bool) and isinstance(b,(float,int)):return abs(a-b)<.00001
     if isinstance(a,dict):return a.keys()==b.keys() and all(same(a[k],b[k]) for k in a)
     if isinstance(a,list):return len(a)==len(b) and all(same(x,y) for x,y in zip(a,b))
     return a==b
    assert same([c for c in before['curves'] if not c['fixed'] and not c['construction']],[c for c in after['curves'] if not c['fixed'] and not c['construction']]),'Cut geometry changed'
    assert [t for t in before['texts'] if t['text']!='ON/OFF']==[t for t in after['texts'] if t['text']!='ON/OFF'],'Other labels changed'
   design.computeAll()
   root.attributes.add('TOERN',adjustment,'CLOCK rotated 180 degrees; ON/OFF moved across S1 and rotated 180 degrees')
  result={'document':app.activeDocument.name,'sketches':[ex.record(s) for s in sketches]}
  with open(os.path.join(OUT,'fusion_geometry.json'),'w') as f:json.dump(result,f,indent=2)
  assert design.exportManager.execute(design.exportManager.createFusionArchiveExportOptions(os.path.join(HOUSING,'toern_final_v3_modular.f3d')))
  for item in audit:
   if item['text']=='ON/OFF':item['center_mm']=[switch_x,-115.3]
  with open(os.path.join(HERE,'validation.json'),'w') as f:json.dump({'revision':REVISION,'clock_rotation_deg':180,'icon_scale':.8,'new_icon_height_mm':spec['height_mm'],'labels':audit,'switch_label':{'font':'Bebas Neue','bold':True,'center_mm':[switch_x,-115.3],'rotation_deg':0,'moved_across_s1':True}},f,indent=2)
  with open('/tmp/toern_panel_revision_status.txt','w') as f:f.write('OK')
  ui.messageBox('Updated both desktop panels: PJ1 removed, PJ2 above SD reader; reference icons, SUN, CLOCK and labels updated. Archive and geometry exported.')
 except:
  try:
   for sk in sketches:sk.isComputeDeferred=False
  except:pass
  with open('/tmp/toern_panel_revision_status.txt','w') as f:f.write(traceback.format_exc())
  ui.messageBox(traceback.format_exc())
