import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import * as THREE from '../vendor/three/three.module.js';

// The browser resolves "three" with an import map; use the same vendored module.
const threeUrl=new URL('../vendor/three/three.module.js',import.meta.url).href;
const moduleData=async name=>`data:text/javascript;base64,${Buffer.from((await readFile(new URL(`../${name}`,import.meta.url),'utf8')).replace("'three'",JSON.stringify(threeUrl))).toString('base64')}`;
const jstUrl=await moduleData('jst-ph.js'),harnessUrl=await moduleData('jst-harness.js');
const source=(await readFile(new URL('../assembly-views.js',import.meta.url),'utf8')).replace("'three'",JSON.stringify(threeUrl)).replace("'./jst-ph.js'",JSON.stringify(jstUrl)).replace("'./jst-harness.js'",JSON.stringify(harnessUrl));
const {createAssemblyViews,packFootprints}=await import(`data:text/javascript;base64,${Buffer.from(source).toString('base64')}`);
const {makeJstPlug}=await import(jstUrl);

const scene=new THREE.Scene(),board=new THREE.Group(),panel=new THREE.Group();
const material=new THREE.MeshBasicMaterial();
board.add(new THREE.Mesh(new THREE.BoxGeometry(100,2,70),material));
board.position.y=8;scene.add(board);
const part=new THREE.Mesh(new THREE.BoxGeometry(6,4,8),material);part.position.set(12,3,7);board.add(part);
panel.add(new THREE.Mesh(new THREE.BoxGeometry(80,40,2),material));
panel.matrixAutoUpdate=false;panel.matrix.makeTranslation(0,40,0);scene.add(panel);
const wire=new THREE.Mesh(new THREE.TubeGeometry(new THREE.CatmullRomCurve3([new THREE.Vector3(12,11,7),new THREE.Vector3(18,30,8),new THREE.Vector3(0,40,0)]),32,.4,8),material);
wire.userData.assemblyWire=true;wire.userData.attachmentEnd='start';wire.userData.attachmentRef='part';
const harness=new THREE.Group();harness.userData.assemblyHarness=true;board.add(harness);harness.add(wire);
const plug=new THREE.Mesh(new THREE.BoxGeometry(3,2,2),material);plug.position.copy(wire.geometry.parameters.path.getPoint(1));harness.add(plug);
scene.updateMatrixWorld(true);
const roots=[board,panel],originals=roots.map(r=>r.matrixWorld.clone()),originalWire=wire.geometry;
const boxes=new Map([['part',new THREE.Box3().setFromObject(part)]]),originalBox=boxes.get('part').clone();
const originalPlug=plug.matrixWorld.clone();
const originalLength=originalWire.parameters.path.getLength();
const originalAttachment=originalWire.parameters.path.getPoint(0).applyMatrix4(wire.matrixWorld);
const views=createAssemblyViews({scene,roots,objects:new Map([['part',part]]),boxes,floorY:0});
for(const mode of ['side-by-side','exploded','side-by-side','assembled']){
 views.set(mode);scene.updateMatrixWorld(true);
 assert.equal(views.mode,mode);
 if(mode==='side-by-side'){
  const boardBox=new THREE.Box3().setFromObject(board.children[0]);
  const panelBox=new THREE.Box3().setFromObject(panel);
  assert.ok(Math.abs(boardBox.min.y)<1e-8,'Board rests on floor');
  assert.ok(Math.abs(panelBox.min.y)<1e-8,'Panel rests on floor');
  assert.ok(panelBox.max.y-panelBox.min.y<2.001,'Panel lies flat');
  assert.ok(!boardBox.intersectsBox(panelBox),'Units do not overlap');
 }
 if(mode!=='assembled'){
  assert.ok(wire.geometry.parameters.path.isLineCurve3,'Cable is straight');
  const path=wire.geometry.parameters.path;
  const start=path.getPoint(0).applyMatrix4(wire.matrixWorld),end=path.getPoint(1).applyMatrix4(wire.matrixWorld);
  assert.ok(Math.abs(start.distanceTo(end)-originalLength)<.01,'Assembled cable length retained');
  const attached=views.transformPoint(originalAttachment.clone(),part);
  assert.ok(start.distanceTo(attached)<1e-8,'Cable remains attached to its component');
  const direction=end.clone().sub(start).normalize();
  assert.ok(plug.getWorldPosition(new THREE.Vector3()).distanceTo(end)<1e-8,'Unplugged connector follows free cable end');
  assert.ok(direction.distanceTo(mode==='side-by-side'?new THREE.Vector3(0,0,1):new THREE.Vector3(0,-1,0))<1e-8,'Cable points down from its component');
  const actual=new THREE.Box3().setFromObject(part);
  assert.ok(boxes.get('part').min.distanceTo(actual.min)<1e-8&&boxes.get('part').max.distanceTo(actual.max)<1e-8,'Selection bounds follow moved part');
 }
}
roots.forEach((root,i)=>root.matrixWorld.elements.forEach((n,j)=>assert.ok(Math.abs(n-originals[i].elements[j])<1e-8,'Assembly restores original matrix')));
plug.matrixWorld.elements.forEach((n,j)=>assert.ok(Math.abs(n-originalPlug.elements[j])<1e-8,'Plug restores original position'));
assert.equal(wire.geometry,originalWire,'Original cable routing restored');
assert.ok(boxes.get('part').equals(originalBox),'Selection bounds restored');
console.log('Assembly views: floor placement, flat panels, non-overlap, preserved cable lengths, unplugged connectors, cable direction, selection bounds and repeated restoration passed.');


