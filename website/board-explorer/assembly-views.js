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
  fittings.push({node,box,world:node.matrixWorld.clone(),wire,attached:wire.attachment.distanceTo(center)<wire.free.distanceTo(center)});
 });
 let mode='assembled';
 function set(next){
  mode=next;
  for(const u of units){u.root.matrix.copy(u.matrix);u.root.matrix.decompose(u.root.position,u.root.quaternion,u.root.scale);u.delta.identity();}
  scene.updateMatrixWorld(true);
  const ordered=[...units].sort((a,b)=>a.box.getCenter(new THREE.Vector3()).y-b.box.getCenter(new THREE.Vector3()).y);
  const placements=new Map();
  if(next==='side-by-side'){
   const variants=ordered.map(u=>{
    const center=u.box.getCenter(new THREE.Vector3()),flat=new THREE.Matrix4();
    if(!u.root.matrixAutoUpdate){
     const normal=new THREE.Vector3(0,0,1).transformDirection(u.world);
     flat.makeRotationFromQuaternion(new THREE.Quaternion().setFromUnitVectors(normal,new THREE.Vector3(0,1,0)));
    }else if(u.root.scale.x===1000&&u.world.elements[5]<0)flat.makeRotationX(Math.PI);
    return [0,1,2,3].map(turn=>{
     const rotation=new THREE.Matrix4().makeRotationY(turn*Math.PI/2).multiply(flat);
     const around=new THREE.Matrix4().makeTranslation(...center.toArray()).multiply(rotation).multiply(new THREE.Matrix4().makeTranslation(...center.clone().negate().toArray()));
     const bounds=solidBox(u.root,around).translate(center.clone().negate());
     const rectangles=[{x:bounds.min.x,z:bounds.min.z,width:bounds.max.x-bounds.min.x,depth:bounds.max.z-bounds.min.z}];
     for(const w of wires.filter(w=>w.unit===u)){
      const attachment=w.attachment.clone().applyMatrix4(around).sub(center);
      // All tails still point down the sheet, independent of part rotation.
      rectangles.push({x:attachment.x-4,z:attachment.z-3,width:8,depth:w.length+13});
     }
     for(const f of fittings.filter(f=>f.wire.unit===u)){
      let transform=around;
      if(!f.attached){
       const end=f.wire.attachment.clone().applyMatrix4(around).add(new THREE.Vector3(0,0,f.wire.length));
       transform=new THREE.Matrix4().makeTranslation(...end.toArray())
        .multiply(new THREE.Matrix4().makeRotationFromQuaternion(new THREE.Quaternion().setFromUnitVectors(f.wire.freeDirection,new THREE.Vector3(0,0,1))))
        .multiply(new THREE.Matrix4().makeTranslation(...f.wire.free.clone().negate().toArray()));
      }
      const plug=f.box.clone().applyMatrix4(transform).translate(center.clone().negate());
      rectangles.push({x:plug.min.x,z:plug.min.z,width:plug.max.x-plug.min.x,depth:plug.max.z-plug.min.z});
     }
     return {rotation,bounds,rectangles};
    });
   });
   const packed=packFootprints(variants);
   ordered.forEach((u,i)=>placements.set(u,packed[i]));
  }else if(next==='exploded'){
   // Share four mechanical levels instead of assigning one height per part.
   const heights=ordered.map(u=>u.box.getCenter(new THREE.Vector3()).y);
   const min=Math.min(...heights),range=Math.max(...heights)-min;
   const levels=Array.from({length:4},()=>[]);
   ordered.forEach((u,i)=>levels[Math.min(3,Math.floor((heights[i]-min)/(range||1)*4))].push(u));
   let y=floorY;
   const populated=levels.filter(level=>level.length);
   for(const [index,level] of populated.entries()){
    const variants=level.map(u=>[{rectangles:[{x:u.box.min.x,z:u.box.min.z,width:u.box.max.x-u.box.min.x,depth:u.box.max.z-u.box.min.z}]}]);
    const packed=packFootprints(variants,{gap:18,cell:4});
    level.forEach((u,i)=>placements.set(u,{x:packed[i].x+(index-(populated.length-1)/2)*80,z:packed[i].z+(index-(populated.length-1)/2)*20,y:y-u.box.min.y}));
    y+=Math.max(...level.map(u=>u.box.max.y-u.box.min.y))+40;
   }
  }
  for(const u of ordered){
   const center=u.box.getCenter(new THREE.Vector3());
   if(next==='exploded'){
    const p=placements.get(u);u.delta.makeTranslation(p.x,p.y,p.z);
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
