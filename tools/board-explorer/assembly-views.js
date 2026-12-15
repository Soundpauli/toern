import * as THREE from 'three';

// Move mechanical units, retaining soldered components on their PCB. Store the
// original matrices and geometries so returning to Assembled is lossless.
export function createAssemblyViews({scene,roots,objects,boxes,floorY}){
 scene.updateMatrixWorld(true);
 const wires=[];
 for(const root of roots)root.traverse(mesh=>{
  if(mesh.userData.assemblyWire){
   const geometry=mesh.geometry,path=geometry.parameters.path;
   wires.push({mesh,geometry,start:path.getPoint(0).applyMatrix4(mesh.matrixWorld),end:path.getPoint(1).applyMatrix4(mesh.matrixWorld)});
  }
 });
 function solidBox(root,transform=new THREE.Matrix4()){
  const box=new THREE.Box3();
  if(root.userData.assemblyHarness)return box;
  root.traverse(mesh=>{
   if(!mesh.geometry||mesh.userData.assemblyWire)return;
   for(let p=mesh;p&&p!==root;p=p.parent)if(p.userData.assemblyHarness)return;
   mesh.geometry.computeBoundingBox();box.union(mesh.geometry.boundingBox.clone().applyMatrix4(transform.clone().multiply(mesh.matrixWorld)));
  });
  return box;
 }
 const units=roots.map(root=>({root,matrix:root.matrix.clone(),world:root.matrixWorld.clone(),box:solidBox(root),delta:new THREE.Matrix4()})).filter(u=>!u.box.isEmpty());
 const originalBoxes=new Map([...boxes].map(([ref,box])=>[ref,box.clone()]));
 const owner=node=>units.find(u=>{for(let p=node;p;p=p.parent)if(p===u.root)return true;return false;});
 const nearest=p=>units.reduce((best,u)=>u.box.distanceToPoint(p)<best.box.distanceToPoint(p)?u:best,units[0]);
 for(const wire of wires){
  const mesh=wire.mesh;
  let attachmentEnd=mesh.userData.attachmentEnd;
  let harness=mesh.parent;
  while(harness&&!harness.userData.assemblyHarness)harness=harness.parent;
  if(!attachmentEnd)attachmentEnd=harness?.name==='BAT1_CABLE'||mesh.userData.attachmentRef==='SPK1'?'start':'end';
  wire.attachment=attachmentEnd==='start'?wire.start:wire.end;
  wire.free=attachmentEnd==='start'?wire.end:wire.start;
  wire.unit=owner(objects.get(mesh.userData.attachmentRef))||owner(harness)||nearest(wire.attachment);
  // Measure in world millimetres, including any CAD scale on the mesh.
  const points=wire.geometry.parameters.path.getPoints(512).map(p=>p.applyMatrix4(mesh.matrixWorld));
  wire.length=points.slice(1).reduce((sum,p,i)=>sum+p.distanceTo(points[i]),0);
  const tangent=wire.geometry.parameters.path.getTangent(attachmentEnd==='start'?1:0).transformDirection(mesh.matrixWorld);
  wire.freeDirection=tangent.multiplyScalar(attachmentEnd==='start'?1:-1);
 }
 const fittings=[];
 for(const root of roots)root.traverse(node=>{
  if(!node.parent?.userData.assemblyHarness||node.userData.assemblyWire)return;
  const box=new THREE.Box3().setFromObject(node);if(box.isEmpty())return;
  const center=box.getCenter(new THREE.Vector3());
  const wire=wires.reduce((best,w)=>Math.min(w.start.distanceTo(center),w.end.distanceTo(center))<Math.min(best.start.distanceTo(center),best.end.distanceTo(center))?w:best,wires[0]);
  fittings.push({node,world:node.matrixWorld.clone(),wire,attached:wire.attachment.distanceTo(center)<wire.free.distanceTo(center)});
 });
 let mode='assembled';
 function set(next){
  mode=next;
  for(const u of units){u.root.matrix.copy(u.matrix);u.root.matrix.decompose(u.root.position,u.root.quaternion,u.root.scale);u.delta.identity();}
  scene.updateMatrixWorld(true);
  const ordered=[...units].sort((a,b)=>a.box.getCenter(new THREE.Vector3()).y-b.box.getCenter(new THREE.Vector3()).y);
  const placements=new Map();
  if(next==='side-by-side'){
   for(const u of ordered){
    const center=u.box.getCenter(new THREE.Vector3()),rotation=new THREE.Matrix4();
    if(!u.root.matrixAutoUpdate){
     const normal=new THREE.Vector3(0,0,1).transformDirection(u.world);
     rotation.makeRotationFromQuaternion(new THREE.Quaternion().setFromUnitVectors(normal,new THREE.Vector3(0,1,0)));
    }else if(u.root.scale.x===1000&&u.world.elements[5]<0)rotation.makeRotationX(Math.PI);
    const around=new THREE.Matrix4().makeTranslation(...center.toArray()).multiply(rotation).multiply(new THREE.Matrix4().makeTranslation(...center.clone().negate().toArray()));
    const bounds=solidBox(u.root,around).translate(center.clone().negate()),footprint=bounds.clone();
    for(const w of wires.filter(w=>w.unit===u)){
     const attachment=w.attachment.clone().applyMatrix4(around).sub(center);
     footprint.expandByPoint(attachment);footprint.expandByPoint(attachment.clone().add(new THREE.Vector3(0,0,w.length+10)));
    }
    placements.set(u,{rotation,bounds,footprint,width:Math.max(28,footprint.max.x-footprint.min.x),depth:Math.max(24,footprint.max.z-footprint.min.z)});
   }
   const width=Math.max(...[...placements.values()].map(p=>p.width),Math.sqrt([...placements.values()].reduce((area,p)=>area+(p.width+20)*(p.depth+20),0))*1.3);
   let x=0,z=0,rowDepth=0;
   for(const p of placements.values()){
    if(x&&x+p.width>width){x=0;z+=rowDepth+20;rowDepth=0;}
    p.x=x+p.width/2;p.z=z+p.depth/2;x+=p.width+20;rowDepth=Math.max(rowDepth,p.depth);
   }
   for(const p of placements.values()){p.x-=width/2;p.z-=(z+rowDepth)/2;}
  }
  for(const [index,u] of ordered.entries()){
   const center=u.box.getCenter(new THREE.Vector3());
   if(next==='exploded'){
    u.delta.makeTranslation(0,index*24,0);
   }else if(next==='side-by-side'){
    const p=placements.get(u);
    const offset=p.footprint.getCenter(new THREE.Vector3());
    const target=new THREE.Vector3(p.x-offset.x,floorY-p.bounds.min.y,p.z-offset.z);
    u.delta.makeTranslation(...target.toArray()).multiply(p.rotation).multiply(new THREE.Matrix4().makeTranslation(...center.clone().negate().toArray()));
   }
   const world=u.delta.clone().multiply(u.world);
   u.root.matrix.copy(u.root.parent.matrixWorld.clone().invert().multiply(world));
   u.root.matrix.decompose(u.root.position,u.root.quaternion,u.root.scale);
  }
  scene.updateMatrixWorld(true);
  const direction=next==='side-by-side'?new THREE.Vector3(0,0,1):new THREE.Vector3(0,-1,0);
  for(const w of wires){
   if(w.mesh.geometry!==w.geometry)w.mesh.geometry.dispose();
   if(next==='assembled'){w.mesh.geometry=w.geometry;continue;}
   const start=w.attachment.clone().applyMatrix4(w.unit.delta),end=start.clone().addScaledVector(direction,w.length);
   w.freeTransform=new THREE.Matrix4().makeTranslation(...end.toArray())
    .multiply(new THREE.Matrix4().makeRotationFromQuaternion(new THREE.Quaternion().setFromUnitVectors(w.freeDirection,direction)))
    .multiply(new THREE.Matrix4().makeTranslation(...w.free.clone().negate().toArray()));
   const inverse=w.mesh.matrixWorld.clone().invert();
   const {radius,radialSegments}=w.geometry.parameters;
   w.mesh.geometry=new THREE.TubeGeometry(new THREE.LineCurve3(start.applyMatrix4(inverse),end.applyMatrix4(inverse)),1,radius,radialSegments,false);
  }
  for(const f of fittings){
   const delta=next==='assembled'?new THREE.Matrix4():f.attached?f.wire.unit.delta:f.wire.freeTransform;
   f.node.matrix.copy(f.node.parent.matrixWorld.clone().invert().multiply(delta).multiply(f.world));
   f.node.matrix.decompose(f.node.position,f.node.quaternion,f.node.scale);
  }
  scene.updateMatrixWorld(true);
  for(const [ref,node] of objects){
   const unit=owner(node),original=originalBoxes.get(ref);
   if(original)boxes.set(ref,original.clone().applyMatrix4(unit?.delta||new THREE.Matrix4()));
  }
 }
 return {set,get mode(){return mode;},transformPoint:(p,node)=>p.applyMatrix4(owner(node)?.delta||new THREE.Matrix4())};
}