// Unequal panels, long strips and small hardware: rotation must reduce waste
// while maintaining clearance, including when small parts fill cable-side voids.
const sizes=[[150,80],[130,55],[20,110],[20,110],[35,25],[35,25],[10,10],[10,10],[10,10],[60,20]];
const variants=sizes.map(([width,depth])=>[false,true].map(rotated=>({rotated,rectangles:[{x:0,z:0,width:rotated?depth:width,depth:rotated?width:depth}]})));
const packed=packFootprints(variants);
assert.ok(packed.some(p=>p.variant.rotated),'Quarter-turn rotations used to reduce waste');
assert.deepEqual(packFootprints(variants),packed,'Packing is deterministic');
const rectangles=packed.flatMap((p,index)=>p.variant.rectangles.map(r=>({...r,x:r.x+p.x,z:r.z+p.z,index})));
for(const a of rectangles)for(const b of rectangles){
 if(a.index>=b.index)continue;
 const separation=Math.max(b.x-a.x-a.width,a.x-b.x-b.width,b.z-a.z-a.depth,a.z-b.z-b.depth);
 assert.ok(separation>=6-1e-8,'Parts retain at least 6 mm clearance');
}
const packedArea=(Math.max(...rectangles.map(r=>r.x+r.width))-Math.min(...rectangles.map(r=>r.x)))*(Math.max(...rectangles.map(r=>r.z+r.depth))-Math.min(...rectangles.map(r=>r.z)));
assert.ok(packedArea<38000,'Mixed-size parts occupy a compact envelope');
const tailed=[{rectangles:[{x:0,z:0,width:100,depth:30},{x:0,z:30,width:8,depth:100}]}];
const square=[{rectangles:[{x:0,z:0,width:75,depth:75}]}];
const nested=packFootprints([tailed,square]);
const body=nested[0],small=nested[1];
assert.ok(small.x>body.x+8&&small.x+75<=body.x+100&&small.z>=body.z+30&&small.z+75<=body.z+130,'Small part nests beside a cable tail');
assert.deepEqual(packFootprints([]),[]);

