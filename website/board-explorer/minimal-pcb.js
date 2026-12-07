import * as THREE from 'three';

export const ENCODER_SOCKET_REFS=['J2','J18','J19','J20','J21','J22','J23','J24'];
export const TEENSY_SOCKET_REFS=['J28','J29','J30','J31'];
export const SPEAKER_REFS=['J10','U13','C27','C28','C29','C30','C31','C36','R21','R22'];
export const IMU_REFS=['U17','C40','C41'];
export const MINIMAL_REMOVED_REFS=[...ENCODER_SOCKET_REFS,...TEENSY_SOCKET_REFS,...SPEAKER_REFS,...IMU_REFS,'C6','S1'];
const JACK_REFS=['J1','J3','J5','J6','J7','J17'];
const sanitize=THREE.PropertyBinding.sanitizeNodeName;
const toMm=box=>new THREE.Box3(box.min.clone().multiplyScalar(1000),box.max.clone().multiplyScalar(1000));
const shell=new THREE.MeshStandardMaterial({color:0x15181c,roughness:.8,metalness:0});
const metal=new THREE.MeshStandardMaterial({color:0x9da5ae,roughness:.48,metalness:.75});
const gold=new THREE.MeshStandardMaterial({color:0xcfa74b,roughness:.4,metalness:.75});
const dark=new THREE.MeshStandardMaterial({color:0x050608,roughness:.95});

function ring(outer,inner,depth){
 const s=new THREE.Shape();s.absarc(0,0,outer,0,2*Math.PI,false);
 const hole=new THREE.Path();hole.absarc(0,0,inner,0,2*Math.PI,true);s.holes.push(hole);
 return new THREE.ExtrudeGeometry(s,{depth,bevelEnabled:false,curveSegments:32});
}
function pad(group,x,y,z){
 const geo=ring(.82,.34,.06);geo.rotateX(-Math.PI/2);
 const mesh=new THREE.Mesh(geo,gold);mesh.position.set(x,y,z);group.add(mesh);
}
function joint(group,x,y,z,radius=.65){
 const mesh=new THREE.Mesh(new THREE.SphereGeometry(radius,12,8),metal);mesh.scale.y=.35;mesh.position.set(x,y,z);group.add(mesh);
}

// A dimensioned, generic three-terminal PCB jack concept, not a qualified part.
// Local opening faces -Z. It has no normalled/switch contacts and no panel nut.
export function makeLowProfileTrsJack(boardTop=1.6){
 const root=new THREE.Group();root.name='3.5 mm three-pin through-hole jack';
 const body=new THREE.Mesh(new THREE.BoxGeometry(6,5.6,10.5),shell);
 body.position.set(0,boardTop+2.8,6.75);root.add(body);
 const collar=new THREE.Mesh(ring(2.65,1.8,1.5),shell);collar.position.y=boardTop+2.8;root.add(collar);
 const lip=new THREE.Mesh(ring(2.22,1.78,.22),metal);lip.position.set(0,boardTop+2.8,-.03);root.add(lip);
 const bore=new THREE.Mesh(new THREE.CircleGeometry(1.76,32),dark);bore.rotation.y=Math.PI;bore.position.set(0,boardTop+2.8,2.4);root.add(bore);
 const terminals=[{number:'S',x:-2.2,z:4},{number:'R',x:2.2,z:4},{number:'T',x:0,z:9.2}];
 for(const t of terminals){
  const leg=new THREE.Mesh(new THREE.BoxGeometry(.5,boardTop+1.25,.4),metal);
  leg.position.set(t.x,(boardTop-.75)/2,t.z);root.add(leg);
  pad(root,t.x,boardTop+.025,t.z);pad(root,t.x,-.075,t.z);joint(root,t.x,-.15,t.z);
 }
 return {root,terminals,bodyHeight:5.6,bodyWidth:6,bodyLength:12};
}

