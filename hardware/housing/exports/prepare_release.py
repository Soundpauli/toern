"""Validate and package both desktop housing sizes and their maritime variants."""
from pathlib import Path
import collections,hashlib,json,math,os,zipfile,struct,io,binascii
import zstandard
import ezdxf
from ezdxf.path import make_path
from shapely.geometry import LineString,Polygon
from shapely.ops import unary_union,polygonize
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.collections import LineCollection
import nest_plate as native
from desktop_connector_clearance import cut_curve, NOTE
ROOT=Path(__file__).resolve().parent;HOUSING=ROOT.parent;DEFAULT=HOUSING/'32_16'
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def validate_f3d(path):
 # Fusion uses ZIP method 93 (Zstandard), unsupported by Python <3.14's zipfile.
 with zipfile.ZipFile(path) as archive, path.open('rb') as raw:
  assert archive.infolist()
  for info in archive.infolist():
   if info.compress_type==93:
    raw.seek(info.header_offset);header=raw.read(30)
    assert header[:4]==b'PK\x03\x04'
    name_len,extra_len=struct.unpack_from('<HH',header,26)
    raw.seek(name_len+extra_len,1);compressed=raw.read(info.compress_size)
    with zstandard.ZstdDecompressor().stream_reader(io.BytesIO(compressed)) as reader:data=reader.read()
   else:data=archive.read(info)
   assert len(data)==info.file_size and binascii.crc32(data)&0xffffffff==info.CRC,(str(path),info.filename)
def cut_line(e):
 return LineString([(round(p.x,6),round(p.y,6)) for p in make_path(e).flattening(distance=.0005)])
def audit(path,source=None,expected_parts=None):
 doc=ezdxf.readfile(path);assert not doc.audit().has_errors,str(path)
 assert doc.units==4 and doc.dxfversion=='AC1024',(str(path),'Expected millimetres / R2010')
 counts=collections.Counter(e.dxf.layer for e in doc.modelspace())
 assert set(counts)<={'SCHNITT','GRAVUR'},(str(path),counts)
 cuts=unary_union([cut_line(e) for e in doc.modelspace() if e.dxf.layer=='SCHNITT'])
 polys=list(polygonize(cuts));shells=[Polygon(p.exterior) for p in polys]
 outers=[p for p in shells if not any(q.area>p.area+.01 and q.buffer(.001).covers(p) for q in shells)]
 if expected_parts is not None:assert len(outers)==expected_parts,(str(path),len(outers))
 deviation=None
 if source is not None:
  expected=unary_union([native.line(cut_curve(c)) for c in source['curves'] if not c['fixed'] and not c['construction']])
  deviation=cuts.hausdorff_distance(expected);assert deviation<.002,(str(path),deviation)
  assert all(e.dxftype() not in ('TEXT','MTEXT') for e in doc.modelspace()),'Desktop text should be font-independent outlines'
 return {'file':path.name,'sha256':digest(path),'units':'mm','scale':'1:1','dxf_version':'R2010','entities':dict(counts),'parts':len(outers),'closed_cut_regions':len(polys),'cut_deviation_from_corrected_source_mm':deviation,'dxf_audit_errors':0}
def preview(folder,size,title):
 fig,axs=plt.subplots(1,2,figsize=(14,8),layout='constrained')
 for ax,name in zip(axs,['COMMON',size]):
  doc=ezdxf.readfile(folder/(name+'.dxf'))
  for layer,color in [('SCHNITT','#24445b'),('GRAVUR','#21856d')]:
   paths=[[(p.x,p.y) for p in make_path(e).flattening(distance=.01)] for e in doc.modelspace() if e.dxf.layer==layer]
   ax.add_collection(LineCollection(paths,colors=color,linewidths=.5))
  ax.autoscale();ax.set_aspect('equal');ax.set_title(name);ax.set_xlabel('mm');ax.set_ylabel('mm');ax.grid(alpha=.12)
 fig.suptitle(title+' · blue: cut / green: engrave',fontsize=13);fig.savefig(folder/'layout.png',dpi=150);plt.close(fig)
