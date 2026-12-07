import adsk.core,adsk.fusion,json,os,traceback,importlib.util,datetime
OUT='/Users/jank/git/toern/hardware/housing/aluminium/source'
def pt(p):return [p.x*10,p.y*10,p.z*10]
def bb(b):return {'min_mm':pt(b.minPoint),'max_mm':pt(b.maxPoint)}
def run(context):
 app=adsk.core.Application.get();ui=app.userInterface;os.makedirs(OUT,exist_ok=True)
 try:
  d=adsk.fusion.Design.cast(app.activeProduct);r=d.rootComponent
  spec=importlib.util.spec_from_file_location('exporter','/Users/jank/git/toern/hardware/housing/exports/IconScaleUpdate/IconScaleUpdate.py');m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m)
  data={'document':app.activeDocument.name,'captured_utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'units':'mm','sketches':[m.record(sk) for sk in r.sketches if sk.name.upper() in ('COMMON','16_16','32_16')],'root_bodies':[],'occurrences':[]}
  for b in r.bRepBodies:data['root_bodies'].append({'name':b.name,'bounds':bb(b.boundingBox),'solid':b.isSolid})
  for oc in r.allOccurrences:
   ob={'path':oc.fullPathName,'component':oc.component.name,'transform':oc.transform2.asArray(),'bounds':bb(oc.boundingBox),'bodies':[]}
   for b in oc.bRepBodies:
    rec={'name':b.name,'bounds':bb(b.boundingBox),'solid':b.isSolid,'cylinders':[]}
    for f in b.faces:
     cy=adsk.core.Cylinder.cast(f.geometry)
     if cy:rec['cylinders'].append({'origin_mm':pt(cy.origin),'axis':[cy.axis.x,cy.axis.y,cy.axis.z],'radius_mm':cy.radius*10})
    ob['bodies'].append(rec)
   data['occurrences'].append(ob)
  with open(OUT+'/live-fusion.json','w') as f:json.dump(data,f,indent=2)
  manager=d.exportManager
  assert manager.execute(manager.createFusionArchiveExportOptions(OUT+'/live-source.f3d'))
  open(OUT+'/status.txt','w').write('OK '+app.activeDocument.name)
  ui.messageBox('Read-only aluminium source audit complete. No source geometry changed.')
 except:
  open(OUT+'/status.txt','w').write(traceback.format_exc());ui.messageBox(traceback.format_exc())
