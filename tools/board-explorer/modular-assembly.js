import * as THREE from 'three';
import { makeLedMatrix, makeHousingMaterials, makeJackMaterials, makePJ392A, makeHexNutGeometry } from './housing-assembly.js?v=modular-hardware-20261207';

import { addModularWiring } from './modular-wiring.js?v=usb-large-panel-icons-20261208';

// CAD panel XY becomes viewer X/-Z, with the front facing +Y.
export function addModularAssembly({scene, housingData:data, byRef, objects, boxes, pickMeshes, boardPoint, branding}){
 const group=new THREE.Group();group.name='Modular 36 HP';scene.add(group);
 const matrixGroup=new THREE.Group();matrixGroup.name='Modular LED matrix';scene.add(matrixGroup);
 const parts=[],stack=data.viewerStack;
 const pjGroup=new THREE.Group();pjGroup.name='Modular 3.5 mm panel jacks';scene.add(pjGroup);
 const audioGroup=new THREE.Group();audioGroup.name='Modular 6.35 mm panel jacks';scene.add(audioGroup);
 const usbGroup=new THREE.Group();usbGroup.name='USB-C panel port';scene.add(usbGroup);
 const dinGroup=new THREE.Group();dinGroup.name='8-pin DIN panel socket';scene.add(dinGroup);
 const matrixCenter=new THREE.Vector2(data.led[0]+data.led[2]/2-data.width/2,data.height/2-data.led[1]-data.led[3]/2);
 const {plexiMaterial:panelMaterial,matrixCoverMaterial:coverMaterial,matrixLightUniforms,plexiCutEdgeMaterial}=makeHousingMaterials({matrixCenter,coverTop:stack.coverTop,emitterY:stack.matrixEmitter});
 const metal=new THREE.MeshStandardMaterial({color:0xbfc4cb,metalness:.85,roughness:.32});
 const blackScrewMaterial=new THREE.MeshStandardMaterial({color:0x15171a,metalness:.7,roughness:.48});
 const position=(x,y,z)=>new THREE.Vector3(x-data.width/2,z,data.height/2-y);
 function register(ref,title,description,root,footprint){
  root.updateWorldMatrix(true,true);
  objects.set(ref,root);boxes.set(ref,new THREE.Box3().setFromObject(root));
  root.traverse(mesh=>{if(mesh.isMesh){mesh.userData.ref=ref;mesh.castShadow=true;mesh.receiveShadow=true;pickMeshes.push(mesh);}});
  const center=boxes.get(ref).getCenter(new THREE.Vector3());
  const part={ref,title,description,value:footprint,footprint,category:'Housing',housing:true,assembly:'modular',x:center.x,z:center.z,height:center.y,angle:0,side:'Modular',pads:[],caution:'',lcsc:'',datasheet:''};
  byRef.set(ref,part);parts.push(part);
  return part;
 }
 function plate(contour,offset,z,thickness,material){
  const shape=new THREE.Shape(contour.outer.map(p=>new THREE.Vector2(...p)));
  for(const hole of contour.holes)shape.holes.push(new THREE.Path(hole.map(p=>new THREE.Vector2(...p))));
  const geometry=new THREE.ExtrudeGeometry(shape,{depth:thickness,bevelEnabled:false,curveSegments:32});
  geometry.rotateX(-Math.PI/2);
  const mesh=new THREE.Mesh(geometry,material);mesh.position.copy(position(...offset,z));
  return mesh;
 }
 const base=plate(data.base,[0,0],-stack.baseThickness,stack.baseThickness,[panelMaterial,plexiCutEdgeMaterial]);group.add(base);
 register('MOD.BASE','36 HP modular base panel','182.5 × 128.5 mm Eurorack panel from the production modular DXF. Includes the rail slots, panel connector cutouts, five revJ PCB mounts and a 15 × 9 mm cable passage at the matrix’s top-left corner, merged with the upper-left clamp opening. A 4 mm high, 4 mm deep notch with an R2 rounded inner end opens through the right edge, aligned with DIN.MOD’s vertical centre.',base,'182.5 × 128.5 × 2 mm');
 // Filled native Fusion glyphs and DXF logo contours; counters stay open.
 const engravingMaterial=new THREE.MeshStandardMaterial({color:0xdfe3e8,roughness:.92,metalness:0,envMapIntensity:.35});
 for(const region of data.base.engravingFills){
  const shape=new THREE.Shape(region.outer.map(p=>new THREE.Vector2(...p)));
  for(const hole of region.holes)shape.holes.push(new THREE.Path(hole.map(p=>new THREE.Vector2(...p))));
  const geometry=new THREE.ShapeGeometry(shape);geometry.rotateX(-Math.PI/2);
  const fill=new THREE.Mesh(geometry,engravingMaterial);fill.position.copy(position(0,0,.012));group.add(fill);
 }
 const front=plate(data.front,data.cover.slice(0,2),stack.coverBottom,stack.coverThickness,[coverMaterial,plexiCutEdgeMaterial]);group.add(front);
 // Native filled warft_labs wordmark and logo, 90° clockwise in panel XY.
 // The exposed frontplate strip is left of the cover (which starts at X=5.25 mm).
 if(branding&&!data.frontplateBranding){
  const scale=.62,brandingTop=data.cover[1]+Math.max(...data.front.outer.map(p=>p[1]));
  const brandingLeft=(data.cover[0]-branding.height*scale)/2;
  const transform=([x,y])=>new THREE.Vector2(brandingLeft+y*scale,brandingTop-x*scale);
  for(const region of branding.regions){
   const shape=new THREE.Shape(region.outer.map(transform));
   for(const hole of region.holes)shape.holes.push(new THREE.Path(hole.map(transform)));
   const geometry=new THREE.ShapeGeometry(shape);geometry.rotateX(-Math.PI/2);
   const mark=new THREE.Mesh(geometry,engravingMaterial);mark.position.copy(position(0,0,.025));group.add(mark);
  }
 }
 register('MOD.FRONT','Modular matrix cover','172 × 86 × 3.2 mm PLEXIGLAS LED Black & White II 9H04 SC, with the same satin finish and diffused LED transmission as the desktop 32×16 housing. LED emitters sit 0.29 mm behind its inner face.',front,'172 × 86 × 3.2 mm · 9H04 SC');
 const posts=new THREE.Group();group.add(posts);
 for(const [x,y,diameter] of data.mounts){
  const ring=new THREE.Shape();ring.absarc(0,0,2,0,Math.PI*2,false);
  const bore=new THREE.Path();bore.absarc(0,0,diameter/2,0,Math.PI*2,true);ring.holes.push(bore);
  const geometry=new THREE.ExtrudeGeometry(ring,{depth:stack.standoffLength,bevelEnabled:false,curveSegments:24});geometry.rotateX(-Math.PI/2);
  const post=new THREE.Mesh(geometry,metal);post.position.copy(position(x,y,stack.pcbUnderside));posts.add(post);
 }
 register('MOD.MOUNTS','Five M2 PCB standoffs','Bored 4 mm outside-diameter standoffs aligned with the five current revJ mounting holes. PCB flat underside faces the panel; components face into the case.',posts,'Ø4 / Ø2.2 × 10 mm');
 const clamps=new THREE.Group();group.add(clamps);
 for(const [x,y] of data.clamps){
  const fastener=makeCoverFastener(stack,metal,blackScrewMaterial);fastener.position.copy(position(x,y,0));clamps.add(fastener);
 }
 register('MOD.CLAMPS','Matrix cover screws and rear nuts','Four M2.5 × 10 button-head socket screws pass through the cover, 2 mm spacers and base panel. Washers and M2.5 hex nuts tighten against the rear of the base panel.',clamps,'4 × M2.5×10 · washers · rear hex nuts');
 const jackMaterials=makeJackMaterials();
 const panelJacks=[
  {ref:'PJ.MOD.MIDI.IN',title:'MIDI input · 3.5 mm TRS',x:36,y:28,header:'J3'},
  {ref:'PJ.MOD.MIDI.OUT',title:'MIDI output · 3.5 mm TRS',x:36,y:13,header:'J17'},
  {ref:'PJ.MOD.CLOCK.IN',title:'Clock input · 3.5 mm',x:49,y:28,header:'J26'},
  {ref:'PJ.MOD.CLOCK.OUT',title:'Clock output · 3.5 mm',x:49,y:13,header:'J25'},
  {ref:'PJ.MOD.SC.OUT',title:'Sidechain output · 3.5 mm',x:62,y:28,header:'J27'},
  {ref:'PJ.MOD.SC.SPARE',title:'SC spare jack · 3.5 mm',x:62,y:13,header:null},
 ];
 for(const spec of panelJacks){
  const jack=makePJ392A(stack.baseThickness,jackMaterials);jack.name=spec.ref;
  jack.position.copy(position(spec.x,spec.y,0));pjGroup.add(jack);
  const connection=spec.header?`Corresponding carrier connector: ${spec.header}.`:'Lower SC-column position; electrical assignment is not specified.';
  const part=register(spec.ref,spec.title,`PJ392A panel jack with black bezel, brass socket, M8 rear nut and three solder lugs. ${spec.title.startsWith('MIDI')?'TRS Type A. ':''}${connection}`,jack,'PJ392A · Ø8.5 mm mounting bore · 3.5 mm TRS');
  part.datasheet=data.connectorFit.pj392a.source;
 }
 const audioMaterials={...jackMaterials,blackHardware:new THREE.MeshStandardMaterial({color:0x15171a,roughness:.58,metalness:.7,envMapIntensity:.5}),chrome:jackMaterials.chrome.clone(),solderTin:jackMaterials.solderTin.clone()};
 audioMaterials.chrome.color.set(0xa6adb4);audioMaterials.chrome.roughness=.58;audioMaterials.chrome.metalness=.7;audioMaterials.chrome.envMapIntensity=.55;
 audioMaterials.solderTin.roughness=.5;audioMaterials.solderTin.envMapIntensity=.6;
 const audioJacks=[
  {ref:'AJ.MOD.PHONES',title:'Headphones · 6.35 mm stereo',x:83,header:'J1'},
  {ref:'AJ.MOD.LINE.OUT',title:'Line output · 6.35 mm stereo',x:101,header:'J5'},
  {ref:'AJ.MOD.LINE.IN',title:'Line input · 6.35 mm stereo',x:119,header:'J6'},
 ];
 for(const spec of audioJacks){
  const jack=makeStereoPanelJack(stack.baseThickness,audioMaterials);jack.name=spec.ref;
  jack.position.copy(position(spec.x,18,0));audioGroup.add(jack);
  const part=register(spec.ref,spec.title,`6.35 mm TRS panel socket based on the Dunia reference: black insulating body, threaded barrel, black mounting nut and washer, and three solder lugs. Corresponding carrier connector: ${spec.header}.`,jack,'6.35 mm TRS · three solder lugs · panel mount');
  part.datasheet='https://www.dunia.com.bd/product/6-35mm-mic-socket-female-stereo-microphone-jack-panel-mount/';
  part.caution='The Ø12.5 mm mounting hole allows clearance around the supplier’s nominal 12 mm barrel. The supplier dimension is approximate; verify the physical part before final fabrication.';
 }
 for(const spec of data.usbC.ports){
  const usb=makeUsbCPanelPort(data.usbC,stack.baseThickness,jackMaterials);usb.position.copy(position(...spec.center_mm,0));usbGroup.add(usb);

  const part=register(spec.ref,`USB-C · ${spec.role}`,`CN-025-4P-XY latch-mount USB-C socket. 16.7 × 10.3 mm bezel; 13.6 × 6.3 mm R1.3 panel cutout; 12 × 5.3 mm rear body. Connected to ${spec.pcb_header}.`,usb,'USB-C · snap-in · four-wire pigtail');part.datasheet=data.usbC.source;
 }
 const din=makeDinPanelSocket(data.dinPort,stack.baseThickness,jackMaterials,blackScrewMaterial);
 din.position.copy(position(...data.dinPort.center_mm,0));dinGroup.add(din);
 const dinPart=register('DIN.MOD','8-pin DIN panel socket','MEIRIYFA 8-pin DIN female socket: black 31 × 26 mm flange, Ø23.6 mm body, keyed insert, eight female contacts and rear solder lugs. Mounted in an Ø24 mm opening with the existing 24 × 19 mm diagonal screw pattern. Custom expansion wiring: pins 1–5 to J24 pins 1–5; pins 6–8 to J13 pins 1–3.',din,'DIN 8-pin · Ø24 mm cutout · 31 × 26 × 20 mm');
 dinPart.datasheet=data.dinPort.source;
 const matrix=makeLedMatrix(new THREE.Vector3());
 // Reuse the detailed LED FPC, without the desktop routing harness.
 matrix.body.position.copy(position(data.led[0]+data.led[2]/2,data.led[1]+data.led[3]/2,stack.matrixBottom));
 matrixGroup.add(matrix.body);
 matrixLightUniforms.matrixRadiance.value=matrix.lightTexture;
 front.onBeforeRender=()=>{matrixLightUniforms.matrixLightEnabled.value=matrixGroup.visible&&matrix.body.visible?1:0;};
 register('MATRIX','32×16 LED matrix','512 WS2812B pixels in the modular panel’s 160 × 80 mm LED area, between base and front cover.',matrix.body,'32 × 16 · 160 × 80 mm');
 matrixGroup.traverse(o=>{if(o.isMesh){o.castShadow=true;o.receiveShadow=true;}});
 const wiring=addModularWiring({data,byRef,boxes,boardPoint,position,register,panelJacks,pjGroup,dinGroup,usbGroup,matrixGroup});
 return {group,matrixGroup,pjGroup,audioGroup,usbGroup,dinGroup,parts,cableGroups:wiring.groups,cableRoutes:wiring.routes,updateMatrixLeds:matrix.updateLeds};
}