const levelScene=new THREE.Scene();
const levelRoots=Array.from({length:16},(_,i)=>{
 const root=new THREE.Mesh(new THREE.BoxGeometry(30+i,4,22),material);
 root.position.set((i%4)*35,i*2,Math.floor(i/4)*30);levelScene.add(root);return root;
});
const levelViews=createAssemblyViews({scene:levelScene,roots:levelRoots,objects:new Map(),boxes:new Map(),floorY:0});
const originalLevelBoxes=levelRoots.map(root=>new THREE.Box3().setFromObject(root));
levelViews.set('exploded');
const levelBoxes=levelRoots.map(root=>new THREE.Box3().setFromObject(root));
assert.equal(new Set(levelBoxes.map(box=>box.min.y)).size,4,'Many parts share four exploded levels');
assert.ok(Math.max(...levelBoxes.map(box=>box.max.y))<160,'Exploded stack stays short');
for(const [i,a] of levelBoxes.entries())for(const b of levelBoxes.slice(i+1))assert.ok(!a.intersectsBox(b),'Exploded parts do not overlap');
console.log(`Compact packing: ${Math.round(packedArea)} mm², 90° rotations, cable-side nesting, clearances and four shared exploded levels passed.`);

// Explosion must preserve left/right, front/back and upper/lower membership.
const originalEnvelope=new THREE.Box3();
for(const box of originalLevelBoxes)originalEnvelope.union(box);
const middle=originalEnvelope.getCenter(new THREE.Vector3());
for(const [i,box] of levelBoxes.entries()){
 const before=originalLevelBoxes[i].getCenter(new THREE.Vector3()).sub(middle),after=box.getCenter(new THREE.Vector3()).sub(middle);
 for(const axis of ['x','y','z'])if(Math.abs(before[axis])>1e-8)assert.ok(before[axis]*after[axis]>0,`Explosion preserves ${axis} side`);
 for(const axis of ['x','z'])assert.ok(Math.abs(after[axis])>=Math.abs(before[axis])-1e-8,'Explosion moves outward from the centre');
}

// Five separately selectable electrodes, with different lead lengths, remain a
// single floor harness terminating at the original five pins of one rigid JST.
const harnessScene=new THREE.Scene(),touchObjects=new Map(),touchBoxes=new Map(),touchRoots=[],touchLeads=[];
const touchHarness=new THREE.Group();touchHarness.userData.assemblyHarness=true;harnessScene.add(touchHarness);
const sharedPlug=new THREE.Mesh(new THREE.BoxGeometry(11,3,4),material);sharedPlug.position.set(0,5,0);touchHarness.add(sharedPlug);
for(let i=0;i<5;i++){
 const ref=`TOUCH${i+1}`,root=new THREE.Group();root.name=ref;root.position.set((i-2)*28,20+i*4,-70-i*20);root.rotation.z=i*Math.PI/6;
 root.add(new THREE.Mesh(new THREE.CylinderGeometry(5,5,5,12),material));harnessScene.add(root);root.updateWorldMatrix(true,true);
 const attachment=new THREE.Vector3(8,-1,0).applyMatrix4(root.matrixWorld),free=new THREE.Vector3((i-2)*2,7,0);
 const lead=new THREE.Mesh(new THREE.TubeGeometry(new THREE.CatmullRomCurve3([free,free.clone().add(new THREE.Vector3(0,20,-30)),attachment]),48,.4,8),material);
 Object.assign(lead.userData,{assemblyWire:true,attachmentRef:ref,attachmentEnd:'end',harnessRef:'J13'});touchHarness.add(lead);
 touchLeads.push({lead,attachment,free,length:lead.geometry.parameters.path.getLength(),geometry:lead.geometry});touchObjects.set(ref,root);touchBoxes.set(ref,new THREE.Box3().setFromObject(root));touchRoots.push(root);
}
const touchViews=createAssemblyViews({scene:harnessScene,roots:[...touchRoots,touchHarness],objects:touchObjects,boxes:touchBoxes,floorY:0});
for(const arrangement of ['side-by-side','exploded','side-by-side']){
 touchViews.set(arrangement);
 const ends=[];
 for(const [i,w] of touchLeads.entries()){
  const path=w.lead.geometry.parameters.path,start=path.getPoint(0).applyMatrix4(w.lead.matrixWorld),end=path.getPoint(1).applyMatrix4(w.lead.matrixWorld);ends.push(end);
  assert.ok(start.distanceTo(touchViews.transformPoint(w.attachment.clone(),touchRoots[i]))<1e-8,'Each touch lead follows its own electrode');
  assert.ok(Math.abs(start.distanceTo(end)-w.length)<.03,'Touch fan retains assembled lead lengths');
 }
 if(arrangement==='side-by-side'){
  for(let i=1;i<5;i++)assert.ok(Math.abs(ends[i].distanceTo(ends[0])-touchLeads[i].free.distanceTo(touchLeads[0].free))<1e-8,'All touch leads terminate at one JST with preserved pin spacing');
  const actualTouchBoxes=touchRoots.map(root=>new THREE.Box3().setFromObject(root));
  for(const [i,a] of actualTouchBoxes.entries())for(const b of actualTouchBoxes.slice(i+1))assert.ok(!a.intersectsBox(b),'Grouped electrodes retain separate clearance');
 }
}
touchViews.set('assembled');
touchLeads.forEach(w=>assert.equal(w.lead.geometry,w.geometry,'Shared harness routing restores exactly'));
console.log('Centre-out explosion keeps original sides; five touch leads stay attached to their own buttons and one shared JST.');

