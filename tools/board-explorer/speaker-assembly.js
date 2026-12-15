import * as THREE from 'three';
import { makeJstPlug } from './housing-assembly.js?v=teensy-jst-20261215';

const DATASHEET='https://www.sameskydevices.com/product/resource/ces-402414-28-l200.pdf';
export const SPEAKER_SIZE={width:40.5,depth:24.9,height:16.3};

function roundedRectangle(width,depth,radius){
 const shape=new THREE.Shape(),x=width/2,z=depth/2;
 shape.moveTo(-x+radius,-z);shape.lineTo(x-radius,-z);
 shape.quadraticCurveTo(x,-z,x,-z+radius);shape.lineTo(x,z-radius);
 shape.quadraticCurveTo(x,z,x-radius,z);shape.lineTo(-x+radius,z);
 shape.quadraticCurveTo(-x,z,-x,z-radius);shape.lineTo(-x,-z+radius);
 shape.quadraticCurveTo(-x,-z,-x+radius,-z);
 return shape;
}

function capsule(width,depth){
 const path=new THREE.Path(),radius=depth/2,offset=width/2-radius;
 path.moveTo(-offset,-radius);path.lineTo(offset,-radius);
 path.absarc(offset,0,radius,-Math.PI/2,Math.PI/2,false);
 path.lineTo(-offset,radius);path.absarc(-offset,0,radius,Math.PI/2,Math.PI*1.5,false);
 return path;
}

function extrude(shape,height,bottom,material,bevel=0){
 const geometry=new THREE.ExtrudeGeometry(shape,{
  depth:height-bevel*2,bevelEnabled:bevel>0,bevelSize:bevel,bevelThickness:bevel,
  bevelSegments:2,curveSegments:32,
 });
 geometry.rotateX(-Math.PI/2);geometry.translate(0,bottom+bevel,0);
 return new THREE.Mesh(geometry,material);
}

