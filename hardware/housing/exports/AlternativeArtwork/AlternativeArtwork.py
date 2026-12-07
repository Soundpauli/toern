"""Apply alternative functional artwork to the shared desktop housing sketches."""
import adsk.core,adsk.fusion,importlib.util,json,os,traceback,collections
HERE=os.path.dirname(__file__);OUT=os.path.dirname(HERE);HOUSING=os.path.dirname(OUT)
REVISION='alternative_heart_touch4_left_touch5_right_v3_20261207'
def status(message):
 with open(os.path.join(HERE,'status.txt'),'w') as f:f.write(message)
def run(context):
 app=adsk.core.Application.get();ui=app.userInterface;sketches=[]
 try:
  status('Loading alternative artwork')
  sp=importlib.util.spec_from_file_location('desktop_export',os.path.join(OUT,'IconScaleUpdate','IconScaleUpdate.py'));ex=importlib.util.module_from_spec(sp);sp.loader.exec_module(ex)
  sp=importlib.util.spec_from_file_location('curve_keys',os.path.join(OUT,'HoleOutlines','curve_keys.py'));keys=importlib.util.module_from_spec(sp);sp.loader.exec_module(keys);key=keys.curve_key
  design=adsk.fusion.Design.cast(app.activeProduct);root=design.rootComponent
  assert app.activeDocument.name.startswith('toern_final_v3_v118'),'Open the cloud housing source first'
  sketches=[s for s in root.sketches if s.name.upper() in ('COMMON','16_16','32_16')];assert len(sketches)==3
  plan=json.load(open(os.path.join(HERE,'outlines.json')));placement=json.load(open(os.path.join(HERE,'placement.json')))
  baseline=json.load(open(os.path.join(HOUSING,'32_16','maritime','source','fusion_geometry.json')))
  def cuts(s):return collections.Counter(key(c) for c in s['curves'] if not c['fixed'] and not c['construction'])
  def point(p):return adsk.core.Point3D.create(p[0]/10,p[1]/10,0)
  def add(sk,g):
   t=g['type']
   if t=='Line3D':c=sk.sketchCurves.sketchLines.addByTwoPoints(point(g['start']),point(g['end']))
   elif t=='Circle3D':c=sk.sketchCurves.sketchCircles.addByCenterRadius(point(g['center']),g['radius']/10)
   elif t=='Arc3D':c=sk.sketchCurves.sketchArcs.addByThreePoints(point(g['start']),point(g['mid']),point(g['end']))
   else:raise RuntimeError('Unsupported engraving curve: '+t)
   c.isFixed=True
  if not root.attributes.itemByName('TOERN',REVISION):
   if not root.attributes.itemByName('TOERN','alternative_controls_20261207'):
    assert design.exportManager.execute(design.exportManager.createFusionArchiveExportOptions(os.path.join(HOUSING,'32_16','maritime','toern_maritime.f3d')))
   for sk in sketches:
    if sk.attributes.itemByName('TOERN',REVISION):continue
    if sk.name!='COMMON' and sk.attributes.itemByName('TOERN','alternative_controls_20261207'):continue
    desired=next(s for s in plan['sketches'] if s['name']==sk.name)
    before=ex.record(sk);expected=next(s for s in baseline['sketches'] if s['name']==sk.name)
    assert cuts(before)==cuts(expected),'Native source cuts differ from prepared source: '+sk.name
    def textkeys(s):return [(t['text'],collections.Counter(key(c) for c in t['curves'])) for t in s['texts']]
    assert textkeys(before)==textkeys(expected),'Native text differs from prepared source: '+sk.name
    wanted=collections.Counter(key(g) for g in desired['fixed_reference']+desired['outline_curves'])
    existing=[]
    for i in range(sk.sketchCurves.count):
     c=sk.sketchCurves.item(i)
     if c.isFixed and not c.isConstruction:existing.append((c,key(ex.geom(c.geometry))))
    remove=[]
    for c,k in existing:
     if wanted[k]:wanted[k]-=1
     else:remove.append(c)
    sk.isComputeDeferred=True
    status(sk.name+': replacing '+str(len(remove))+' old engraving curves')
    for i,c in enumerate(remove):
     c.deleteMe()
     if i%50==0:status(sk.name+': removed '+str(i+1)+'/'+str(len(remove)))
    for movement in placement['text_moves']:
     if movement['sketch']!=sk.name:continue
     tx=next(t for t in sk.sketchTexts if t.text==movement['text'])
     objects=adsk.core.ObjectCollection.create();objects.add(tx);matrix=adsk.core.Matrix3D.create();dx,dy=movement['translation_mm'];matrix.translation=adsk.core.Vector3D.create(dx/10,dy/10,0)
     assert sk.move(objects,matrix),'Native label translation failed'
    for i,g in enumerate(desired['fixed_reference']+desired['outline_curves']):
     k=key(g)
     if wanted[k]:add(sk,g);wanted[k]-=1
     if i%50==0:status(sk.name+': placing alternative artwork '+str(i+1))
    assert not any(wanted.values())
    sk.isComputeDeferred=False;after=ex.record(sk)
    assert cuts(before)==cuts(after),'Cut geometry changed: '+sk.name
    actual=collections.Counter(key(c) for c in after['curves'] if c['fixed'] and not c['construction'])
    assert actual==collections.Counter(key(g) for g in desired['fixed_reference']+desired['outline_curves']),'Engraving export mismatch: '+sk.name
    sk.attributes.add('TOERN',REVISION,'Alternative control artwork; encoder decoration removed; touch circles retained')
   design.computeAll();root.attributes.add('TOERN',REVISION,'Alternative functional housing artwork; maritime snapshot in 32_16/maritime')
  attr=root.attributes.itemByName('TOERN','default_housing_layout')
  if attr:attr.deleteMe()
  root.attributes.add('TOERN','default_housing_layout','32_16; current functional artwork; 16_16 optional; modular included')
  status('Exporting default source archive and geometry')
  result={'document':app.activeDocument.name,'artwork_variant':'default','default_layout':'32_16','available_sketches':[s.name for s in root.sketches],'sketches':[ex.record(s) for s in sketches]}
  with open(os.path.join(OUT,'fusion_geometry.json'),'w') as f:json.dump(result,f,indent=2)
  assert design.exportManager.execute(design.exportManager.createFusionArchiveExportOptions(os.path.join(HOUSING,'32_16','toern_default.f3d')))
  status('OK: Alternative artwork applied and exported. Cuts and cable slits preserved. Maritime snapshot retained.')
  ui.messageBox('Default 32_16 housing layout saved locally as 32_16/toern_default.f3d. Archive also contains 16_16, COMMON and modular sketches. Current heart/menu/eye/REC/fn artwork retained.')
 except:
  for sk in sketches:
   try:sk.isComputeDeferred=False
   except:pass
  status(traceback.format_exc());ui.messageBox(traceback.format_exc())
