import { fitJstHarness, leadCurve } from './jst-harness.js';
import { bindJstHarnesses } from './jst-ph.js';
import * as THREE from 'three';

// Raster nesting fills the space beside thin cable tails as well as ordinary
// rectangular gaps. Try several sheet widths, retaining the smallest envelope.
export function packFootprints(items,{gap=6,cell=3}={}){
 if(!items.length)return [];
 const shapes=items.map((item,index)=>item.map(variant=>{
  const rectangles=variant.rectangles;
  const minX=Math.min(...rectangles.map(r=>r.x))-gap/2,minZ=Math.min(...rectangles.map(r=>r.z))-gap/2;
  const width=Math.ceil((Math.max(...rectangles.map(r=>r.x+r.width))+gap/2-minX)/cell);
  const depth=Math.ceil((Math.max(...rectangles.map(r=>r.z+r.depth))+gap/2-minZ)/cell);
  const rows=Array(depth).fill(0n);
  for(const r of rectangles){
   const x0=Math.max(0,Math.floor((r.x-gap/2-minX)/cell)),x1=Math.min(width,Math.ceil((r.x+r.width+gap/2-minX)/cell));
   const z0=Math.max(0,Math.floor((r.z-gap/2-minZ)/cell)),z1=Math.min(depth,Math.ceil((r.z+r.depth+gap/2-minZ)/cell));
   const mask=((1n<<BigInt(x1-x0))-1n)<<BigInt(x0);
   for(let z=z0;z<z1;z++)rows[z]|=mask;
  }
  const occupied=rows.map((mask,z)=>({mask,z})).filter(r=>r.mask).sort((a,b)=>a.mask>b.mask?-1:1);
  const area=rows.reduce((sum,row)=>sum+row.toString(2).replaceAll('0','').length,0);
  return {variant,index,minX,minZ,width,depth,rows,occupied,area};
 }));
 const area=shapes.reduce((sum,variants)=>sum+Math.min(...variants.map(v=>v.area)),0);
 const minimumWidth=Math.max(...shapes.map(variants=>Math.min(...variants.map(v=>v.width))));
 const orders=[
  [...shapes].sort((a,b)=>b[0].width*b[0].depth-a[0].width*a[0].depth),
  [...shapes].sort((a,b)=>b[0].area-a[0].area),
 ];
 let best;
 for(const ordered of orders)for(const factor of [.85,1,1.2,1.45,1.75]){
  const sheetWidth=Math.max(minimumWidth,Math.ceil(Math.sqrt(area)*factor)),occupied=[];
  let usedWidth=0,usedDepth=0;
  const result=[];
  for(const variants of ordered){
   let placement;
   for(const shape of variants){
    if(shape.width>sheetWidth)continue;
    const shifts=Array.from({length:sheetWidth-shape.width+1},(_,x)=>shape.occupied.map(r=>({z:r.z,mask:r.mask<<BigInt(x)})));
    search:for(let z=0;z<=usedDepth;z++){
     if(placement&&Math.max(usedDepth,z+shape.depth)>placement.height)break;
     for(let x=0;x<shifts.length;x++){
      if(shifts[x].some(row=>((occupied[z+row.z]||0n)&row.mask)!==0n))continue;
      const height=Math.max(usedDepth,z+shape.depth);
      if(!placement||height<placement.height||height===placement.height&&(z<placement.z||z===placement.z&&x<placement.x))placement={shape,x,z,height};
      break search;
     }
    }
   }
   const {shape,x,z}=placement;
   for(let row=0;row<shape.depth;row++)occupied[z+row]=(occupied[z+row]||0n)|(shape.rows[row]<<BigInt(x));
   usedWidth=Math.max(usedWidth,x+shape.width);usedDepth=Math.max(usedDepth,z+shape.depth);
   result[shape.index]={variant:shape.variant,x:x*cell-shape.minX,z:z*cell-shape.minZ};
  }
  const aspect=usedWidth/usedDepth;
  const score=usedWidth*usedDepth*(1+.08*Math.abs(Math.log(aspect)));
  if(!best||score<best.score)best={score,result,width:usedWidth*cell,depth:usedDepth*cell};
 }
 return best.result.map(p=>({...p,x:p.x-best.width/2,z:p.z-best.depth/2}));
}

