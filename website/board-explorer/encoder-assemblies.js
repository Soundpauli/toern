import { ENCODER_COLORS, createEncoderPlaybackLight } from './encoder-lighting.js?v=warft-front-smaller-left-20261202';
import * as THREE from 'three';

function makeEncoderThreadGeometry(){
 // M9×0.75 external thread on the existing 7 mm tall mounting bushing.
 // A continuous helical trapezoid gives real flank geometry rather than painted rings.
 const pitch=.75,bottom=7.8,top=14.8;
 const profile=[[-.30,4.0],[-.055,4.5],[.055,4.5],[.30,4.0]];
 const turns=(top-bottom-.60)/pitch,steps=Math.ceil(turns*72);
 const vertices=[];
 function point(step,section){
  const angle=step/steps*turns*Math.PI*2;
  const [offset,radius]=profile[section];
  return [Math.cos(angle)*radius,bottom+.30+angle/(Math.PI*2)*pitch+offset,Math.sin(angle)*radius];
 }
 for(let i=0;i<steps;i++)for(let j=0;j<profile.length-1;j++){
  const a=point(i,j),b=point(i+1,j),c=point(i+1,j+1),d=point(i,j+1);
  vertices.push(...a,...d,...b,...b,...d,...c);
 }
 const geometry=new THREE.BufferGeometry();
 geometry.setAttribute('position',new THREE.Float32BufferAttribute(vertices,3));
 geometry.computeVertexNormals();
 return geometry;
}

function makeEncoderFasteners(panelTop){
 const mounting=new THREE.Group();mounting.name='Panel washer and M9 nut';
 const satinMetal=new THREE.MeshStandardMaterial({color:0xcdd1d6,metalness:.9,roughness:.43,envMapIntensity:.75});
 // Ø13 × Ø9.2 × 0.4 mm flat washer directly against the outer panel face.
 const washerShape=new THREE.Shape();washerShape.absarc(0,0,6.5,0,Math.PI*2,false);
 const washerHole=new THREE.Path();washerHole.absarc(0,0,4.6,0,Math.PI*2,true);washerShape.holes.push(washerHole);
 const washerGeo=new THREE.ExtrudeGeometry(washerShape,{depth:.4,bevelEnabled:false,curveSegments:48});
 washerGeo.rotateX(-Math.PI/2);
 const washer=new THREE.Mesh(washerGeo,satinMetal);washer.name='Flat washer';
 washer.position.y=panelTop;mounting.add(washer);
 // Thin 12 mm AF panel nut, 1.5 mm thick, seated on the washer.
 const hex=new THREE.Shape(),cornerRadius=6/Math.cos(Math.PI/6);
 for(let i=0;i<6;i++){
  const angle=i*Math.PI/3+Math.PI/6,x=Math.cos(angle)*cornerRadius,y=Math.sin(angle)*cornerRadius;
  if(i===0)hex.moveTo(x,y);else hex.lineTo(x,y);
 }
 hex.closePath();
 const bore=new THREE.Path();bore.absarc(0,0,4.55,0,Math.PI*2,true);hex.holes.push(bore);
 const nutGeo=new THREE.ExtrudeGeometry(hex,{depth:1.2,bevelEnabled:true,bevelThickness:.15,bevelSize:.12,bevelSegments:2,curveSegments:48});
 nutGeo.rotateX(-Math.PI/2);nutGeo.translate(0,.15,0);
 const nut=new THREE.Mesh(nutGeo,satinMetal);nut.name='M9×0.75 hex panel nut';
 nut.position.y=panelTop+.4;mounting.add(nut);
 return mounting;
}

function addEncoderMounting(rotary,panelTop){
 let bushingMaterial;
 rotary.traverse(mesh=>{
  if(!mesh.isMesh||mesh.material.metalness<.5)return;
  // The STEP has a smooth Ø8.9 mm cylinder. Reduce that cylinder to the
  // thread root, leaving the body, shaft, and electrical terminals intact.
  const source=mesh.geometry.attributes.position;
  const indices=[];
  for(let i=0;i<source.count;i++){
   const y=source.getY(i),radius=Math.hypot(source.getX(i),source.getZ(i));
   if(y>=7.79&&y<=14.81&&Math.abs(radius-4.45)<.015)indices.push(i);
  }
  if(!indices.length)return;
  mesh.geometry=mesh.geometry.clone();
  const positions=mesh.geometry.attributes.position;
  for(const i of indices){
   const radius=Math.hypot(positions.getX(i),positions.getZ(i));
   positions.setX(i,positions.getX(i)*4.0/radius);
   positions.setZ(i,positions.getZ(i)*4.0/radius);
  }
  positions.needsUpdate=true;mesh.geometry.computeBoundingBox();mesh.geometry.computeBoundingSphere();
  bushingMaterial=mesh.material;
 });
 if(!bushingMaterial)return;
 const thread=new THREE.Mesh(makeEncoderThreadGeometry(),bushingMaterial);
 thread.name='M9×0.75 bushing thread';rotary.add(thread);
 if(Number.isFinite(panelTop))rotary.add(makeEncoderFasteners(panelTop));
}

