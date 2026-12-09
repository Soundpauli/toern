"""Sync modular manufacturing sketches and native reference assembly to current inside geometry."""
import json,math,time,traceback
from pathlib import Path
import adsk.core,adsk.fusion

HERE=Path(__file__).parent
HOUSING=HERE.parents[1]

def run(context):
 app=adsk.core.Application.get();ui=app.userInterface
 report={'started':time.strftime('%Y-%m-%d %H:%M:%S'),'phases':[]}
 def progress(message):
  report['phases'].append(message);(HERE/'progress.json').write_text(json.dumps(report,indent=2));adsk.doEvents()
 try:
  source=json.loads((HERE/'input.json').read_text());spec=source['spec']
  design=adsk.fusion.Design.cast(app.activeProduct);root=design.rootComponent
  assert design and app.activeDocument.name.startswith('toern_final_v3_v118'), 'Activate the housing document'
  assert int(design.designType)==0, 'This updater is for the existing direct-model housing'
  export=design.exportManager
  backup=Path('/tmp/toern-before-full-modular-sync-20261209.f3d')
  if not backup.exists():assert export.execute(export.createFusionArchiveExportOptions(str(backup)))
  progress('Backed up the complete active housing document')
  pt=lambda x,y,z=0:adsk.core.Point3D.create(x/10,y/10,z/10)
  vec=lambda x,y,z=0:adsk.core.Vector3D.create(x/10,y/10,z/10)
  def collection(items):
   c=adsk.core.ObjectCollection.create()
   for item in items:c.add(item)
   return c
  def imported(component,filename,layers,name,offset=(0,0)):
   options=app.importManager.createDXF2DImportOptions(str(filename),component.xYConstructionPlane)
   options.layers=layers;options.isSingleSketchResult=True;options.isViewFit=False
   result=app.importManager.importToTarget2(options,component)
   assert result and result.count==1,(name,'DXF import failed')
   sketch=adsk.fusion.Sketch.cast(result.item(0));assert sketch
   sketch.name=name
   if offset!=(0,0):
    entities=collection(list(sketch.sketchCurves));tr=adsk.core.Matrix3D.create();tr.translation=vec(*offset)
    for c in sketch.sketchCurves:c.isFixed=False
    assert sketch.move(entities,tr)
   sketch.arePointsShown=False;sketch.areConstraintsShown=False;sketch.areDimensionsShown=False
   return sketch
  def component(parent,name,x=0,y=0,z=0):
   tr=adsk.core.Matrix3D.create();tr.translation=vec(x,y,z)
   occ=parent.occurrences.addNewComponent(tr);occ.component.name=name;return occ
  black=design.appearances.itemByName('Opaque(21,22,24)')
  light=design.appearances.itemByName('Opaque(210,209,199)')
  metal=design.appearances.itemByName('Stahl - satiniert')
  brass=design.appearances.itemByName('Opaque(219,188,126)')
  assert black and light and metal
  def extrude(co,profile,depth,name,appearance=None,operation=None):
   op=operation if operation is not None else adsk.fusion.FeatureOperations.NewBodyFeatureOperation
   before={b.entityToken for b in co.bRepBodies}
   f=co.features.extrudeFeatures.addSimple(profile,adsk.core.ValueInput.createByReal(depth/10),op)
   # Direct component bodies avoid Fusion's expensive feature-face reverse lookup.
   for body in co.bRepBodies:
    if body.entityToken in before:continue
    body.name=name;body.opacity=1
    if appearance:body.appearance=appearance
   return f
  def planeSketch(co,name,z=0):
   plane=co.xYConstructionPlane
   if abs(z)>1e-9:
    inp=co.constructionPlanes.createInput();inp.setByOffset(plane,adsk.core.ValueInput.createByReal(z/10));plane=co.constructionPlanes.add(inp);plane.isLightBulbOn=False
   sk=co.sketches.add(plane);sk.name=name;return sk
  def ring(co,name,x,y,z,outer,inner,height,appearance):
   sk=planeSketch(co,name+'_profile',z)
   sk.sketchCurves.sketchCircles.addByCenterRadius(pt(x,y),outer/10)
   if inner:sk.sketchCurves.sketchCircles.addByCenterRadius(pt(x,y),inner/10)
   profile=max(list(sk.profiles),key=lambda p:p.areaProperties(adsk.fusion.CalculationAccuracy.HighCalculationAccuracy).area)
   f=extrude(co,profile,height,name,appearance);sk.isVisible=False;return f
  def box(co,name,x,y,z,w,h,depth,appearance):
   sk=planeSketch(co,name+'_profile',z);sk.sketchCurves.sketchLines.addTwoPointRectangle(pt(x-w/2,y-h/2),pt(x+w/2,y+h/2))
   f=extrude(co,sk.profiles.item(0),depth,name,appearance);sk.isVisible=False;return f
  def polygon(sk,points):
   pts=list(points)
   if pts[0]==pts[-1]:pts=pts[:-1]
   for a,b in zip(pts,pts[1:]+pts[:1]):
    if math.hypot(a[0]-b[0],a[1]-b[1])>1e-6:sk.sketchCurves.sketchLines.addByTwoPoints(pt(*a),pt(*b))
  def rounded(sk,x,y,w,h,r):
   # Counter-clockwise outline with four true native arcs.
   a=x-w/2;b=x+w/2;c=y-h/2;d=y+h/2
   for p,q in [((a+r,c),(b-r,c)),((b,c+r),(b,d-r)),((b-r,d),(a+r,d)),((a,d-r),(a,c+r))]:sk.sketchCurves.sketchLines.addByTwoPoints(pt(*p),pt(*q))
   for cx,cy,sx,sy in [(b-r,c+r,b-r,c),(b-r,d-r,b,d-r),(a+r,d-r,a+r,d),(a+r,c+r,a,c+r)]:sk.sketchCurves.sketchArcs.addByCenterStartSweep(pt(cx,cy),pt(sx,sy),math.pi/2)
  def prismRounded(co,name,x,y,z,w,h,r,depth,appearance,inner=None):
   sk=planeSketch(co,name+'_profile',z);rounded(sk,x,y,w,h,r)
   if inner:rounded(sk,x,y,*inner)
   f=extrude(co,max(list(sk.profiles),key=lambda p:p.areaProperties(adsk.fusion.CalculationAccuracy.HighCalculationAccuracy).area),depth,name,appearance);sk.isVisible=False;return f
  existing=next((o for o in root.occurrences if o.component.name=='MODULAR_CURRENT_20261209'),None)
  resume=existing and any(o.component.name=='CURRENT_REVJ_PCB_REFERENCE' for o in existing.component.occurrences)
  if resume:
   stack=existing;selected=[None]*len(source['baseEngraving'])
   progress('Resumed completed native panel, engraving, stack and connector references')
  else:
   # Build a complete new reference stack before hiding any existing model.
   for occ in list(root.occurrences):
    if occ.component.name=='MODULAR_CURRENT_20261209':occ.deleteMe()
   stack=component(root,'MODULAR_CURRENT_20261209')
   base=component(stack.component,'MODULAR_BASE_182_5x128_5x2').component
   cut=imported(base,HOUSING/'modular/modular.dxf',['SCHNITT'],'CURRENT_BASE_CUTS')
   profile=max(list(cut.profiles),key=lambda p:p.areaProperties(adsk.fusion.CalculationAccuracy.HighCalculationAccuracy).area)
   assert profile.profileLoops.count==source['checks']['modular']['holes']+1,(profile.profileLoops.count,'base loops')
   assert abs(profile.areaProperties(adsk.fusion.CalculationAccuracy.HighCalculationAccuracy).area*100-source['checks']['modular']['area_mm2'])<.5,('Base area mismatch',profile.areaProperties(adsk.fusion.CalculationAccuracy.HighCalculationAccuracy).area*100,source['checks']['modular']['area_mm2'])
   # DXF import's spline healing changes the summed area by less than 0.5 mm²;
   # validate every circular opening's actual native centre and diameter as well.
   for x,y,diameter,*_ in spec['cut_circles']:
    assert any(math.hypot(c.centerSketchPoint.geometry.x*10-x,c.centerSketchPoint.geometry.y*10-y)<.002 and abs(c.radius*20-diameter)<.002 for c in cut.sketchCurves.sketchCircles),(x,y,diameter,'native circle mismatch')
   baseBody=extrude(base,profile,-2,'Frontplate - current 27 cutouts',black).bodies.item(0);cut.isVisible=False
   # Filled vector inlays use exactly the same polygon regions as the viewer.
   ink=planeSketch(base,'FILLED_NATIVE_GLYPHS_AND_WARFT',.001);ink.isComputeDeferred=True
   for region in source['baseEngraving']:
    polygon(ink,region['outer'])
    for hole in region['holes']:polygon(ink,hole)
   ink.isComputeDeferred=False
   def polyProps(points):
    p=list(points)
    if p[0]!=p[-1]:p.append(p[0])
    cross=[a[0]*b[1]-b[0]*a[1] for a,b in zip(p,p[1:])];area=sum(cross)/2
    cx=sum((a[0]+b[0])*k for a,b,k in zip(p,p[1:],cross))/(6*area)
    cy=sum((a[1]+b[1])*k for a,b,k in zip(p,p[1:],cross))/(6*area)
    return abs(area),cx,cy
   available=list(ink.profiles);selected=[]
   areaProps={id(p):p.areaProperties(adsk.fusion.CalculationAccuracy.HighCalculationAccuracy) for p in available}
   for region in source['baseEngraving']:
    a,cx,cy=polyProps(region['outer']);sx=a*cx;sy=a*cy
    for hole in region['holes']:
     ha,hx,hy=polyProps(hole);a-=ha;sx-=ha*hx;sy-=ha*hy
    target=(sx/a,sy/a)
    best=min(available,key=lambda p:abs(areaProps[id(p)].area*100-a)+math.hypot(areaProps[id(p)].centroid.x*10-target[0],areaProps[id(p)].centroid.y*10-target[1]))
    props=areaProps[id(best)]
    assert abs(props.area*100-a)<.02,(a,props.area*100,'glyph area')
    assert math.hypot(props.centroid.x*10-target[0],props.centroid.y*10-target[1])<.02,'Glyph centroid mismatch'
    selected.append(best);available.remove(best)
   extrude(base,collection(selected),-.002,'Filled pale native lettering and symbols',light);ink.isVisible=False
   progress('Built current frontplate: 27 through-cut regions and exact filled native glyphs')
   coverOcc=component(stack.component,'MATRIX_COVER_9H04SC_3_2mm',z=2)
   cover=coverOcc.component;sk=imported(cover,HOUSING/'modular/modular_front.dxf',['SCHNITT'],'CURRENT_MATRIX_COVER',tuple(spec['cover'][:2]))
   p=max(list(sk.profiles),key=lambda p:p.areaProperties(adsk.fusion.CalculationAccuracy.HighCalculationAccuracy).area);assert p.profileLoops.count==5
   assert abs(p.areaProperties(adsk.fusion.CalculationAccuracy.HighCalculationAccuracy).area*100-source['checks']['modular_front']['area_mm2'])<.1
   extrude(cover,p,3.2,'PLEXIGLAS LED Black & White II 9H04 SC - 3.2mm',black);sk.isVisible=False
   cover.attributes.add('TOERN','material','PLEXIGLAS LED Black & White II 9H04 SC')
   matrix=component(stack.component,'LED_MATRIX_32x16_FPC',z=.4).component
   box(matrix,'159.2 x 79.6 LED matrix',91.25,79,0,159.2,79.6,1.31,black)
   supports=component(stack.component,'PCB_STANDOFFS_10mm').component
   for x,y,di,tag in spec['pcb_mount_holes']:ring(supports,tag+' - 10mm',x,y,-12,2,1.1,10,metal)
   screws=component(stack.component,'MATRIX_BLACK_M25_SCREWS_WASHERS_NUTS').component
   for i,(x,y,*_) in enumerate(spec['clamp_holes']):
    ring(screws,'Cover screw '+str(i+1),x,y,-4.8,1.25,0,10,black)
    ring(screws,'Black button head '+str(i+1),x,y,5.2,2.5,0,1.1,black)
    ring(screws,'Cover spacer '+str(i+1),x,y,0,2.5,1.35,2,black)
    ring(screws,'Rear washer '+str(i+1),x,y,-2.5,3,1.35,.5,black)
    sk=planeSketch(screws,'Rear black nut '+str(i+1),-4.5);radius=5/math.sqrt(3)
    polygon(sk,[[x+radius*math.cos(j*math.pi/3),y+radius*math.sin(j*math.pi/3)] for j in range(6)])
    sk.sketchCurves.sketchCircles.addByCenterRadius(pt(x,y),.135)
    extrude(screws,max(list(sk.profiles),key=lambda p:p.areaProperties(adsk.fusion.CalculationAccuracy.HighCalculationAccuracy).area),2,'Black M2.5 rear nut',black);sk.isVisible=False
   progress('Matched 3.2mm cover, low matrix, 10mm standoffs and black screws with rear nuts')
   # Dimensioned panel hardware references, all centred on the production openings.
   connectors=component(stack.component,'CURRENT_PANEL_CONNECTOR_REFERENCES').component
   for x in [36,49,62]:
    for y in [13,28]:
     ring(connectors,'PJ392A rear body',x,y,-18,4,0,16,black)
     ring(connectors,'PJ392A mounting barrel',x,y,-2,3.9,1.75,4.2,brass)
     ring(connectors,'PJ392A black bezel',x,y,0,5.2,3.3,1.2,black)
   for x in [83,101,119]:
    ring(connectors,'6.35mm insulating body',x,18,-22,8,0,20,black)
    ring(connectors,'6.35mm satin barrel',x,18,-2,6,3.175,5,metal)
    ring(connectors,'6.35mm black washer',x,18,.1,8,6,.6,black)
    sk=planeSketch(connectors,'6.35mm black nut profile',.7);radius=7.8/math.cos(math.pi/6)
    polygon(sk,[[x+radius*math.cos(j*math.pi/3),18+radius*math.sin(j*math.pi/3)] for j in range(6)]);sk.sketchCurves.sketchCircles.addByCenterRadius(pt(x,18),.6)
    extrude(connectors,max(list(sk.profiles),key=lambda p:p.areaProperties(adsk.fusion.CalculationAccuracy.HighCalculationAccuracy).area),2,'6.35mm black nut - flat top/bottom',black);sk.isVisible=False
   usb=spec['usb_c_port']
   for port in usb['ports']:
    x,y=port['center_mm']
    box(connectors,port['ref']+' rear body',x,y,-16,12,5.3,14,black)
    prismRounded(connectors,port['ref']+' latch bezel',x,y,0,16.7,10.3,5.1,2,black)
    prismRounded(connectors,port['ref']+' metal USB-C rim',x,y,2,9.2,3.3,1.6,.15,metal,inner=(8.6,2.7,1.3))
   din=spec['din_port'];x,y=din['center_mm']
   ring(connectors,'8-pin DIN black rear body',x,y,-18,11.8,0,16,black)
   box(connectors,'8-pin DIN black flange',x,y,0,31,26,2,black)
   ring(connectors,'8-pin DIN black keyed insert',x,y,2,10.5,0,.2,black)
   for a in [30,75,120,165,210,255,300,345]:ring(connectors,'DIN female contact',x+6.6*math.cos(math.radians(a)),y+6.6*math.sin(math.radians(a)),2.2,.65,.38,.1,metal)
   connectors.attributes.add('TOERN','purpose','Mechanical fit references; supplier geometry is approximate where no verified model exists')
   progress('Matched six 3.5mm jacks, three 6.35mm jacks, two latch USB-C ports and 8-pin DIN')
  # Refresh the carrier from the current real revJ PCB, without changing its electronics.
  pcbOcc=next((o for o in stack.component.occurrences if o.component.name=='CURRENT_REVJ_PCB_REFERENCE'),None)
  if not pcbOcc:
   pcbOcc=component(stack.component,'CURRENT_REVJ_PCB_REFERENCE')
   importedPCB=app.importManager.importToTarget2(app.importManager.createSTEPImportOptions(source['step_path']),pcbOcc.component);assert importedPCB
  bodies=list(pcbOcc.component.bRepBodies)
  for occurrence in pcbOcc.component.allOccurrences:bodies.extend(list(occurrence.bRepBodies))
  def boardSize(body):
   b=body.boundingBox;return [b.maxPoint.x-b.minPoint.x,b.maxPoint.y-b.minPoint.y,b.maxPoint.z-b.minPoint.z]
  board=next((b for b in bodies if abs(boardSize(b)[0]-16)<.05 and abs(boardSize(b)[1]-7.096)<.05 and abs(boardSize(b)[2]-.16)<.03),None)
  assert board,'Cannot identify the current carrier body'
  bb=board.boundingBox
  holes=[]
  for edge in board.edges:
   c=adsk.core.Circle3D.cast(edge.geometry)
   if c and abs(c.radius-.125)<.0001:holes.append([c.center.x*10,c.center.y*10])
  errors=[]
  for x,y,_,tag in spec['pcb_mount_holes']:
   expected=[x+19.73,18.48-y];error=min(math.hypot(a-expected[0],b-expected[1]) for a,b in holes);assert error<.02,(tag,error);errors.append(error)
  tr=adsk.core.Matrix3D.create();tr.setToRotation(math.pi,adsk.core.Vector3D.create(1,0,0),adsk.core.Point3D.create(0,0,0))
  tr.translation=adsk.core.Vector3D.create(-1.973,1.848,-1.2+bb.minPoint.z);pcbOcc.createForAssemblyContext(stack).transform2=tr
  pcbOcc.component.attributes.add('TOERN','pcb_sha256',source['pcb_source_sha256'])
  progress('Imported current revJ PCB and verified all five panel mounting centres against native STEP holes')
  canonical=next((sk for sk in root.sketches if sk.name=='modular' and sk.attributes.itemByName('TOERN','specification')),None)
  if canonical:
   textChecks=[]
   for t in canonical.sketchTexts:
    pts=[]
    for curve in t.asCurves():
     ev=curve.evaluator;ok,a,b=ev.getParameterExtents();assert ok;ok,stroke=ev.getStrokes(a,b,.0001);assert ok;pts.extend(stroke)
    bounds=[min(p.x for p in pts)*10,min(p.y for p in pts)*10,max(p.x for p in pts)*10,max(p.y for p in pts)*10]
    target=next(n for n in spec['labels'] if n['text']==t.text)
    assert abs((bounds[0]+bounds[2])/2-target['x'])<.002 and abs((bounds[1]+bounds[3])/2-target['y'])<.002,(t.text,bounds)
    textChecks.append({'text':t.text,'font':t.fontName,'bounds_mm':bounds})
   assert len(textChecks)==6
   progress('Rechecked saved native sketch glyph positions against current panel specification')
  else:
   # Replace only modular production sketches; desktop artwork remains intact.
   old={name:next(s for s in root.sketches if s.name==name) for name in ['modular','modular_clearances','modular_front']}
   for abandoned in list(root.sketches):
    if abandoned.name.startswith('TOERN_SYNC_'):abandoned.deleteMe()
   master=imported(root,HERE/'master-without-text-outlines.dxf',['SCHNITT'],'TOERN_SYNC_modular')
   for c in master.sketchCurves:c.isFixed=False
   etch=imported(root,HERE/'master-without-text-outlines.dxf',['GRAVUR'],'TOERN_SYNC_engraving')
   copied=etch.copy(collection(list(etch.sketchCurves)),adsk.core.Matrix3D.create(),master)
   for c in copied:
    try:c.isFixed=True
    except:pass
   etch.deleteMe()
   nativeTexts=[t for t in old['modular'].sketchTexts if t.text in {t['text'] for t in spec['labels']}]
   assert len(nativeTexts)==6
   newTexts=old['modular'].copy(collection(nativeTexts),adsk.core.Matrix3D.create(),master)
   assert len(list(master.sketchTexts))==6
   textChecks=[]
   for t in master.sketchTexts:
    expected=next(n for n in source['nativeText']['texts'] if n['text']==t.text);pts=[]
    for curve in t.asCurves():
     ev=curve.evaluator;ok,a,b=ev.getParameterExtents();assert ok;ok,stroke=ev.getStrokes(a,b,.0001);assert ok;pts.extend(stroke)
    bounds=[min(p.x for p in pts)*10,min(p.y for p in pts)*10,max(p.x for p in pts)*10,max(p.y for p in pts)*10]
    target=next(n for n in spec['labels'] if n['text']==t.text)
    dx=target['x']-(bounds[0]+bounds[2])/2;dy=target['y']-(bounds[1]+bounds[3])/2
    if abs(dx)>.001 or abs(dy)>.001:
     move=adsk.core.Matrix3D.create();move.translation=adsk.core.Vector3D.create(dx/10,dy/10,0)
     assert master.move(collection([t]),move)
     bounds=[bounds[0]+dx,bounds[1]+dy,bounds[2]+dx,bounds[3]+dy]
    assert abs((bounds[0]+bounds[2])/2-target['x'])<.002 and abs((bounds[1]+bounds[3])/2-target['y'])<.002
    textChecks.append({'text':t.text,'font':t.fontName,'bounds_mm':bounds})
   clearance=imported(root,HOUSING/'modular/modular_clearances.dxf',[layer for layer in ['SCHNITT','GRAVUR','FREIHALTEN','BAUTEIL_REFERENZ','SCHRAUBENKOPF']],'TOERN_SYNC_clearances')
   front=imported(root,HOUSING/'modular/modular_front.dxf',['SCHNITT'],'TOERN_SYNC_front',tuple(spec['cover'][:2]))
   for name,new in [('modular',master),('modular_clearances',clearance),('modular_front',front)]:
    old[name].name=name+'_before_20261209';old[name].isVisible=False;new.name=name
   master.attributes.add('TOERN','specification',json.dumps(spec));master.isConstructionGeometryShown=False
   master.isVisible=False;clearance.isVisible=False;front.isVisible=False
   for occurrence in root.occurrences:
    if occurrence!=stack and (occurrence.component.name.startswith('MODULAR_STACK') or occurrence.component.name.startswith('PCB_REVH_REFERENCE')):occurrence.isLightBulbOn=False
   stack.isLightBulbOn=True
  for occurrence in root.occurrences:
   if occurrence.component.name.startswith(('MODULAR_STACK','PCB_REVH_REFERENCE')):occurrence.isLightBulbOn=False
  stack.isLightBulbOn=True
  report.update({'document':app.activeDocument.name,'base_holes':27,'cover_holes':4,'base_area_mm2':source['checks']['modular']['area_mm2'],'pcb_mount_max_error_mm':max(errors),'usb_ports':spec['usb_c_port']['ports'],'branding':{k:v for k,v in spec['warft_branding'].items() if k!='regions'},'stack_mm':spec['stack_mm'],'native_text_checks':textChecks,'filled_regions':len(selected),'pcb_source_sha256':source['pcb_source_sha256']})
  progress('Verified native text fonts/positions and complete current manufacturing sketch geometry')
  adsk.doEvents()
  report['root_visibility']=[{'name':o.component.name,'on':o.isLightBulbOn,'visible':o.isVisible} for o in root.occurrences]
  assert export.execute(export.createFusionArchiveExportOptions(str(HOUSING/'32_16/toern_default.f3d')))
  assert app.activeDocument.save('Sync current modular cutouts, connector positions, low matrix stack and frontplate warft_labs branding')
  report['local_archive']='32_16/toern_default.f3d';report['complete']=True
  (HERE/'result.json').write_text(json.dumps(report,indent=2)+'\n')
  camera=app.activeViewport.camera;camera.isFitView=False;camera.eye=pt(91.25,-120,260);camera.target=pt(91.25,64.25,0);camera.upVector=adsk.core.Vector3D.create(0,1,0);camera.viewExtents=17;app.activeViewport.camera=camera;app.activeViewport.refresh()
  ui.messageBox('Synced complete modular geometry: 27 base cutouts, 4 cover holes, dual latch USB-C, all connector positions, filled native lettering and centred/top-aligned warft_labs. Current revJ PCB mounting checked. Saved local F3D and Fusion document.')
 except Exception:
  report['error']=traceback.format_exc();(HERE/'error.txt').write_text(report['error']);(HERE/'progress.json').write_text(json.dumps(report,indent=2));ui.messageBox(report['error'])