export function makeSpeakerModel(){
 // Original, dimensioned visualization from Same Sky's 2026-02-16 mechanical drawing.
 // Overall enclosure and foam stack: 40.5 × 24.9 × 16.3 mm.
 const body=new THREE.Group();body.name='CES-402414-28-L200 enclosure';
 const abs=new THREE.MeshStandardMaterial({color:0x17191c,roughness:.62,metalness:0});
 const foam=new THREE.MeshStandardMaterial({color:0x090b0d,roughness:.96,metalness:0});
 const membrane=new THREE.MeshPhysicalMaterial({
  color:0xd9dfe1,roughness:.14,metalness:0,ior:1.46,
  transmission:.9,thickness:.07,transparent:true,opacity:.32,depthWrite:false,
  clearcoat:.25,clearcoatRoughness:.2,side:THREE.DoubleSide,
 });
 const redCenter=membrane.clone();
 redCenter.color.set(0xbd3b37);redCenter.transmission=.35;redCenter.opacity=.8;
 const gasketShape=roundedRectangle(39.1,23.5,2.1);
 const backVent=new THREE.Path();backVent.absarc(-16.4,0,2.1,0,Math.PI*2,true);gasketShape.holes.push(backVent);
 const back=extrude(gasketShape,.5,0,foam);back.name='0.5 mm adhesive back foam';body.add(back);
 const base=extrude(roundedRectangle(40.1,24.5,2.1),.9,.5,abs,.2);
 base.name='ABS enclosure back';body.add(base);
 const shellShape=roundedRectangle(40.1,24.5,2.1);
 shellShape.holes.push(capsule(35.3,18.3));
 const shell=extrude(shellShape,13.8,1.4,abs,.2);
 shell.name='Rounded ABS enclosure';body.add(shell);
 const gasket=roundedRectangle(39.1,23.5,2.1);gasket.holes.push(capsule(35.4,19.1));
 const frontFoam=extrude(gasket,1.1,15.2,foam);
 frontFoam.name='1 mm front foam gasket';body.add(frontFoam);

 // Oval PEN diaphragm with radial reinforcing ribs and a round central dust cap.
 const positions=[],indices=[],segments=128,rings=12;
 function outerRadius(angle){
  const c=Math.abs(Math.cos(angle)),s=Math.abs(Math.sin(angle)),radius=9.15,offset=8.5;
  if(s>1e-6&&radius*c/s<=offset)return radius/s;
  return offset*c+Math.sqrt(Math.max(0,radius*radius-offset*offset*s*s));
 }
 for(let ring=0;ring<=rings;ring++)for(let segment=0;segment<=segments;segment++){
  const angle=segment/segments*Math.PI*2,t=ring/rings;
  const radius=5.4+(outerRadius(angle)-5.4)*t;
  const rib=.17*Math.pow(.5+.5*Math.cos(angle*18),12)*Math.sin(t*Math.PI);
  positions.push(Math.cos(angle)*radius,14.4+.75*t+rib,Math.sin(angle)*radius);
 }
 for(let ring=0;ring<rings;ring++)for(let segment=0;segment<segments;segment++){
  const a=ring*(segments+1)+segment,b=a+segments+1;
  indices.push(a,a+1,b,a+1,b+1,b);
 }
 const coneGeometry=new THREE.BufferGeometry();
 coneGeometry.setAttribute('position',new THREE.Float32BufferAttribute(positions,3));
 coneGeometry.setIndex(indices);coneGeometry.computeVertexNormals();
 const cone=new THREE.Mesh(coneGeometry,membrane);cone.name='Oval ribbed PEN diaphragm';body.add(cone);
 const capProfile=[[5.4,14.4],[4.7,14.55],[2.7,14.76],[0,14.85]].map(([r,y])=>new THREE.Vector2(r,y));
 const cap=new THREE.Mesh(new THREE.LatheGeometry(capProfile,64),redCenter);
 cap.name='Central dust cap';body.add(cap);
 const seamShape=roundedRectangle(40.12,24.52,2.12);seamShape.holes.push(roundedRectangle(39.7,24.1,1.9));
 const seam=extrude(seamShape,.12,9.1,foam);seam.name='Molded enclosure seam';body.add(seam);

 // Back pressure vent and molded wire outlet, as shown on the mechanical drawing.
 const vent=new THREE.Mesh(new THREE.CircleGeometry(2.15,32),foam);
 vent.rotation.x=Math.PI/2;vent.position.set(-16.4,.04,0);vent.name='Back pressure vent';body.add(vent);
 const outlet=new THREE.Mesh(new THREE.BoxGeometry(1.7,2.4,3.8),abs);
 outlet.position.set(20.8,8.4,8.1);outlet.name='Wire strain relief';body.add(outlet);
 return body;
}

function speakerLeads(points,endpoints){
 const centerline=new THREE.CatmullRomCurve3(points),length=centerline.getLength();
 const frames=centerline.computeFrenetFrames(160,false);
 const group=new THREE.Group();group.name='Red and black speaker leads';group.userData.assemblyHarness=true;
 for(const [index,color] of [0xd52d27,0x151719].entries()){
  const route=[];
  for(let i=0;i<=160;i++){
   const t=i/160,point=centerline.getPointAt(t),phase=t*length/13*Math.PI*2+index*Math.PI;
   const taper=Math.sin(Math.min(1,t/.08)*Math.PI/2)*Math.sin(Math.min(1,(1-t)/.10)*Math.PI/2);
   point.addScaledVector(frames.normals[i],Math.cos(phase)*.34*taper);
   point.addScaledVector(frames.binormals[i],Math.sin(phase)*.34*taper);
   // Separate cleanly into the two actual JST-PH pin positions at the plug.
   if(t>.92)point.lerp(endpoints[index],Math.pow((t-.92)/.08,2));
   route.push(point);
  }
  const geometry=new THREE.TubeGeometry(new THREE.CatmullRomCurve3(route),240,.26,8,false);
  const material=new THREE.MeshStandardMaterial({color,roughness:.62,metalness:0});
  const wire=new THREE.Mesh(geometry,material);wire.userData.assemblyWire=true;wire.userData.attachmentRef='SPK1';wire.userData.attachmentEnd='start';wire.name=index===0?'Red: J10 pin 1 (ROUT+)':'Black: J10 pin 2 (ROUT−)';
  group.add(wire);
 }
 return group;
}