export function applyMinimalPcb({root,data}){
 const removed=new Set(MINIMAL_REMOVED_REFS),original=new Map(data.parts.map(p=>[p.ref,p]));
 const encoderHeaders=new Map(ENCODER_SOCKET_REFS.map(ref=>[ref,structuredClone(original.get(ref))]));
 const group=root.children[0];root.updateMatrixWorld(true);
 const sourceBoxes=new Map(data.parts.flatMap(p=>{const node=root.getObjectByName(sanitize(p.ref));return node?[[p.ref,toMm(new THREE.Box3().setFromObject(node))]]:[];}));
 const jackOrigins=new Map(JACK_REFS.map(ref=>{const n=root.getObjectByName(ref);return [ref,n.position.clone().multiplyScalar(1000)];}));
 for(const ref of [...removed,...JACK_REFS])root.getObjectByName(sanitize(ref))?.removeFromParent();
 data.parts=data.parts.filter(p=>!removed.has(p.ref));
 const parts=new Map(data.parts.map(p=>[p.ref,p]));
 const socketDescriptions='The original carrier copper, pads and drilled holes remain a revJ reference. New jack footprints and mechanical fit have not been designed.';
 const jackMetrics=[];
 for(const ref of JACK_REFS){
  const p=parts.get(ref),source=jackOrigins.get(ref),jack=makeLowProfileTrsJack(data.thickness);
  const holder=new THREE.Group();holder.name=ref;holder.scale.setScalar(.001);group.add(holder);
  const axis=new THREE.Group();holder.add(axis);axis.add(jack.root);
  if(ref==='J1'||ref==='J5'){axis.position.set(29.5,0,source.z);axis.rotation.y=Math.PI/2;}
  else if(ref==='J3'||ref==='J17'){axis.position.set(192.5,0,source.z);axis.rotation.y=-Math.PI/2;}
  else{axis.position.set(source.x,0,97.5);axis.rotation.y=Math.PI;}
  axis.updateMatrix();
  const oldPads=new Map(p.pads.map(pad=>[pad.number,pad]));
  const nets=ref==='J3'||ref==='J17'?{S:oldPads.get('1')?.net||'',R:oldPads.get('3')?.net||'',T:oldPads.get('2')?.net||''}:Object.fromEntries(['S','R','T'].map(n=>[n,oldPads.get(n)?.net||'']));
  p.pads=jack.terminals.map(t=>{const pos=new THREE.Vector3(t.x,data.thickness+.1,t.z).applyMatrix4(axis.matrix);return {number:t.number,label:{S:'Sleeve',R:'Ring',T:'Tip'}[t.number],net:nets[t.number],x:pos.x,z:pos.z,height:pos.y,size:[1.64,1.64],peers:[]};});
  const centre=new THREE.Vector3(0,0,6.75).applyMatrix4(axis.matrix);
  p.x=centre.x;p.z=centre.z;p.height=data.thickness;p.angle=axis.rotation.y*180/Math.PI;
  p.title=p.title.replace('6.35 mm','3.5 mm')+' · 3.5 mm';p.value='3.5 mm TRS · three-pin through-hole concept';p.footprint='Concept · 6 × 12 mm · 5.6 mm body height';p.datasheet='';p.lcsc='';
  p.description=`${p.title}: compact unswitched 3.5 mm TRS jack with exactly three through-hole terminals: tip, ring and sleeve. Nominal model envelope 6 × 12 × 5.6 mm above the carrier. Original electrical signal roles are retained; switched/normalled contacts are omitted.`;
  p.caution=[ref==='J1'?'Headphone sleeve remains HP_VGND, not GND.':ref==='J3'?'MIDI-input sleeve remains unconnected.':ref==='J7'?'The microphone-bias normalled contact is omitted in this unswitched concept.':'',socketDescriptions].filter(Boolean).join(' ');
  jackMetrics.push({ref,topMm:data.thickness+jack.bodyHeight,pins:p.pads.length});
 }
 // Direct-soldered Teensy: keep only the mechanical underside clearance.
 const teensy=root.getObjectByName('U6'),oldBox=sourceBoxes.get('U6');
 const pogoRefs=new Set(['CN1','CN2','CN3','CN4','CN5','CN6','CN7']);
 let beneathTop=data.thickness;
 for(const [ref,box] of sourceBoxes){
  if(removed.has(ref)||JACK_REFS.includes(ref)||pogoRefs.has(ref)||ref==='U6')continue;
  if(box.max.x>oldBox.min.x&&box.min.x<oldBox.max.x&&box.max.z>oldBox.min.z&&box.min.z<oldBox.max.z)beneathTop=Math.max(beneathTop,box.max.y);
 }
 const clearance=.3,teensyDrop=oldBox.min.y-(beneathTop+clearance);
 teensy.position.y-=teensyDrop/1000;
 const u6=parts.get('U6');if(Number.isFinite(u6.height))u6.height-=teensyDrop;
 for(const pad of u6.pads)if(Number.isFinite(pad.height))pad.height-=teensyDrop;
 u6.title='Teensy 4.1 · directly soldered';
 u6.description='Teensy directly soldered to the main PCB with short pins and no sockets. A 0.3 mm clearance above remaining carrier parts preserves space for its underside components.';
 // Compress the upper pogo geometry with the shorter mechanical stack.
 for(const ref of ['CN1','CN2','CN3','CN4','CN5','CN6','CN7']){
  const node=root.getObjectByName(ref),oldTop=sourceBoxes.get(ref).max.y;
  const ratio=(oldTop-teensyDrop-data.thickness)/(oldTop-data.thickness);
  node.updateWorldMatrix(true,true);
  node.traverse(mesh=>{if(!mesh.isMesh)return;
   const into=mesh.matrixWorld.clone(),out=into.clone().invert();
   const geometry=mesh.geometry.clone(),positions=geometry.attributes.position,v=new THREE.Vector3();
   for(let i=0;i<positions.count;i++){
    v.fromBufferAttribute(positions,i).applyMatrix4(into);
    if(v.y>data.thickness/1000)v.y=(data.thickness+(v.y*1000-data.thickness)*ratio)/1000;
    v.applyMatrix4(out);positions.setXYZ(i,v.x,v.y,v.z);
   }
   geometry.computeVertexNormals();geometry.computeBoundingBox();geometry.computeBoundingSphere();mesh.geometry=geometry;
  });
 }

 // Move the U1 model 0.4 mm away from the second bare encoder body.
 // Source copper remains visible and unchanged; this is a mechanical concept.
 const moved=root.getObjectByName('U1');moved.position.z-=.0004;
 const u1=parts.get('U1');u1.z-=.4;for(const pad of u1.pads)pad.z-=.4;
 u1.caution=(u1.caution?u1.caution+' ':'')+'Model shifted 0.4 mm away from encoder 2 for mechanical clearance; source PCB unchanged.';
 // In this mechanical concept, put connector mouths just proud of the wall.
 const portRelocations=[];
 for(const [ref,axis,target,edge] of [['J4','x',29.43,'min'],['J33','x',29.43,'min'],['J8','z',97.55,'max']]){
  const node=root.getObjectByName(ref);root.updateMatrixWorld(true);
  const box=toMm(new THREE.Box3().setFromObject(node)),delta=target-box[edge][axis];
  node.position[axis]+=delta/1000;const part=parts.get(ref);part[axis]+=delta;for(const pad of part.pads)pad[axis]+=delta;
  part.caution=(part.caution?part.caution+' ':'')+'Connector moved in this mechanical concept to meet the outer wall; production PCB unchanged.';
  portRelocations.push({ref,axis,offsetMm:delta});
 }
 // Bare encoder STEP origins sit on the carrier top surface.
 root.updateMatrixWorld(true);
 const newBox=toMm(new THREE.Box3().setFromObject(teensy));
 const report={removedRefs:[...removed],jacks:jackMetrics,teensyDirectSoldered:true,teensyClearanceMm:clearance,teensyDropMm:teensyDrop,teensyTopMm:newBox.max.y,teensyPcbBottomMm:teensy.position.y*1000,encoderBaseMm:data.thickness,bareEncoders:true,relocatedModels:[{ref:'U1',zOffsetMm:-.4},...portRelocations],conceptOnly:true};
 const members=new Map();for(const p of data.parts)for(const pad of p.pads){if(!pad.net||pad.net.startsWith('unconnected-'))continue;if(!members.has(pad.net))members.set(pad.net,[]);members.get(pad.net).push({ref:p.ref,pin:pad.number});}
 for(const p of data.parts)for(const pad of p.pads)pad.peers=members.get(pad.net)||[];
 return {encoderHeaders,report};
}
