from pathlib import Path
import json,hashlib,zipfile
import cadquery as cq
import ezdxf
H=Path(__file__).resolve().parent;D=H/'draft'
validated=[]
for p in sorted(D.glob('*.step')):
 shape=cq.importers.importStep(str(p)).val();assert shape.isValid(),p.name
 solids=len(shape.Solids());assert solids>0
 if p.name!='enclosure-formed.step':assert solids==1,(p.name,solids)
 validated.append({'file':p.name,'valid':True,'solid_count':solids,'volume_mm3':shape.Volume()})
for p in D.glob('*.dxf'):assert not ezdxf.readfile(p).audit().has_errors,p.name
report=json.loads((D/'validation.json').read_text());assert report['geometric_checks_passed']
(D/'export-roundtrip-check.json').write_text(json.dumps(validated,indent=2)+'\n')
files=sorted(p for p in D.iterdir() if p.is_file())+[H/'RELEASE_NOTES.txt',H/'design_parameters.json']
manifest={'release_status':'ENGINEERING DRAFT — NOT FOR MANUFACTURE','files':[{'path':str(p.relative_to(H)),'sha256':hashlib.sha256(p.read_bytes()).hexdigest()} for p in files]}
(H/'review-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n');files.append(H/'review-manifest.json')
z=H/'TOERN-revJ-A02-FABRICATOR-REVIEW-NOT-PRODUCTION.zip'
with zipfile.ZipFile(z,'w',zipfile.ZIP_DEFLATED) as out:
 for p in files:out.write(p,'TOERN-revJ-A02/'+str(p.relative_to(H)))
with zipfile.ZipFile(z) as out:assert out.testzip() is None
print(json.dumps({'zip':str(z),'file_count':len(files),'bytes':z.stat().st_size,'step_roundtrip':validated},indent=2))