// Dimensions follow the linked MEIRIYFA supplier drawing, in millimetres.
function makeDinPanelSocket(spec,panelThickness,materials,screwMaterial){
 const root=new THREE.Group();
 const shellMaterial=new THREE.MeshStandardMaterial({color:0x171a1e,metalness:.65,roughness:.48,envMapIntensity:.6});
 function extrude(shape,depth,y,material){
  const geometry=new THREE.ExtrudeGeometry(shape,{depth,bevelEnabled:false,curveSegments:48});geometry.rotateX(-Math.PI/2);
  const mesh=new THREE.Mesh(geometry,material);mesh.position.y=y;root.add(mesh);return mesh;
 }
 function circle(radius){const shape=new THREE.Shape();shape.absarc(0,0,radius,0,Math.PI*2,false);return shape;}
 function cylinder(radius,height,y,material){const mesh=new THREE.Mesh(new THREE.CylinderGeometry(radius,radius,height,48),material);mesh.position.y=y+height/2;root.add(mesh);return mesh;}
 const [w,h]=spec.flange_mm,r=2;
 const flange=new THREE.Shape();flange.moveTo(-w/2+r,-h/2);flange.lineTo(w/2-r,-h/2);flange.quadraticCurveTo(w/2,-h/2,w/2,-h/2+r);flange.lineTo(w/2,h/2-r);flange.quadraticCurveTo(w/2,h/2,w/2-r,h/2);flange.lineTo(-w/2+r,h/2);flange.quadraticCurveTo(-w/2,h/2,-w/2,h/2-r);flange.lineTo(-w/2,-h/2+r);flange.quadraticCurveTo(-w/2,-h/2,-w/2+r,-h/2);
 flange.holes.push(new THREE.Path(circle(7.5).getPoints(48)));
 const screws=spec.mount_holes_mm.map(([x,y])=>[x-spec.center_mm[0],y-spec.center_mm[1]]);
 for(const [x,y] of screws){const hole=new THREE.Path();hole.absarc(x,y,1.6,0,Math.PI*2,true);flange.holes.push(hole);}
 extrude(flange,2,0,shellMaterial);
 const body=new THREE.Shape();for(let i=0;i<6;i++){const a=i*Math.PI/3;const x=11.8*Math.cos(a),y=11.8*Math.sin(a);if(i===0)body.moveTo(x,y);else body.lineTo(x,y);}body.closePath();
 extrude(body,6.5,-6.5,shellMaterial);
 const bezel=[[7.5,2],[11.8,2],[11.8,2.6],[11.1,3.8],[8,4],[7.5,3.6],[7.5,2]].map(p=>new THREE.Vector2(...p));root.add(new THREE.Mesh(new THREE.LatheGeometry(bezel,64),shellMaterial));
 const insert=new THREE.Shape(),a=Math.asin(1.4/6.85);insert.absarc(0,0,6.85,Math.PI+a,3*Math.PI-a,false);insert.lineTo(-5.7,1.4);insert.lineTo(-5.7,-1.4);insert.closePath();
 // Seven outer contacts and one inner contact, with radial slotted openings.
 for(const [x,y,degrees] of spec.contact_positions_mm){
  const angle=degrees*Math.PI/180;
  const hole=new THREE.Path(spec.contact_opening_contour_mm.map(([px,py])=>new THREE.Vector2(x+px*Math.cos(angle)-py*Math.sin(angle),y+px*Math.sin(angle)+py*Math.cos(angle))));insert.holes.push(hole);
  const contact=circle(.98);contact.holes.push(new THREE.Path(circle(.62).getPoints(32)));
  const mesh=extrude(contact,.8,2.05,materials.solderTin);mesh.position.x=x;mesh.position.z=-y;
  const floor=cylinder(.62,.15,1.95,materials.darkBore);floor.position.x=x;floor.position.z=-y;
  const tab=new THREE.Shape();tab.moveTo(-.7,0);tab.lineTo(.7,0);tab.lineTo(.7,4.7);tab.lineTo(-.7,4.7);tab.closePath();const slot=new THREE.Path();slot.absarc(0,3.5,.4,0,Math.PI*2,true);tab.holes.push(slot);
  const geometry=new THREE.ExtrudeGeometry(tab,{depth:.4,bevelEnabled:false});geometry.rotateZ(Math.PI);
  const lug=new THREE.Mesh(geometry,materials.solderTin);lug.position.set(x,-11.3,-y);root.add(lug);
 }
 extrude(insert,1.1,2,new THREE.MeshStandardMaterial({color:0x101113,roughness:.78}));cylinder(8,4,-10.5,materials.nylonBlack);cylinder(8.5,.8,-11.3,materials.nylonBlack);
 for(const [x,y] of screws){
  const shaft=cylinder(1.45,7,-5,screwMaterial);shaft.position.x=x;shaft.position.z=-y;
  const head=circle(2.75),cross=new THREE.Path();const points=[[-.45,-1.7],[.45,-1.7],[.45,-.45],[1.7,-.45],[1.7,.45],[.45,.45],[.45,1.7],[-.45,1.7],[-.45,.45],[-1.7,.45],[-1.7,-.45],[-.45,-.45]];points.forEach(([px,py],i)=>i?cross.lineTo(px,py):cross.moveTo(px,py));cross.closePath();head.holes.push(cross);
  const cap=extrude(head,1.5,2,screwMaterial);cap.position.x=x;cap.position.z=-y;
  const nut=new THREE.Mesh(makeHexNutGeometry(5.5,2.4,1.5,.12),materials.solderTin);nut.position.set(x,-panelThickness-2.4,-y);root.add(nut);
 }
 return root;
}