// Keep each part in its original quadrant while separating shared height levels.
export function explodeFromCentre(units){
 const envelope=new THREE.Box3();for(const u of units)envelope.union(u.box);
 const middle=envelope.getCenter(new THREE.Vector3());
 const centers=units.map(u=>u.box.getCenter(new THREE.Vector3()));
 const min=Math.min(...centers.map(p=>p.y)),max=Math.max(...centers.map(p=>p.y));
 const bands=Array.from({length:4},()=>[]);
 units.forEach((u,i)=>{const y=centers[i].y;const band=y<middle.y?(y<(min+middle.y)/2?0:1):(y<(max+middle.y)/2?2:3);bands[band].push({unit:u,center:centers[i]});});
 const result=new Map();
 const spacing=Math.max(...units.map(u=>u.box.max.y-u.box.min.y))+40;
 for(const [level,entries] of bands.entries()){
  const positions=entries.map(({unit,center})=>({unit,center,target:new THREE.Vector3(middle.x+(center.x-middle.x)*1.6,middle.y+(level-1.5)*spacing,middle.z+(center.z-middle.z)*1.6)}));
  // Resolve same-level overlaps by moving the outer part farther out, never
  // exchanging left/right or front/back sides in order to fill a packing slot.
  for(let pass=0;pass<units.length*2;pass++){
   let changed=false;
   for(let i=0;i<positions.length;i++)for(let j=i+1;j<positions.length;j++){
    const a=positions[i],b=positions[j];
    const boxA=a.unit.box.clone().translate(a.target.clone().sub(a.center)).expandByScalar(7);
    const boxB=b.unit.box.clone().translate(b.target.clone().sub(b.center)).expandByScalar(7);
    const dx=Math.min(boxA.max.x,boxB.max.x)-Math.max(boxA.min.x,boxB.min.x);
    const dz=Math.min(boxA.max.z,boxB.max.z)-Math.max(boxA.min.z,boxB.min.z);
    if(dx<=0||dz<=0)continue;
    const axis=dx<dz?'x':'z',distance=(axis==='x'?dx:dz)+.1;
    const oa=a.center[axis]-middle[axis],ob=b.center[axis]-middle[axis];
    if(oa*ob<0){a.target[axis]+=Math.sign(oa)*distance/2;b.target[axis]+=Math.sign(ob)*distance/2;}
    else{
     const outer=Math.abs(oa)>Math.abs(ob)?a:b;
     outer.target[axis]+=(Math.sign(outer.center[axis]-middle[axis])||1)*distance;
    }
    changed=true;
   }
   if(!changed)break;
  }
  for(const p of positions)result.set(p.unit,p.target.clone().sub(p.center));
 }
 return result;
}