// Manufacturer PHR dimensions and physical wire-entry ports.
for(const pins of [2,3,4,5]){
 const plug=makeJstPlug(pins,new THREE.Vector3(),0,`J${pins}`);
 assert.equal(plug.userData.jstPlug.width,2*(pins-1)+3.8);
 assert.equal(plug.userData.jstPlug.height,6.85);
 assert.equal(plug.userData.jstPlug.depth,4.5);
 const ports=plug.userData.jstPlug.ports.map(p=>new THREE.Vector3(...p));
 ports.slice(1).forEach((port,i)=>assert.equal(port.distanceTo(ports[i]),2,'JST 2.0 mm port pitch'));
}
const jstScene=new THREE.Scene(),jstObjects=new Map(),jstBoxes=new Map(),jstRoots=[],jstWires=[];
const cases=[['PJ3','J27',2],['PJ4','J25',2],['BAT1','J16',2],['SPK1','J10',2],['MATRIX','J9',3]];
for(const [index,[ref,connectorRef,pins]] of cases.entries()){
 const body=new THREE.Group();body.position.set(index*35,12,index*7);body.add(new THREE.Mesh(new THREE.BoxGeometry(15,8,12),material));jstScene.add(body);body.updateMatrixWorld(true);
 jstObjects.set(ref,body);jstBoxes.set(ref,new THREE.Box3().setFromObject(body));jstRoots.push(body);
 const harness=new THREE.Group();harness.userData.assemblyHarness=true;jstScene.add(harness);jstRoots.push(harness);
 const plug=makeJstPlug(pins,new THREE.Vector3(index*12,5.1,70),index%2*Math.PI/2,connectorRef);harness.add(plug);plug.updateWorldMatrix(true,true);
 for(let pin=0;pin<pins;pin++){
  const free=new THREE.Vector3(...plug.userData.jstPlug.ports[pin]).applyMatrix4(plug.matrixWorld);
  const attachment=new THREE.Vector3(pin*2-1,-1+pin,2).applyMatrix4(body.matrixWorld);
  const line=new THREE.Mesh(new THREE.TubeGeometry(new THREE.CatmullRomCurve3([free,free.clone().add(new THREE.Vector3(3,10,-10)),attachment.clone().add(new THREE.Vector3(-3,12,8)),attachment]),48,.4,8),material);
  Object.assign(line.userData,{assemblyWire:true,attachmentRef:ref,attachmentEnd:'end',connectorRef,connectorPin:pin+1});harness.add(line);jstWires.push({line,plug,body,attachment,pin});
 }
}
const jstViews=createAssemblyViews({scene:jstScene,roots:jstRoots,objects:jstObjects,boxes:jstBoxes,floorY:0});
for(const w of jstWires)w.length=w.line.geometry.parameters.path.getLength();
for(const arrangement of ['side-by-side','exploded','side-by-side','assembled']){
 jstViews.set(arrangement);
 for(const w of jstWires){
  const curve=w.line.geometry.parameters.path,point=curve.getPoint(0).applyMatrix4(w.line.matrixWorld),end=curve.getPoint(1).applyMatrix4(w.line.matrixWorld);
  const port=new THREE.Vector3(...w.plug.userData.jstPlug.ports[w.pin]).applyMatrix4(w.plug.matrixWorld);
  assert.ok((arrangement==='assembled'?end:point).distanceTo(jstViews.transformPoint(w.attachment.clone(),w.body))<1e-6,'Lead solder end follows its own component');
  assert.ok((arrangement==='assembled'?point:end).distanceTo(port)<1e-5,`${w.line.userData.attachmentRef} lead enters the actual JST wire port`);
  assert.ok(Math.abs(curve.getLength()-w.length)<.2,'JST-connected leads retain their cable lengths');
 }
}
console.log('JST PHR-2/3/4/5 geometry, rigid port connections for PJ3/PJ4/battery/speaker/matrix and cable lengths passed.');