function makeUsbCPanelPort(spec,panelThickness,materials){
 const root=new THREE.Group();
 function capsule(width,height){
  const path=new THREE.Path(),radius=height/2,offset=(width-height)/2;
  path.moveTo(-offset,-radius);path.lineTo(offset,-radius);
  path.absarc(offset,0,radius,-Math.PI/2,Math.PI/2,false);
  path.lineTo(-offset,radius);path.absarc(-offset,0,radius,Math.PI/2,3*Math.PI/2,false);path.closePath();
  return path;
 }
 function extrusion(shape,depth,y,material){
  const geometry=new THREE.ExtrudeGeometry(shape,{depth,bevelEnabled:false,curveSegments:32});geometry.rotateX(-Math.PI/2);
  const mesh=new THREE.Mesh(geometry,material);mesh.position.y=y;root.add(mesh);return mesh;
 }
 const flange=new THREE.Shape(capsule(spec.bezel_width_mm,spec.bezel_height_mm).getPoints(32));flange.holes.push(capsule(8.9,3.5));
 extrusion(flange,spec.bezel_depth_mm,0,materials.nylonBlack);
 const shell=new THREE.Shape(capsule(8.9,3.5).getPoints(32));shell.holes.push(capsule(8.3,2.9));
 extrusion(shell,.28,spec.bezel_depth_mm-.18,materials.chrome);
 const interior=new THREE.Mesh(new THREE.BoxGeometry(8, .25, 2.6),materials.darkBore);interior.position.y=.6;root.add(interior);
 const tongue=new THREE.Mesh(new THREE.BoxGeometry(6.7,.3,.65),materials.nylonBlack);tongue.position.y=1.35;root.add(tongue);
 const contactGeo=new THREE.BoxGeometry(.2,.08,.23);
 for(let row of [-1,1])for(let i=0;i<12;i++){
  const contact=new THREE.Mesh(contactGeo,materials.brass);contact.position.set((i-5.5)*.5,1.53,row*.23);root.add(contact);
 }
 const rear=spec.rear_body_length_mm;
 const body=new THREE.Mesh(new THREE.BoxGeometry(spec.body_width_mm,rear,spec.body_height_mm),materials.nylonBlack);body.position.y=-rear/2;root.add(body);
 for(const sign of [-1,1]){
  const latch=new THREE.Mesh(new THREE.BoxGeometry(1.2,8,4.27),materials.nylonBlack);latch.position.set(sign*6.4,-6,0);root.add(latch);
 }
 return root;
}