def package(folder,size,variant,data):
 folder.mkdir(parents=True,exist_ok=True)
 sketches={s['name']:s for s in data['sketches']}
 checks=[audit(folder/'COMMON.dxf',sketches['COMMON'],3),audit(folder/(size+'.dxf'),sketches[size],5)]
 legacy=any(cut_curve(c) is not c for sk in sketches.values() for c in sk['curves'])
 source_note='The supplied DXFs include this correction; the historical maritime F3D does not.' if legacy else 'The native default F3D, source geometry and cutting DXFs all contain the same 8.5 mm holes.'
 report={'size':size,'artwork':variant,'default':variant=='default' and size=='32_16','files':checks,'total_parts':8,'cuts_match_native_source':not legacy,'cuts_match_corrected_source':True,'manufacturing_override':NOTE}
 (folder/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
 archive=DEFAULT/('toern_default.f3d' if variant=='default' else 'maritime/toern_maritime.f3d')
 relative=os.path.relpath(archive,folder)
 single_set = variant=='default' and size=='32_16'
 single_files = ['production/TOERN_32_16_1set'+suffix for suffix in ['.dxf','.json','.png']] if single_set else []
 sheet_note = ('For one complete 32x16 housing on one sheet, use production/TOERN_32_16_1set.dxf.\nOrder 345 x 244 x 3 mm cast acrylic (PMMA), matte surface.\nThis layout has 4 mm between parts and 4 mm edge margins.\nAlternatively cut 32_16.dxf plus COMMON.dxf. Do not cut both alternatives.\n') if single_set else ''
 pair_note = 'The two individual DXFs are an alternative to the single-sheet layout.' if single_set else 'Cut one copy of '+size+'.dxf and one copy of COMMON.dxf for one complete enclosure (8 parts).'
 instructions=f'''TOERN {size} — {variant} artwork

{sheet_note}{pair_note}
Millimetres, 1:1, DXF R2010. SCHNITT = through cut; GRAVUR = engraving.
All desktop lettering is vector geometry; no font installation is required.
Use the shop's existing kerf compensation. No second offset is baked into the DXF.
{NOTE}
{source_note}

The three cable slits are 1.7 mm wide, 8 mm deep below the recessed edge, with 0.85 mm radius bottoms.

Native source: {relative} (complete document, including both desktop sizes and modular sketches).
The default artwork uses menu / eye / REC / heart / fn. Maritime is retained separately.
layout.png is a preview; validation.json records the checked manufacturing files.
'''
 (folder/'LASER_README.txt').write_text(instructions)
 (folder/'README.md').write_text((f'# TOERN {size} — {variant}\n\nUse `{size}.dxf` together with `COMMON.dxf`, or send `toern_{size}_{variant}_laser.zip`. See [laser instructions](LASER_README.txt) and [layout preview](layout.png).\n\nNative source: [{archive.name}]({relative}).\n\n{NOTE} {source_note}\n\n{sheet_note}').rstrip()+'\n')
 name=f'toern_{size}_{variant}_laser.zip'
 with zipfile.ZipFile(folder/name,'w',zipfile.ZIP_DEFLATED) as z:
  for filename in [size+'.dxf','COMMON.dxf','LASER_README.txt','validation.json',*single_files]:z.write(folder/filename,filename)
 with zipfile.ZipFile(folder/name) as z:assert z.testzip() is None
 preview(folder,size,f'TOERN {size} · {variant} artwork')
 return dict(report,path=str(folder.relative_to(HOUSING)),bundle=name)
def main():
 default=json.load(open(ROOT/'fusion_geometry.json'));maritime=json.load(open(DEFAULT/'maritime/source/fusion_geometry.json'))
 assert default['artwork_variant']=='default' and default['default_layout']=='32_16'
 assert {'COMMON','16_16','32_16','modular','modular_front'}<=set(default['available_sketches'])
 results=[]
 for size,folder,variant,data in [('32_16',DEFAULT,'default',default),('16_16',DEFAULT/'16_16','default',default),('32_16',DEFAULT/'maritime','maritime',maritime),('16_16',DEFAULT/'16_16/maritime','maritime',maritime)]:results.append(package(folder,size,variant,data))
 assert (DEFAULT/'COMMON.dxf').read_bytes()==(DEFAULT/'16_16/COMMON.dxf').read_bytes()
 assert (DEFAULT/'maritime/COMMON.dxf').read_bytes()==(DEFAULT/'16_16/maritime/COMMON.dxf').read_bytes()
 modular=HOUSING/'modular'
 modular_checks=[audit(modular/'modular.dxf',expected_parts=1),audit(modular/'modular_front.dxf',expected_parts=1),audit(modular/'modular_2parts.dxf',expected_parts=2)]
 assert [r['closed_cut_regions'] for r in modular_checks]==[28,5,33]
 ref=ezdxf.readfile(modular/'modular_clearances.dxf');assert not ref.audit().has_errors
 with zipfile.ZipFile(modular/'modular_laser_files.zip') as z:
  assert z.testzip() is None
  for name in ['modular.dxf','modular_front.dxf','modular_2parts.dxf']:assert z.read(name)==(modular/name).read_bytes()
 sources=[]
 for p in [DEFAULT/'toern_default.f3d',DEFAULT/'maritime/toern_maritime.f3d']:
  validate_f3d(p)
  sources.append({'file':str(p.relative_to(HOUSING)),'sha256':digest(p),'bytes':p.stat().st_size})
 report={'default_layout':'32_16','default_artwork':'functional: menu / eye / REC / heart / fn','desktop_profiles':results,'modular':modular_checks,'native_archives':sources}
 (ROOT/'release-validation.json').write_text(json.dumps(report,indent=2)+'\n')
 print('Validated 4 desktop cutting bundles, 8 matching COMMON/variant DXFs, modular DXFs/bundle, and 2 native F3D archives.')
if __name__=='__main__':main()