export function addSpeakerAssembly({scene,origin,byRef,objects,boxes,pickMeshes,pcbTopY=1.6,sdEdgeZ=96}){
 const j11=boxes.get('J11'),j10=byRef.get('J10');
 if(!j11||!j10)return null;
 // Source revJ Edge.Cuts: SD-reader edge at Z=96 mm. Left case edge is flush
 // with the right edge of J11, with the 40.5 mm dimension across the PCB.
 const left=j11.max.x+origin.x,cx=left+SPEAKER_SIZE.width/2,cz=sdEdgeZ-SPEAKER_SIZE.depth/2;
 const group=new THREE.Group();group.name='SPK1';
 const body=makeSpeakerModel();body.position.set(cx-origin.x,pcbTopY-origin.y,cz-origin.z);group.add(body);
 const p=(x,y,z)=>new THREE.Vector3(x-origin.x,y-origin.y,z-origin.z);
 const positive=j10.pads.find(pad=>pad.number==='1'),negative=j10.pads.find(pad=>pad.number==='2');
 const midpoint=p((positive.x+negative.x)/2,7.15,(positive.z+negative.z)/2);
 const terminals=[p(positive.x,7.15,positive.z),p(negative.x,7.15,negative.z)];
 const route=[
  p(left+41.3,pcbTopY+8.4,cz+8.1),p(left+45.5,14.8,93.2),
  p(117,18.9,95.3),p(108,18.8,95.3),p(91,18.7,95.3),p(76,18.7,95.0),
  p(64,18.9,93.3),p(54,19.2,86),p(47,18.7,79),
  p(46,12,74),midpoint,
 ];
 const leads=speakerLeads(route,terminals);group.add(leads);
 const plug=makeJstPlug(2,p(midpoint.x+origin.x,5.1,midpoint.z+origin.z),Math.PI/2,'J10');
 plug.name='SPEAKER JST-PH plug (J10)';leads.add(plug);
 scene.add(group);
 group.traverse(mesh=>{if(mesh.isMesh){mesh.castShadow=true;mesh.receiveShadow=true;mesh.userData.ref='SPK1';pickMeshes.push(mesh);}});
 group.updateWorldMatrix(true,true);
 objects.set('SPK1',group);boxes.set('SPK1',new THREE.Box3().setFromObject(body));
 const part={
  ref:'SPK1',title:'Enclosed speaker',value:'Same Sky CES-402414-28-L200 · 8 Ω · 2 W',category:'Audio',housing:true,
  footprint:'40.5 × 24.9 × 16.3 mm · foam-gasketed ABS enclosure',x:cx,z:cz,height:pcbTopY+16.3,angle:0,side:'Assembly',lcsc:'',datasheet:DATASHEET,
  description:'Same Sky enclosed oval speaker, with its left edge aligned to J11’s right edge and its front edge flush with the SD-reader PCB edge. Red lead goes to SPEAKER J10 pin 1 (ROUT+); black lead goes to pin 2 (ROUT−).',
  caution:'Both speaker leads connect to the amplifier’s bridge outputs; the black lead is ROUT−, not board ground.',
  pads:[positive,negative].map((pad,index)=>({number:String(index+1),net:pad.net,label:index===0?'Red · speaker +':'Black · speaker −',x:cx+20.8,z:cz+8.1+(index?-.35:.35),height:pcbTopY+8.4,size:[1,1],peers:[]})),
 };
 byRef.set(part.ref,part);
 for(const pin of part.pads){
  const peers=[];
  for(const entry of byRef.values())for(const pad of entry.pads)if(pad.net===pin.net)peers.push({ref:entry.ref,pin:pad.number});
  for(const entry of byRef.values())for(const pad of entry.pads)if(pad.net===pin.net)pad.peers=peers;
 }
 return {group,body,leads,part,left,front:sdEdgeZ};
}