// Move mechanical units, retaining soldered components on their PCB. Store the
// original matrices and geometries so returning to Assembled is lossless.
export function createAssemblyViews({scene,roots,objects,boxes,floorY}){
 scene.updateMatrixWorld(true);
 bindJstHarnesses(roots);
 const wires=[];
 for(const root of roots)root.traverse(mesh=>{
  if(mesh.userData.assemblyWire){
   const geometry=mesh.geometry,path=geometry.parameters.path;
   wires.push({mesh,geometry,connector:mesh.jstConnector,start:path.getPoint(0).applyMatrix4(mesh.matrixWorld),end:path.getPoint(1).applyMatrix4(mesh.matrixWorld)});
  }
 });
 function solidBox(root,transform=new THREE.Matrix4()){
  const box=new THREE.Box3();
  if(root.userData.assemblyHarness)return box;
  root.traverse(mesh=>{
   if(!mesh.geometry||mesh.userData.assemblyWire)return;
   for(let p=mesh;p&&p!==root;p=p.parent)if(p.userData.assemblyHarness)return;
   // Instanced pin rows extend far beyond the single pin geometry.
   // Reserve every contact when packing, including the solder domes.
   const geometry=mesh.isInstancedMesh?mesh:mesh.geometry;
   geometry.computeBoundingBox();box.union(geometry.boundingBox.clone().applyMatrix4(transform.clone().multiply(mesh.matrixWorld)));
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
  wire.harness=harness;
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
  const candidates=wires.filter(w=>(node.userData.jstPlug?w.connector===node:w.harness===node.parent)&&(!node.userData.attachmentRef||w.mesh.userData.attachmentRef===node.userData.attachmentRef));
  const wire=candidates.reduce((best,w)=>Math.min(w.start.distanceTo(center),w.end.distanceTo(center))<Math.min(best.start.distanceTo(center),best.end.distanceTo(center))?w:best,candidates[0]);
  if(!wire)return;
  fittings.push({node,box,world:node.matrixWorld.clone(),wire,attached:wire.attachment.distanceTo(center)<wire.free.distanceTo(center)});
 });
 const connectorFamilies=new Map();
 for(const w of wires)if(w.connector){if(!connectorFamilies.has(w.connector))connectorFamilies.set(w.connector,[]);connectorFamilies.get(w.connector).push(w);}
 const connectorFittings=new Map(fittings.filter(f=>f.node.userData.jstPlug).map(f=>[f.node,f]));
 // The five touch electrodes and their single J13 plug form one floor item.
 const touchWires=wires.filter(w=>w.mesh.userData.harnessRef==='J13');
 let touchBundle=null;
 if(touchWires.length===5&&new Set(touchWires.map(w=>w.unit)).size===5){
  const freeCenter=touchWires.reduce((p,w)=>p.add(w.free),new THREE.Vector3()).multiplyScalar(1/5);
  const connector=new THREE.Matrix4().makeTranslation(0,6,0).multiply(new THREE.Matrix4().makeRotationX(-Math.PI/2)).multiply(new THREE.Matrix4().makeTranslation(...freeCenter.clone().negate().toArray()));
  const members=new Map(),bounds=new THREE.Box3(),rectangles=[];
  touchWires.sort((a,b)=>a.mesh.userData.attachmentRef.localeCompare(b.mesh.userData.attachmentRef));
  for(const [index,w] of touchWires.entries()){
   const u=w.unit,center=u.box.getCenter(new THREE.Vector3());
   const rotation=new THREE.Matrix4().makeRotationFromQuaternion(u.root.getWorldQuaternion(new THREE.Quaternion()).invert());
   const around=new THREE.Matrix4().makeTranslation(...center.toArray()).multiply(rotation).multiply(new THREE.Matrix4().makeTranslation(...center.clone().negate().toArray()));
   const box=solidBox(u.root,around).translate(center.clone().negate());
   const localAttachment=w.attachment.clone().applyMatrix4(around).sub(center),free=w.free.clone().applyMatrix4(connector);
   const dx=Math.max(-w.length*.65,Math.min(w.length*.65,(index-2)*24));
   const y=-box.min.y+localAttachment.y,dy=y-free.y;
   const attachment=new THREE.Vector3(free.x+dx,y,free.z-Math.sqrt(Math.max(0,w.length*w.length-dx*dx-dy*dy)));
   const target=attachment.clone().sub(localAttachment);
   const delta=new THREE.Matrix4().makeTranslation(...target.toArray()).multiply(rotation).multiply(new THREE.Matrix4().makeTranslation(...center.clone().negate().toArray()));
   members.set(u,delta);const solid=solidBox(u.root,delta);bounds.union(solid);
   rectangles.push({x:solid.min.x,z:solid.min.z,width:solid.max.x-solid.min.x,depth:solid.max.z-solid.min.z});
   rectangles.push({x:Math.min(attachment.x,free.x)-4,z:Math.min(attachment.z,free.z)-4,width:Math.abs(attachment.x-free.x)+8,depth:Math.abs(attachment.z-free.z)+8});
  }
  for(const f of fittings.filter(f=>!f.attached&&touchWires.includes(f.wire))){
   const plug=f.box.clone().applyMatrix4(connector);bounds.union(plug);
   rectangles.push({x:plug.min.x,z:plug.min.z,width:plug.max.x-plug.min.x,depth:plug.max.z-plug.min.z});
  }
  touchBundle={members,connector,variant:{rotation:new THREE.Matrix4(),bounds,rectangles}};
 }
 let mode='assembled';
 function set(next){
  mode=next;
  for(const u of units){u.root.matrix.copy(u.matrix);u.root.matrix.decompose(u.root.position,u.root.quaternion,u.root.scale);u.delta.identity();}
  scene.updateMatrixWorld(true);
  const ordered=[...units].sort((a,b)=>a.box.getCenter(new THREE.Vector3()).y-b.box.getCenter(new THREE.Vector3()).y);
  const placements=new Map();
  if(next==='side-by-side'){
   const floorUnits=ordered.filter(u=>!touchBundle?.members.has(u));if(touchBundle)floorUnits.push(touchBundle);
   const variants=floorUnits.map(u=>{
    if(u===touchBundle)return [u.variant];
    const center=u.box.getCenter(new THREE.Vector3()),flat=new THREE.Matrix4();
    if(u.root.userData.teensyHeader)flat.makeRotationX(Math.PI/2);
    else if(!u.root.matrixAutoUpdate){
     const normal=new THREE.Vector3(0,0,1).transformDirection(u.world);
     flat.makeRotationFromQuaternion(new THREE.Quaternion().setFromUnitVectors(normal,new THREE.Vector3(0,1,0)));
    }else if(u.root.scale.x===1000&&u.world.elements[5]<0)flat.makeRotationX(Math.PI);
    return [0,1,2,3].map(turn=>{
     const rotation=new THREE.Matrix4().makeRotationY(turn*Math.PI/2).multiply(flat);
     const around=new THREE.Matrix4().makeTranslation(...center.toArray()).multiply(rotation).multiply(new THREE.Matrix4().makeTranslation(...center.clone().negate().toArray()));
     const bounds=solidBox(u.root,around).translate(center.clone().negate());
     const canonical=new THREE.Matrix4().makeTranslation(0,-bounds.min.y,0).multiply(rotation).multiply(new THREE.Matrix4().makeTranslation(...center.clone().negate().toArray()));
     const connectors=new Map();
     for(const [connector,family] of connectorFamilies){
      if(!family.every(w=>w.unit===u))continue;
      const fitting=connectorFittings.get(connector);if(!fitting)continue;
      connectors.set(connector,fitJstHarness(family,family.map(w=>w.attachment.clone().applyMatrix4(canonical)),fitting.world,fitting.box,0));
     }
     const rectangles=[{x:bounds.min.x,z:bounds.min.z,width:bounds.max.x-bounds.min.x,depth:bounds.max.z-bounds.min.z}];
     for(const w of wires.filter(w=>w.unit===u)){
      const attachment=w.attachment.clone().applyMatrix4(canonical);
      const end=connectors.has(w.connector)?w.free.clone().applyMatrix4(connectors.get(w.connector)):attachment.clone().add(new THREE.Vector3(0,0,w.length));
      const curve=leadCurve(attachment,end,w.length);
      const envelope=new THREE.Box3().setFromPoints(curve.getPoints(24)).expandByScalar(4);
      rectangles.push({x:envelope.min.x,z:envelope.min.z,width:envelope.max.x-envelope.min.x,depth:envelope.max.z-envelope.min.z});
     }
     for(const f of fittings.filter(f=>f.wire.unit===u)){
      let transform=connectors.get(f.node)||canonical;
      if(!f.attached&&!connectors.has(f.node)){
       const end=f.wire.attachment.clone().applyMatrix4(canonical).add(new THREE.Vector3(0,0,f.wire.length));
       transform=new THREE.Matrix4().makeTranslation(...end.toArray())
        .multiply(new THREE.Matrix4().makeRotationFromQuaternion(new THREE.Quaternion().setFromUnitVectors(f.wire.freeDirection,new THREE.Vector3(0,0,1))))
        .multiply(new THREE.Matrix4().makeTranslation(...f.wire.free.clone().negate().toArray()));
      }
      const plug=f.box.clone().applyMatrix4(transform);
      rectangles.push({x:plug.min.x,z:plug.min.z,width:plug.max.x-plug.min.x,depth:plug.max.z-plug.min.z});
     }
     return {rotation,bounds,rectangles,connectors};
    });
   });
   const packed=packFootprints(variants);
   floorUnits.forEach((u,i)=>placements.set(u,packed[i]));
  }else if(next==='exploded'){
   const exploded=explodeFromCentre(ordered);
   for(const [u,delta] of exploded)placements.set(u,delta);

  }
  for(const u of ordered){
   const center=u.box.getCenter(new THREE.Vector3());
   if(next==='exploded'){
    const p=placements.get(u);u.delta.makeTranslation(...p.toArray());
   }else if(next==='side-by-side'&&touchBundle?.members.has(u)){
    const p=placements.get(touchBundle);u.delta.makeTranslation(p.x,floorY,p.z).multiply(touchBundle.members.get(u));
   }else if(next==='side-by-side'){
    const p=placements.get(u);
    const target=new THREE.Vector3(p.x,floorY-p.variant.bounds.min.y,p.z);
    u.delta.makeTranslation(...target.toArray()).multiply(p.variant.rotation).multiply(new THREE.Matrix4().makeTranslation(...center.clone().negate().toArray()));
   }
   const world=u.delta.clone().multiply(u.world);
   u.root.matrix.copy(u.root.parent.matrixWorld.clone().invert().multiply(world));
   u.root.matrix.decompose(u.root.position,u.root.quaternion,u.root.scale);
  }
  scene.updateMatrixWorld(true);
  const connectorTransforms=new Map();
  if(next==='side-by-side'){
   for(const [u,p] of placements){
    const translation=new THREE.Matrix4().makeTranslation(p.x,floorY,p.z);
    if(u===touchBundle){for(const w of touchWires)if(w.connector)connectorTransforms.set(w.connector,translation.clone().multiply(touchBundle.connector));}
    else for(const [connector,delta] of p.variant.connectors)connectorTransforms.set(connector,translation.clone().multiply(delta));
   }
  }else if(next==='exploded'){
   for(const [connector,family] of connectorFamilies){
    if(!family.every(w=>w.unit===family[0].unit))continue;
    const fitting=connectorFittings.get(connector);if(!fitting)continue;
    connectorTransforms.set(connector,fitJstHarness(family,family.map(w=>w.attachment.clone().applyMatrix4(w.unit.delta)),fitting.world,fitting.box,null,true));
   }
  }
  const direction=next==='side-by-side'?new THREE.Vector3(0,0,1):new THREE.Vector3(0,-1,0);
  for(const w of wires){
   if(w.mesh.geometry!==w.geometry)w.mesh.geometry.dispose();
   if(next==='assembled'){w.mesh.geometry=w.geometry;continue;}
   const start=w.attachment.clone().applyMatrix4(w.unit.delta),end=start.clone().addScaledVector(direction,w.length);
   const touch=next==='side-by-side'&&touchBundle&&touchWires.includes(w);
   if(connectorTransforms.has(w.connector)){w.freeTransform=connectorTransforms.get(w.connector);end.copy(w.free).applyMatrix4(w.freeTransform);}
   else if(touch){const p=placements.get(touchBundle);w.freeTransform=new THREE.Matrix4().makeTranslation(p.x,floorY,p.z).multiply(touchBundle.connector);end.copy(w.free).applyMatrix4(w.freeTransform);}
   else w.freeTransform=new THREE.Matrix4().makeTranslation(...end.toArray())
    .multiply(new THREE.Matrix4().makeRotationFromQuaternion(new THREE.Quaternion().setFromUnitVectors(w.freeDirection,direction)))
    .multiply(new THREE.Matrix4().makeTranslation(...w.free.clone().negate().toArray()));
   const inverse=w.mesh.matrixWorld.clone().invert();
   const {radius,radialSegments}=w.geometry.parameters;
   const curve=leadCurve(start,end,w.length);
   const localCurve=curve.isLineCurve3?new THREE.LineCurve3(start.clone().applyMatrix4(inverse),end.clone().applyMatrix4(inverse)):new THREE.CatmullRomCurve3(curve.getPoints(64).map(p=>p.applyMatrix4(inverse)));
   w.mesh.geometry=new THREE.TubeGeometry(localCurve,64,radius,radialSegments,false);
  }
  for(const f of fittings){
   const delta=next==='assembled'?new THREE.Matrix4():connectorTransforms.get(f.node)||(f.attached?f.wire.unit.delta:f.wire.freeTransform);
   f.node.matrix.copy(f.node.parent.matrixWorld.clone().invert().multiply(delta).multiply(f.world));
   f.node.matrix.decompose(f.node.position,f.node.quaternion,f.node.scale);
  }
  scene.updateMatrixWorld(true);
  for(const [ref,node] of objects){
   const unit=owner(node),original=originalBoxes.get(ref);
   if(original)boxes.set(ref,original.clone().applyMatrix4(unit?.delta||new THREE.Matrix4()));
  }
 }
 return {set,bounds:()=>{const box=new THREE.Box3();for(const root of roots)box.expandByObject(root);return box;},get mode(){return mode;},transformPoint:(p,node)=>p.applyMatrix4(owner(node)?.delta||new THREE.Matrix4())};
}
