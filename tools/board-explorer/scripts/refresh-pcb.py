"""Refresh PCB geometry and metadata from one revJ snapshot.

Keep existing viewer representations for unchanged footprints whose CAD model
links were removed from the PCB. Never restore links or manufacturer sources.
"""
from pathlib import Path
import copy
import hashlib
import json
import shutil
import struct
import subprocess
import sys
import tempfile

HERE=Path(__file__).resolve().parents[1]
PCB=HERE.parents[1]/'hardware/PCB/toern_revJ/toern_revJ.kicad_pcb'
CLI=shutil.which('kicad-cli') or '/Applications/KiCad/KiCad.app/Contents/MacOS/kicad-cli'
MODEL=HERE/'assets/revj.glb'
DATA=HERE/'assets/board-data.json'
FLAGS=['--subst-models','--include-pads','--include-soldermask','--include-silkscreen']

def read_glb(path):
    blob=path.read_bytes()
    assert struct.unpack_from('<III',blob)==(0x46546c67,2,len(blob))
    length,kind=struct.unpack_from('<II',blob,12);assert kind==0x4e4f534a
    document=json.loads(blob[20:20+length])
    offset=20+length
    bin_length,kind=struct.unpack_from('<II',blob,offset);assert kind==0x004e4942
    return document,bytearray(blob[offset+8:offset+8+bin_length])

def retain_components(new,new_bin,old,old_bin,refs):
    # KiCad exports static geometry without skins, animations or textures.
    assert not old.get('images') and not old.get('animations') and not old.get('skins')
    maps={key:{} for key in ['nodes','meshes','materials','accessors','bufferViews']}
    def clone(key,index):
        if index in maps[key]:return maps[key][index]
        dest=new.setdefault(key,[]);result=len(dest);maps[key][index]=result
        value=copy.deepcopy(old[key][index]);dest.append(value)
        if key=='nodes':
            if 'mesh' in value:value['mesh']=clone('meshes',value['mesh'])
            if 'children' in value:value['children']=[clone('nodes',i) for i in value['children']]
        elif key=='meshes':
            for primitive in value['primitives']:
                primitive['attributes']={k:clone('accessors',v) for k,v in primitive['attributes'].items()}
                if 'indices' in primitive:primitive['indices']=clone('accessors',primitive['indices'])
                if 'material' in primitive:primitive['material']=clone('materials',primitive['material'])
                assert not primitive.get('targets')
        elif key=='accessors':
            assert 'sparse' not in value
            value['bufferView']=clone('bufferViews',value['bufferView'])
        elif key=='bufferViews':
            assert value['buffer']==0
            while len(new_bin)%4:new_bin.append(0)
            offset=value.get('byteOffset',0);value['byteOffset']=len(new_bin)
            new_bin.extend(old_bin[offset:offset+value['byteLength']]);value['buffer']=0
        return result
    lookup={n.get('name'):i for i,n in enumerate(old['nodes'])}
    retained=[]
    for ref in sorted(refs):
        if ref not in lookup:continue
        idx=clone('nodes',lookup[ref]);new['nodes'][idx].setdefault('extras',{})['viewerRepresentation']='Retained existing viewer mesh; PCB has no CAD model link.'
        new['nodes'][0]['children'].append(idx);retained.append(ref)
    new['buffers'][0]['byteLength']=len(new_bin)
    return retained

def write_glb(path,document,binary):
    encoded=json.dumps(document,separators=(',',':')).encode()
    encoded+=b' '*((-len(encoded))%4);binary+=b'\0'*((-len(binary))%4)
    output=struct.pack('<III',0x46546c67,2,28+len(encoded)+len(binary))
    output+=struct.pack('<II',len(encoded),0x4e4f534a)+encoded
    output+=struct.pack('<II',len(binary),0x004e4942)+binary
    path.write_bytes(output)

source_hash=hashlib.sha256(PCB.read_bytes()).hexdigest()
old,old_bin=read_glb(MODEL)
previous={p['ref']:p for p in json.loads(DATA.read_text())['parts']}
with tempfile.TemporaryDirectory(prefix='toern-pcb-refresh-') as directory:
    fresh=Path(directory)/'revj.glb'
    subprocess.run([CLI,'pcb','export','glb',*FLAGS,'--output',str(fresh),str(PCB)],check=True)
    for script in ['extract.py','prepare.py']:
        subprocess.run([sys.executable,str(HERE/script)],check=True)
    assert hashlib.sha256(PCB.read_bytes()).hexdigest()==source_hash,'PCB changed during export; retry'
    metadata=json.loads(DATA.read_text());assert metadata['sha256']==source_hash
    current={p['ref']:p for p in metadata['parts']}
    source=json.loads((HERE/'source-data.json').read_text())
    fresh_doc,fresh_bin=read_glb(fresh)
    # Keep visual roles stable when KiCad renumbers its material palette.
    signature=lambda m:json.dumps({k:v for k,v in m.items() if k not in ['name','extras']},sort_keys=True)
    roles={signature(m):m.get('extras',{}).get('toernFinish','plastic') for m in old['materials']}
    for material in fresh_doc['materials']:
        material.setdefault('extras',{})['toernFinish']=roles.get(signature(material),'plastic')
    names={n.get('name') for n in fresh_doc['nodes']}
    unchanged=lambda ref:ref in previous and all(current[ref][key]==previous[ref][key] for key in ['x','z','angle','side','footprint'])
    eligible=[p['ref'] for p in source['parts'] if p['ref'] in current and not p['models'] and p['ref'] not in names and unchanged(p['ref'])]
    retained=retain_components(fresh_doc,fresh_bin,old,old_bin,eligible)
    provenance={'source':str(PCB.relative_to(HERE.parents[1])),'sourceSha256':source_hash,'exportFlags':FLAGS,'retainedViewerComponents':retained}
    fresh_doc['asset'].setdefault('extras',{})['toernPCB']=provenance
    write_glb(MODEL,fresh_doc,fresh_bin)
    metadata['modelSha256']=hashlib.sha256(MODEL.read_bytes()).hexdigest()
    metadata['modelRetainedViewerComponents']=retained
    DATA.write_text(json.dumps(metadata,separators=(',',':')))
print(f'Updated revJ GLB and metadata from {source_hash[:12]}; retained {len(retained)} existing viewer component representations: {", ".join(retained)}')