function makeStereoPanelJack(panelThickness,materials){
 // Photo-based visualization of the linked generic socket, not a supplier CAD model.
 // +Y faces the user; the black body shoulder seats on the rear panel face.
 const jack=new THREE.Group(),rear=-panelThickness;
 const body=new THREE.Mesh(new THREE.BoxGeometry(16,16,16),materials.nylonBlack);
 body.position.y=rear-8;jack.add(body);
 function lathe(profile,material){
  const mesh=new THREE.Mesh(new THREE.LatheGeometry(profile.map(p=>new THREE.Vector2(...p)),48),material);jack.add(mesh);return mesh;
 }
 // Open socket: black threaded bushing with a metallic inner sleeve and lip.
 lathe([[3.2,rear-5],[5.65,rear-5],[5.9,rear],[5.9,5.6],[5.65,6],[3.75,6],[3.5,5.65],[3.2,5.65],[3.2,rear-5]],materials.nylonBlack);
 lathe([[3.18,3.8],[3.55,3.8],[3.55,5.7],[3.35,5.9],[3.18,5.9],[3.18,3.8]],materials.chrome);
 const bore=new THREE.Mesh(new THREE.CylinderGeometry(3.16,3.16,10,32),materials.darkBore);bore.position.y=-1.3;jack.add(bore);
 // Thread ridges on the exposed neck; washer and nut clamp the sheet from the front.
 class BarrelThread extends THREE.Curve{
  getPoint(t,target=new THREE.Vector3()){
   const a=t*(panelThickness+5.4)/.8*Math.PI*2;
   return target.set(5.9*Math.cos(a),rear+t*(panelThickness+5.4),5.9*Math.sin(a));
  }
 }
 jack.add(new THREE.Mesh(new THREE.TubeGeometry(new BarrelThread(),240,.1,5,false),materials.nylonBlack));
 lathe([[6.05,0],[8.1,0],[8.1,.65],[6.05,.65],[6.05,0]],materials.blackHardware);
 const nut=new THREE.Mesh(makeHexNutGeometry(14,2.2,6.05,.18),materials.blackHardware);nut.position.y=.65;nut.rotation.y=Math.PI/6;jack.add(nut);
 // Nickel contact plates down opposite body walls, as visible in the product photo.
 for(const x of [-8.05,8.05]){
  const strip=new THREE.Mesh(new THREE.BoxGeometry(.25,12,4),materials.solderTin);
  strip.position.set(x,rear-8,0);jack.add(strip);
 }
 // Three pierced solder tabs for tip, ring and sleeve, with their insulating support.
 for(const [x,z,length] of [[-5,-4,4.5],[5,-4,4.5],[0,5,6]]){
  const support=new THREE.Mesh(new THREE.BoxGeometry(3.2,1.5,2.2),materials.nylonBlack);
  support.position.set(x,rear-16,z);jack.add(support);
  const tab=new THREE.Shape();tab.moveTo(-1.35,0);tab.lineTo(1.35,0);tab.lineTo(1.35,length-.5);tab.lineTo(.85,length);tab.lineTo(-.85,length);tab.lineTo(-1.35,length-.5);tab.closePath();
  const hole=new THREE.Path();hole.absarc(0,length-1.6,.65,0,Math.PI*2,true);tab.holes.push(hole);
  const geometry=new THREE.ExtrudeGeometry(tab,{depth:.45,bevelEnabled:false});geometry.rotateZ(Math.PI);
  const lug=new THREE.Mesh(geometry,materials.solderTin);lug.position.set(x,rear-16,z);jack.add(lug);
 }
 return jack;
}

