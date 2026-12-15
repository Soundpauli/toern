"""Verify every current user cutting master and optionally write its release hashes."""
from pathlib import Path
import argparse, hashlib, json, zipfile
import ezdxf

HOUSING=Path(__file__).resolve().parents[1]

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--write-manifest',action='store_true')
    args=parser.parse_args()
    files=set()
    def dxf(path,bores):
        doc=ezdxf.readfile(path)
        assert doc.units==4 and doc.dxfversion=='AC1024',str(path)
        assert not doc.audit().has_errors,str(path)
        assert {e.dxf.layer for e in doc.modelspace()}<={'SCHNITT','GRAVUR'},str(path)
        circles=[e for e in doc.modelspace().query('CIRCLE') if e.dxf.layer=='SCHNITT']
        assert sum(abs(e.dxf.radius-4.25)<1e-6 for e in circles)==bores,str(path)
        assert not any(abs(e.dxf.radius-3.15)<1e-6 for e in circles),str(path)
        files.add(path)
    for size,folder,variant in [('32_16',HOUSING/'32_16','default'),('16_16',HOUSING/'32_16/16_16','default'),('32_16',HOUSING/'32_16/maritime','maritime'),('16_16',HOUSING/'32_16/16_16/maritime','maritime')]:
        dxf(folder/(size+'.dxf'),4);dxf(folder/'COMMON.dxf',0)
        report=json.loads((folder/'validation.json').read_text())
        for item in report['files']:
            assert hashlib.sha256((folder/item['file']).read_bytes()).hexdigest()==item['sha256']
        if variant=='default':assert report['cuts_match_native_source']
        archive=folder/f'toern_{size}_{variant}_laser.zip'
        with zipfile.ZipFile(archive) as z:
            assert z.testzip() is None
            for name in [size+'.dxf','COMMON.dxf','LASER_README.txt','validation.json']:assert z.read(name)==(folder/name).read_bytes()
        files.add(archive)
    single=HOUSING/'32_16/production/TOERN_32_16_1set'
    dxf(single.with_suffix('.dxf'),4)
    plan=json.loads(single.with_suffix('.json').read_text())
    assert plan['part_count']==8 and plan['actual_min_part_clearance_mm']>=3.998 and plan['actual_min_edge_margin_mm']>=3.998
    assert hashlib.sha256(single.with_suffix('.dxf').read_bytes()).hexdigest()==plan['dxf_sha256']
    for path,digest in plan['sourceFiles'].items():assert hashlib.sha256((HOUSING.parents[1]/path).read_bytes()).hexdigest()==digest
    files.update([single.with_suffix('.json'),single.with_suffix('.png')])
    with zipfile.ZipFile(HOUSING/'32_16/toern_32_16_default_laser.zip') as archive:
        for suffix in ['.dxf','.json','.png']:assert archive.read('production/TOERN_32_16_1set'+suffix)==single.with_suffix(suffix).read_bytes()
    modular=HOUSING/'modular'
    for name,bores in [('modular.dxf',6),('modular_front.dxf',0),('modular_2parts.dxf',6)]:dxf(modular/name,bores)
    archive=modular/'modular_laser_files.zip'
    with zipfile.ZipFile(archive) as z:
        assert z.testzip() is None
        for name in ['modular.dxf','modular_front.dxf','modular_2parts.dxf']:assert z.read(name)==(modular/name).read_bytes()
    files.add(archive)
    dxf(HOUSING/'32_16/production/TOERN_COMMON_32_16_750x500_4sets.dxf',16)
    files.add(HOUSING/'32_16/toern_default.f3d')
    manifest={'default':'32_16/toern_32_16_default_laser.zip','pj392a_mounting_diameter_mm':8.5,'default_native_source_matches_dxfs':True,'files':{str(p.relative_to(HOUSING)):{'bytes':p.stat().st_size,'sha256':hashlib.sha256(p.read_bytes()).hexdigest()} for p in sorted(files)}}
    if args.write_manifest:(HOUSING/'current-release.json').write_text(json.dumps(manifest,indent=2)+'\n')
    else:assert json.loads((HOUSING/'current-release.json').read_text())==manifest
    print(f'Verified {len(files)} current user files: DXFs, all five laser ZIPs, production sheet and native archive hash.')

if __name__=='__main__':main()