export function addEncoderAssemblies({scene, moduleModel, rotaryModel, byRef, objects, boxes, pickMeshes, origin, panelTopY}){
 const assemblies=new THREE.Group();assemblies.name='Encoder assemblies';scene.add(assemblies);
 const added=[];
 const colors=ENCODER_COLORS;
 const playbackLights=[];
 const boardColor=new THREE.Color(0x0b512f),plastic=new THREE.Color(0x363a3e);
 const boardMaterials=new Map();
 moduleModel.traverse(mesh=>{if(!mesh.isMesh)return;
  const source=mesh.material;
  if(!boardMaterials.has(source)){
   const m=source.clone();m.metalness=.05;m.roughness=.75;
   if(Math.max(m.color.r,m.color.g,m.color.b)<.02){
    m.color.copy(plastic);
    // The upstream STEP combines the black board and black component solids
    // in one mesh. Its board occupies z = -1.6..0 mm; parts sit below it.
    m.onBeforeCompile=shader=>{
     shader.vertexShader='varying float vEncoderZ;\n'+shader.vertexShader;
     shader.vertexShader=shader.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\nvEncoderZ = position.z;');
     shader.uniforms.uEncoderBoardColor={value:boardColor};
     shader.fragmentShader='varying float vEncoderZ;\nuniform vec3 uEncoderBoardColor;\n'+shader.fragmentShader;
     shader.fragmentShader=shader.fragmentShader.replace('#include <color_fragment>',`#include <color_fragment>
      diffuseColor.rgb = mix(diffuseColor.rgb, uEncoderBoardColor, step(-1.6001, vEncoderZ));`);
    };
    m.customProgramCacheKey=()=> 'encoder-board-finish-v2-color';
   }else if(Math.min(m.color.r,m.color.g,m.color.b)>.4){m.metalness=.8;m.roughness=.35;}
   boardMaterials.set(source,m);
  }
  mesh.material=boardMaterials.get(source);
 });
 const headerPlastic=new THREE.MeshStandardMaterial({color:0x353a3e,roughness:.85,metalness:0});
 const pinMetal=new THREE.MeshStandardMaterial({color:0xd2aa54,roughness:.3,metalness:.8});
 const pairs=[['J2','J18'],['J19','J20'],['J21','J22'],['J23','J24']];
 function register(ref,node){
  objects.set(ref,node);node.updateWorldMatrix(true,true);
  boxes.set(ref,new THREE.Box3().setFromObject(node));
  node.traverse(mesh=>{if(mesh.isMesh){mesh.userData.ref=ref;pickMeshes.push(mesh);}});
 }
 for(const [i,pair] of pairs.entries()){
  const ref=`ENC${i+1}`,rotaryRef=`${ref}.ROT1`,left=byRef.get(pair[0]),right=byRef.get(pair[1]);
  const x=(left.x+right.x)/2,z=left.z+5.08;
  const socketTop=Math.max(boxes.get(left.ref).max.y,boxes.get(right.ref).max.y)+origin.y;
  const spacerHeight=2.54,thickness=1.6,top=socketTop+spacerHeight+thickness;
  const assembly=new THREE.Group();assembly.name=ref;assembly.position.set(x-origin.x,top-origin.y,z-origin.z);assemblies.add(assembly);
  const board=new THREE.Group();assembly.add(board);
  const module=moduleModel.clone(true);module.rotation.x=-Math.PI/2;board.add(module);
  const pads=[];
  for(const [side,header] of [['L',left],['R',right]]){
   const offset=header.x-x;
   const spacer=new THREE.Mesh(new THREE.BoxGeometry(2.54,spacerHeight,12.7),headerPlastic);
   spacer.position.set(offset,-thickness-spacerHeight/2,0);board.add(spacer);
   for(let pin=0;pin<5;pin++){
    const pz=(pin-2)*2.54;
    const contact=new THREE.Mesh(new THREE.BoxGeometry(.64,8.5,.64),pinMetal);
    contact.position.set(offset,-3.55,pz);board.add(contact);
    const mainPad=header.pads.find(p=>p.number===String(pin+1));
    pads.push({number:`${side}${pin+1}`,net:mainPad.net,x:header.x,z:z+pz,size:[1.43,1.43],height:top,peers:[...mainPad.peers]});
   }
  }
  const rotary=rotaryModel.clone(true);assembly.add(rotary);
  const rotaryMaterials=new Map();
  rotary.traverse(mesh=>{if(!mesh.isMesh)return;const source=mesh.material;
   if(!rotaryMaterials.has(source)){
    const m=source.clone();const c=m.color;
    if(c.g>c.r*1.4&&c.g>c.b*1.4){
     m.color.set(colors[i]);m.emissive.set(colors[i]);m.emissiveIntensity=.18;m.metalness=0;m.roughness=.3;
     if(i===2)playbackLights.push(createEncoderPlaybackLight(m));
    }else if(Math.max(c.r,c.g,c.b)<.03){m.color.copy(plastic);m.metalness=0;m.roughness=.8;}
    else{m.metalness=.82;m.roughness=.32;}
    rotaryMaterials.set(source,m);
   }
   mesh.material=rotaryMaterials.get(source);
  });
  addEncoderMounting(rotary,Number.isFinite(panelTopY)?panelTopY-top:undefined);
  register(ref,board);register(rotaryRef,rotary);
  const base={height:top,category:'Encoders',side:'Assembly',angle:0,x,z,lcsc:'',datasheet:'',footprint:'DuPPa I2C Encoder V2.1 · upstream STEP'};
  added.push({...base,ref,value:'I2C Encoder V2.1',title:`I²C encoder board ${i+1}`,pads,
   description:`25 × 25 mm DuPPa / Simone Caron encoder module on ${pair.join(' + ')}. The two five-pin header rows are 21 mm apart. Both rows carry GND, +5 V, SDA, SCL and the shared GPIO27 / interrupt connection. The board model includes its underside electronics. Select ${rotaryRef} for the RGB rotary encoder.`,
   caution:`Assembly height is estimated: 2.54 mm male-header spacer above the actual carrier socket, plus a 1.6 mm board. This is the upstream v2.1 STEP; the local TC2030 ICSP modification is not represented.`});
  const rgbPins=[['A','ENC_A',-2.500122,7.500112],['C','GND',0,7.500112],['B','ENC_B',2.500122,7.500112],['LR','PWM_LR_GP3',-3.999992,-6.999986],['LG','PWM_LG_SW',-1.999996,-6.999986],['SW','SW_RGB',0,-6.999986],['LB','PWM_LB_SWC',1.999996,-6.999986],['COM','VCC',3.999992,-6.999986]];
  added.push({...base,ref:rotaryRef,value:'RGB rotary encoder',title:`RGB rotary encoder ${i+1}`,footprint:'Encoder:ROT1_DuPPa',
   description:`Upstream RGB encoder STEP mounted at the center of ${ref}, with a threaded mounting bushing, flat washer and hex nut securing it to the top panel. It combines a mechanical quadrature encoder, push switch and common-anode RGB illumination. Local pin names come from ROT1 in the encoder KiCad PCB.`,
   caution:'Shaft illumination shows demo status: encoders 1 and 4 match, encoder 2 is blue, and encoder 3 pulses red every two beats, remaining dimly lit between pulses. Placement uses the source model; the installed header stack height is estimated.',
   pads:rgbPins.map(([number,net,px,pz])=>({number,net,x:x+px,z:z+pz,size:[1.5,1.5],height:top,peers:[{ref,pin:'module'}]}))});
 }
 for(const part of added)byRef.set(part.ref,part);
 // The fitted modules are additional peers on the carrier's shared bus.
 // Rotary-switch / LED pin names remain local to each daughterboard.
 const carrierParts=[...byRef.values()].filter(p=>!p.ref.endsWith('.ROT1'));
 const netMembers=new Map();
 for(const part of carrierParts)for(const pad of part.pads){
  if(!pad.net)continue;
  if(!netMembers.has(pad.net))netMembers.set(pad.net,[]);
  netMembers.get(pad.net).push({ref:part.ref,pin:pad.number});
 }
 for(const part of carrierParts)for(const pad of part.pads)if(pad.net)pad.peers=netMembers.get(pad.net);
 return {group:assemblies,parts:added,updateLeds:now=>{for(const update of playbackLights)update(now);},centers:pairs.map((pair,i)=>{const l=byRef.get(pair[0]),r=byRef.get(pair[1]);return {ref:`ENC${i+1}`,x:(l.x+r.x)/2,z:l.z+5.08,topY:Math.max(boxes.get(l.ref).max.y,boxes.get(r.ref).max.y)+origin.y+2.54+1.6,color:colors[i]};}),setColor:color=>boardColor.set(color)};
}