// Visible thread, domed socket head, spacer, washer and bored rear hex nut.
function makeCoverFastener(stack,metal,screwMaterial){
 const group=new THREE.Group(),top=stack.coverTop;
 const headProfile=[[0,0],[2.35,0],[2.35,.35],[2.27,.7],[2.05,1.05],[1.65,1.35],[.92,1.35],[.92,.65],[0,.65],[0,0]].map(p=>new THREE.Vector2(...p));
 const head=new THREE.Mesh(new THREE.LatheGeometry(headProfile,40),screwMaterial);head.position.y=top;group.add(head);
 const socket=new THREE.Shape();socket.absarc(0,0,.92,0,Math.PI*2,false);
 const hex=new THREE.Path();
 for(let i=0;i<6;i++){
  const a=-i*Math.PI/3,r=.75/Math.cos(Math.PI/6);
  if(i===0)hex.moveTo(r*Math.cos(a),r*Math.sin(a));else hex.lineTo(r*Math.cos(a),r*Math.sin(a));
 }
 hex.closePath();socket.holes.push(hex);
 const socketGeometry=new THREE.ExtrudeGeometry(socket,{depth:.7,bevelEnabled:false});socketGeometry.rotateX(-Math.PI/2);
 const socketRim=new THREE.Mesh(socketGeometry,screwMaterial);socketRim.position.y=top+.65;group.add(socketRim);
 const shaft=new THREE.Mesh(new THREE.CylinderGeometry(1.02,1.02,stack.coverScrewLength,24),screwMaterial);shaft.position.y=top-stack.coverScrewLength/2;group.add(shaft);
 class ThreadCurve extends THREE.Curve{
  getPoint(t,target=new THREE.Vector3()){
   const a=t*stack.coverScrewLength/.45*Math.PI*2;
   return target.set(1.13*Math.cos(a),top-stack.coverScrewLength+t*stack.coverScrewLength,1.13*Math.sin(a));
  }
 }
 group.add(new THREE.Mesh(new THREE.TubeGeometry(new ThreadCurve(),560,.12,5,false),screwMaterial));
 function ring(outer,inner,height,y,material=metal){
  const profile=[[inner,0],[outer,0],[outer,height],[inner,height],[inner,0]].map(p=>new THREE.Vector2(...p));
  const mesh=new THREE.Mesh(new THREE.LatheGeometry(profile,32),material);mesh.position.y=y;group.add(mesh);
 }
 ring(2.1,1.35,stack.coverBottom,0);
 ring(2.5,1.35,.5,-stack.baseThickness-.5);
 const nut=new THREE.Mesh(makeHexNutGeometry(5,2,1.25,.12),metal);nut.position.y=-stack.baseThickness-2.5;group.add(nut);
 return group;
}
