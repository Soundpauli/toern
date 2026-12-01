"""Restore fixed artwork; engrave clipped, smoothly merged clearance contours."""
import adsk.core,adsk.fusion,importlib.util,json,os,traceback,collections
HERE=os.path.dirname(__file__);OUT=os.path.dirname(HERE);HOUSING=os.path.dirname(OUT)
REVISION='clock_up20_left20_20261201'
STATUS='/tmp/toern_hole_outlines_status.txt'
def status(message):
 with open(STATUS,'w') as f:f.write(message)
def run(context):
 app=adsk.core.Application.get();ui=app.userInterface
 try:
  module_spec=importlib.util.spec_from_file_location('desktop_export',os.path.join(OUT,'IconScaleUpdate','IconScaleUpdate.py'))
  ex=importlib.util.module_from_spec(module_spec);module_spec.loader.exec_module(ex)
  design=adsk.fusion.Design.cast(app.activeProduct);root=design.rootComponent
  sketches=[s for s in root.sketches if s.name.upper() in ('COMMON','16_16','32_16')]
  if not root.attributes.itemByName('TOERN','sd_label_switch_side_20261201'):
   assert design.exportManager.execute(design.exportManager.createFusionArchiveExportOptions('/tmp/toern_before_sd_label_switch_side.f3d'))
   def point(x,y):return adsk.core.Point3D.create(x/10,y/10,0)
   def centre_text(sk,tx,x,y):
    ps=[p for g in tx.asCurves() for p in ex.points(g)]
    bx=(min(p[0] for p in ps)+max(p[0] for p in ps))/2;by=(min(p[1] for p in ps)+max(p[1] for p in ps))/2
    objs=adsk.core.ObjectCollection.create();objs.add(tx)
    mat=adsk.core.Matrix3D.create();mat.translation=adsk.core.Vector3D.create((x-bx)/10,(y-by)/10,0);sk.move(objs,mat)
   for sk in sketches:
    if sk.name.upper()=='COMMON':continue
    tx=next(t for t in sk.sketchTexts if t.text=='ON/OFF')
    tx.isHorizontalFlip=True;tx.isVerticalFlip=True;centre_text(sk,tx,263.7,-115.3)
    existing=[t for t in sk.sketchTexts if t.text=='SD']
    if existing:tx=existing[0]
    else:
     x=82.7;y=-146.7433926718023
     ti=sk.sketchTexts.createInput2('SD',1.7333333333/10);ti.fontName='Bebas Neue';ti.textStyle=adsk.fusion.TextStyles.TextStyleBold
     ti.setAsMultiLine(point(x-3,y-2),point(x+3,y+2),adsk.core.HorizontalAlignments.CenterHorizontalAlignment,adsk.core.VerticalAlignments.MiddleVerticalAlignment,0)
     tx=sk.sketchTexts.add(ti)
    centre_text(sk,tx,82.7,-146.7433926718023)
   design.computeAll();root.attributes.add('TOERN','sd_label_switch_side_20261201','ON/OFF opposite S1 side rotated 180 degrees; SD left of slot')
   with open(os.path.join(OUT,'fusion_geometry.json'),'w') as f:json.dump({'document':app.activeDocument.name,'sketches':[ex.record(s) for s in sketches]},f,indent=2)
   assert design.exportManager.execute(design.exportManager.createFusionArchiveExportOptions(os.path.join(HOUSING,'toern_final_v3_modular.f3d')))
   status('LABELS_OK')
   ui.messageBox('Moved and rotated ON/OFF; added SD beside slot in both desktop variants. Labels exported. Prepare the text-circle contours, then rerun HoleOutlines.')
   return
  if not root.attributes.itemByName('TOERN','onoff_nearer_priority_20261201'):
   assert design.exportManager.execute(design.exportManager.createFusionArchiveExportOptions('/tmp/toern_before_onoff_priority.f3d'))
   for sk in sketches:
    if sk.name.upper()=='COMMON':continue
    tx=next(t for t in sk.sketchTexts if t.text=='ON/OFF')
    ps=[p for g in tx.asCurves() for p in ex.points(g)]
    bx=(min(p[0] for p in ps)+max(p[0] for p in ps))/2;by=(min(p[1] for p in ps)+max(p[1] for p in ps))/2
    objs=adsk.core.ObjectCollection.create();objs.add(tx)
    mat=adsk.core.Matrix3D.create();mat.translation=adsk.core.Vector3D.create((265.7-bx)/10,(-115.3-by)/10,0);sk.move(objs,mat)
   design.computeAll();root.attributes.add('TOERN','onoff_nearer_priority_20261201','ON/OFF moved 2 mm toward S1; rotation preserved')
   with open(os.path.join(OUT,'fusion_geometry.json'),'w') as f:json.dump({'document':app.activeDocument.name,'sketches':[ex.record(s) for s in sketches]},f,indent=2)
   assert design.exportManager.execute(design.exportManager.createFusionArchiveExportOptions(os.path.join(HOUSING,'toern_final_v3_modular.f3d')))
   status('LABELS_OK')
   ui.messageBox('Moved ON/OFF 2 mm toward S1, keeping its rotation. Prepare the merged switch priority outline, then rerun HoleOutlines.')
   return
  if not root.attributes.itemByName('TOERN','clockface_label_positions_20261201'):
   assert design.exportManager.execute(design.exportManager.createFusionArchiveExportOptions('/tmp/toern_before_clockface_layout.f3d'))
   layout=json.load(open(os.path.join(HERE,'layout-reference.json')))
   for sk in sketches:
    if sk.name.upper()=='COMMON':continue
    for label,record in layout['label_targets'].items():
     tx=next(t for t in sk.sketchTexts if t.text==label)
     ps=[p for g in tx.asCurves() for p in ex.points(g)]
     bx=(min(p[0] for p in ps)+max(p[0] for p in ps))/2;by=(min(p[1] for p in ps)+max(p[1] for p in ps))/2
     x,y=record['center'];objs=adsk.core.ObjectCollection.create();objs.add(tx)
     mat=adsk.core.Matrix3D.create();mat.translation=adsk.core.Vector3D.create((x-bx)/10,(y-by)/10,0);sk.move(objs,mat)
   design.computeAll();root.attributes.add('TOERN','clockface_label_positions_20261201','SD at 10 oclock; ON/OFF at 5 oclock; rotations preserved')
   with open(os.path.join(OUT,'fusion_geometry.json'),'w') as f:json.dump({'document':app.activeDocument.name,'sketches':[ex.record(s) for s in sketches]},f,indent=2)
   assert design.exportManager.execute(design.exportManager.createFusionArchiveExportOptions(os.path.join(HOUSING,'toern_final_v3_modular.f3d')))
   status('LABELS_OK');ui.messageBox('Moved SD to 10 oclock and ON/OFF to 5 oclock. Exported labels; prepare icon contours and rerun HoleOutlines.')
   return
  if not root.attributes.itemByName('TOERN','angle_refinement_label_clearance_20261201'):
   assert design.exportManager.execute(design.exportManager.createFusionArchiveExportOptions('/tmp/toern_before_angle_refinement.f3d'))
   layout=json.load(open(os.path.join(HERE,'layout-reference.json')))
   for sk in sketches:
    if sk.name.upper()=='COMMON':continue
    for label,record in layout['label_targets'].items():
     tx=next(t for t in sk.sketchTexts if t.text==label)
     ps=[p for g in tx.asCurves() for p in ex.points(g)]
     bx=(min(p[0] for p in ps)+max(p[0] for p in ps))/2;by=(min(p[1] for p in ps)+max(p[1] for p in ps))/2
     x,y=record['center'];objs=adsk.core.ObjectCollection.create();objs.add(tx)
     mat=adsk.core.Matrix3D.create();mat.translation=adsk.core.Vector3D.create((x-bx)/10,(y-by)/10,0);sk.move(objs,mat)
   design.computeAll();root.attributes.add('TOERN','angle_refinement_label_clearance_20261201','SD 20 degrees CCW; ON/OFF 40 degrees CCW; text rotations preserved')
   with open(os.path.join(OUT,'fusion_geometry.json'),'w') as f:json.dump({'document':app.activeDocument.name,'sketches':[ex.record(s) for s in sketches]},f,indent=2)
   assert design.exportManager.execute(design.exportManager.createFusionArchiveExportOptions(os.path.join(HOUSING,'toern_final_v3_modular.f3d')))
   status('LABELS_OK');ui.messageBox('Moved SD 20 degrees CCW and ON/OFF 40 degrees CCW. Exported labels; prepare contours and rerun HoleOutlines.')
   return
  spec=json.load(open(os.path.join(HERE,'outlines.json')));assert len(sketches)==3
  def pt(p):return adsk.core.Point3D.create(p[0]/10,p[1]/10,0)
  keys_spec=importlib.util.spec_from_file_location('contour_keys',os.path.join(HERE,'curve_keys.py'))
  keys=importlib.util.module_from_spec(keys_spec);keys_spec.loader.exec_module(keys);key=keys.curve_key
  def add(sk,g):
   t=g['type']
   if t=='Line3D':c=sk.sketchCurves.sketchLines.addByTwoPoints(pt(g['start']),pt(g['end']))
   elif t=='Circle3D':c=sk.sketchCurves.sketchCircles.addByCenterRadius(pt(g['center']),g['radius']/10)
   elif t=='Arc3D':c=sk.sketchCurves.sketchArcs.addByThreePoints(pt(g['start']),pt(g['mid']),pt(g['end']))
   else:raise RuntimeError('Unsupported engraving curve '+t)
   c.isFixed=True
  if not root.attributes.itemByName('TOERN',REVISION):
   if not os.path.exists('/tmp/toern_before_merged_outlines.f3d'):
    assert design.exportManager.execute(design.exportManager.createFusionArchiveExportOptions('/tmp/toern_before_merged_outlines.f3d'))
   for sk in sketches:
    if sk.attributes.itemByName('TOERN',REVISION):continue
    plan=next(s for s in spec['sketches'] if s['name']==sk.name)
    before=ex.record(sk)
    assert before['texts']==plan['text_reference'],'Label positions differ from the pre-outline layout'
    sk.isComputeDeferred=True
    desired=plan['fixed_reference']+plan['outline_curves']
    wanted=collections.Counter(key(g) for g in desired)
    remove=[]
    for c in sk.sketchCurves:
     if not c.isFixed or c.isConstruction:continue
     k=key(ex.geom(c.geometry))
     if wanted[k]:wanted[k]-=1
     else:remove.append(c)
    status(sk.name+': removing previous outlines and displaced icon geometry')
    for i,c in enumerate(remove):
     c.deleteMe()
     if i%25==0:status(sk.name+': removing '+str(i+1)+'/'+str(len(remove))+' superseded curves')
    status(sk.name+': adding switch-priority and separated contours')
    for i,g in enumerate(desired):
     k=key(g)
     if wanted[k]:add(sk,g);wanted[k]-=1
     if i%50==0:status(sk.name+': processing '+str(i+1)+'/'+str(len(desired))+' desired curves')
    assert not any(wanted.values())
    sk.isComputeDeferred=False
    after=ex.record(sk)
    assert [c for c in before['curves'] if not c['fixed'] and not c['construction']]==[c for c in after['curves'] if not c['fixed'] and not c['construction']],'Cut geometry changed'
    assert before['texts']==after['texts'],'Labels changed'
    sk.attributes.add('TOERN',REVISION,'Fixed pre-outline artwork restored; clipped merged contours engraved')
   design.computeAll();root.attributes.add('TOERN',REVISION,'No grille outline. Fixed artwork. 0.9 mm hardware gap; 0.5 mm artwork/edge clearance.')
  status('Exporting Fusion archive and geometry')
  with open(os.path.join(OUT,'fusion_geometry.json'),'w') as f:json.dump({'document':app.activeDocument.name,'sketches':[ex.record(s) for s in sketches]},f,indent=2)
  assert design.exportManager.execute(design.exportManager.createFusionArchiveExportOptions(os.path.join(HOUSING,'toern_final_v3_modular.f3d')))
  with open(os.path.join(HERE,'validation.json'),'w') as f:json.dump({'revision':REVISION,'gap_mm':spec['gap_mm'],'stroke_mm':spec['stroke_mm'],'artwork_clearance_mm':.5,'panel_clearance_mm':.5,'grille_outlines':False,'top_logo_outline':False,'standard_chevron_circles':True,'clockface_layout':True,'sd_outline_separate':True,'onoff_priority':True,'onoff_outline_clearance_mm':.5,'sd_outline_clearance_mm':.5,'fixed_artwork_reference':'layout-reference.json','cut_geometry_preserved':True,'text_preserved':True,'sketches':[{'name':s['name'],'openings':s['opening_count'],'icons':s['icon_count'],'texts':s['text_count'],'merged_contours':s['merged_contours']} for s in spec['sketches']]},f,indent=2)
  status('OK')
  ui.messageBox('Clock-face icon layout applied; identical centered chevron circles; matched mic/SUN/line-in circles; no top-logo outline. SD and ON/OFF priorities preserved. Archive and geometry exported.')
 except:
  try:
   for sk in sketches:sk.isComputeDeferred=False
  except:pass
  status(traceback.format_exc());ui.messageBox(traceback.format_exc())