const {separateTeensy}=await import(await moduleData('teensy-assembly.js'));
const ts=new THREE.Scene(),carrier=new THREE.Group(),module=new THREE.Group();ts.add(carrier);carrier.position.set(30,4,-12);carrier.rotation.x=Math.PI;
module.name='U6';module.position.set(10,8,7);module.add(new THREE.Mesh(new THREE.BoxGeometry(60,2,18),material));carrier.add(module);
for(let row=0;row<2;row++){const header=new THREE.Group();header.userData.teensyHeader=true;const pins=new THREE.InstancedMesh(new THREE.BoxGeometry(.64,8,.64),material,24);
 for(let pin=0;pin<24;pin++)pins.setMatrixAt(pin,new THREE.Matrix4().makeTranslation(pin*2.54,0,0));
 header.add(pins);header.position.z=row?-7.62:7.62;module.add(header);}
const to=new Map([['U6',module]]),tb=new Map(),tp=[],tr=new Map(),pick=[];
for(let i=0;i<4;i++){const ref=`J${28+i}`,socket=new THREE.Mesh(new THREE.BoxGeometry(30,4,2.54),material);socket.position.set(i%2*30,2,Math.floor(i/2)*15.24);carrier.add(socket);to.set(ref,socket);}
ts.updateMatrixWorld(true);
const before=new Map([...to].map(([ref,node])=>[ref,node.matrixWorld.clone()]));
const separated=separateTeensy({scene:ts,objects:to,boxes:tb,pickMeshes:pick,parts:tp,byRef:tr});
assert.equal(separated.roots.length,7,'Teensy, two male rows, and four female sockets are independent units');assert.equal(separated.hardware.length,6);
for(const [ref,matrix] of before){assert.equal(to.get(ref).parent,ts);matrix.elements.forEach((value,i)=>assert.ok(Math.abs(value-to.get(ref).matrixWorld.elements[i])<1e-8,'Assembled Teensy/socket placement is unchanged'));}
assert.ok(to.has('U6.HEADER1')&&to.has('U6.HEADER2'));
console.log('Independent Teensy, two header rows and all four 1×12 sockets preserve their assembled transforms.');

const headerViews=createAssemblyViews({scene:ts,roots:[carrier,...separated.roots],objects:to,boxes:tb,floorY:0});
for(const mode of ['side-by-side','assembled','side-by-side']){
 headerViews.set(mode);
 if(mode==='assembled')continue;
 const all=[carrier,...separated.roots].map(root=>new THREE.Box3().setFromObject(root)).filter(box=>!box.isEmpty());
 for(const ref of ['U6.HEADER1','U6.HEADER2']){
  const node=to.get(ref),box=new THREE.Box3().setFromObject(node),size=box.getSize(new THREE.Vector3());
  assert.ok(size.y<1,'Header contacts lie flat after a 90 degree rotation');
  assert.ok(Math.max(size.x,size.z)>58,'Packing includes all 24 instanced contacts');
  for(const other of all)if(other.min.distanceTo(box.min)>1e-6)assert.ok(!box.intersectsBox(other),'Full header row clears neighbouring floor components');
 }
}
console.log('Both instanced Teensy header rows lie flat and clear all neighbouring floor parts.');
