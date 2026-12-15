import * as THREE from 'three';
import { makeJstPlug } from './housing-assembly.js?v=teensy-jst-20261215';

// Viewer-only harnesses. Coordinates and nets come from the current PCB data.
// Local +Y is the panel front; the PCB component face points towards -Y.
export function addModularWiring({data,byRef,boxes,boardPoint,position,register,panelJacks,pjGroup,dinGroup,usbGroup,matrixGroup}){
 const groups=[],routes=[];
 const colors={black:0x202126,red:0xc9332d,yellow:0xe2bc32,blue:0x4178bd,green:0x499a64,white:0xe5e5dc,purple:0x9671be,orange:0xdc813a};
 const tin=new THREE.MeshStandardMaterial({color:0xb8bec3,roughness:.5,metalness:.7});
 const plugBlack=new THREE.MeshStandardMaterial({color:0x22252a,roughness:.67});
 const insulation=new Map();
 const vec=p=>Array.isArray(p)?new THREE.Vector3(...p):p.clone();
 function bead(group,point,r=.48){const mesh=new THREE.Mesh(new THREE.SphereGeometry(r,10,8),tin);mesh.position.copy(point);group.add(mesh);}
 function wire(group,points,color,radius=.4,from,to){
  const curve=new THREE.CatmullRomCurve3(points.map(vec),false,'centripetal');
  if(!insulation.has(color))insulation.set(color,new THREE.MeshStandardMaterial({color,roughness:.76,metalness:0}));
  const mesh=new THREE.Mesh(new THREE.TubeGeometry(curve,Math.max(32,Math.ceil(curve.getLength()/2)),radius,8,false),insulation.get(color));mesh.userData.assemblyWire=true;const endpoint=/^(J\d+)\.(\d+)$/.exec(to)||/^(J\d+)\.(\d+)$/.exec(from);if(endpoint){mesh.userData.connectorRef=endpoint[1];mesh.userData.connectorPin=Number(endpoint[2]);}mesh.userData.attachmentRef=group.userData.attachmentRef;mesh.userData.attachmentEnd=group.userData.attachmentRef==='MATRIX'?'end':'start';group.add(mesh);
  bead(group,vec(points[0]));
  routes.push({from,to,color,radius,length_mm:Math.round(curve.getLength()),points:points.map(p=>vec(p).toArray())});
 }
 function harness(owner,ref,title,description,ownerRef,build){
  const group=new THREE.Group();group.name=title;group.userData.assemblyHarness=true;group.userData.attachmentRef=ownerRef;owner.add(group);groups.push(group);
  const start=routes.length;build(group);
  const part=register(ref,title,description,group,`${routes.length-start} insulated leads`);
  part.cableOwnerRef=ownerRef;part.wiring=routes.slice(start);
  return part;
 }
 const plugs=new Map();
 function connector(ref,group){
  if(plugs.has(ref))return plugs.get(ref);
  const part=byRef.get(ref);if(!part)throw new Error(`Missing cable destination ${ref}`);
  const pads=part.pads.filter(p=>/^\d+$/.test(p.number)).sort((a,b)=>+a.number-+b.number);
  const center=boardPoint({x:(pads[0].x+pads.at(-1).x)/2,z:(pads[0].z+pads.at(-1).z)/2},ref==='J24'?8.5:5.1);
  const first=boardPoint(pads[0],0),last=boardPoint(pads.at(-1),0),axis=last.clone().sub(first);
  const angle=Math.atan2(-axis.z,axis.x);
  let plug;
  if(ref==='J24'){
   plug=new THREE.Mesh(new THREE.BoxGeometry(5*2.54+.8,3.2,2.7),plugBlack);plug.position.copy(center);plug.rotation.y=angle;
   for(const pad of pads){const pin=new THREE.Mesh(new THREE.CylinderGeometry(.3,.3,3,8),tin);pin.position.copy(boardPoint(pad,5.5));group.add(pin);}
  }else{plug=makeJstPlug(pads.length,center,angle,ref);plug.rotateX(Math.PI);}
  group.add(plug);
  const ends=new Map(pads.map(p=>[p.number,boardPoint(p,ref==='J24'?10.1:9.6)]));plugs.set(ref,ends);return ends;
 }
 function padEnd(ref,pin){const pad=byRef.get(ref)?.pads.find(p=>p.number===String(pin));if(!pad)throw new Error(`${ref}.${pin} absent`);return boardPoint(pad,-.04);}
 function lug(jack,contact){
  const local={tip:[2.25,-15.6,-1.1],ring:[-2.25,-15.6,-1.1],sleeve:[0,-16.4,2.2]}[contact];
  return position(jack.x+local[0],jack.y-local[2],local[1]);
 }
 function rearRoute(start,end,lane=0){
  const depth=-37-lane*.75;
  return [start,start.clone().add(new THREE.Vector3(0,-5,0)),new THREE.Vector3(start.x,depth,start.z-5),new THREE.Vector3(end.x,depth,end.z+7),end.clone().add(new THREE.Vector3(0,-5,0)),end];
 }
 for(const jack of panelJacks){
  const isMidi=jack.header==='J3'||jack.header==='J17',spare=!jack.header;
  const mappings=isMidi?[['tip','2',colors.yellow],['ring','3',colors.blue],...(jack.header==='J17'?[['sleeve','1',colors.black]]:[])]:[['tip','1',colors.yellow],['sleeve','2',colors.black]];
  const description=spare?'Three short, loose tip/ring/sleeve leads on the spare jack below SC. No PCB connection or electrical function assigned.':isMidi?`${jack.header} solder-pad harness: tip → pad 2, ring → pad 3${jack.header==='J17'?', sleeve → pad 1 (GND)':'; input sleeve left unconnected'}. Wires run in the gap between the PCB underside and panel.`:`Two-wire JST-PH harness: tip → ${jack.header}.1, sleeve → ${jack.header}.2 (GND). Ring left unconnected.`;
  harness(pjGroup,`WIRE.${jack.ref}`,`${jack.title} cable`,description,jack.ref,group=>{
   if(spare){
    ['tip','ring','sleeve'].forEach((contact,i)=>{const start=lug(jack,contact),end=position(jack.x-9+i*2,jack.y-3,-31);wire(group,[start,start.clone().add(new THREE.Vector3(0,-7,0)),end.clone().add(new THREE.Vector3(3,-2,-2)),end],[colors.purple,colors.blue,colors.black][i],.4,`${jack.ref}.${contact}`,'Unassigned loose end');bead(group,end,.35);});return;
   }
   const ends=isMidi?null:connector(jack.header,group);
   mappings.forEach(([contact,pin,color],i)=>{
    const start=lug(jack,contact),end=isMidi?padEnd(jack.header,pin):ends.get(pin);
    const points=isMidi?[start,start.clone().add(new THREE.Vector3(0,-5,-4)),new THREE.Vector3(start.x,-6-i*.85,start.z-9),new THREE.Vector3(end.x,-6-i*.85,end.z+8),end.clone().add(new THREE.Vector3(0,2.5,0)),end]:rearRoute(start,end,i);
    wire(group,points,color,.4,`${jack.ref}.${contact}`,`${jack.header}.${pin}`);if(isMidi)bead(group,end);
   });
  });
 }
 // Centre contact is pin 6 in the centre-6 DIN-8 convention. Preserve the
 // model's key-left orientation; physical socket markings take precedence.
 const dinPins=[8,3,5,2,4,1,7,6];
 const dinAssignments={1:['J24','1',colors.black],2:['J24','2',colors.red],3:['J24','3',colors.green],4:['J24','4',colors.blue],5:['J24','5',colors.yellow],6:['J13','1',colors.orange],7:['J13','2',colors.purple],8:['J13','3',colors.white]};
 const dinPart=harness(dinGroup,'WIRE.DIN.MOD','8-pin DIN harness','DIN 1–5 → J24 1–5 (GND, +5V, SDA, SCL, GPIO27). DIN 6–8 → J13 1–3 (GPIO2, GPIO4, GPIO3). J24 uses a 2.54 mm mating pin header; J13 uses a five-position JST-PH plug with three populated wires. Numbering uses the centre-6 DIN-8 convention; verify markings on the purchased socket.', 'DIN.MOD',group=>{
  const j24=connector('J24',group),j13=connector('J13',group);
  data.dinPort.contact_positions_mm.forEach(([x,y],i)=>{
   const pin=dinPins[i],[ref,pad,color]=dinAssignments[pin],start=position(data.dinPort.center_mm[0]+x,data.dinPort.center_mm[1]+y,-15.6),end=(ref==='J24'?j24:j13).get(pad);
   wire(group,rearRoute(start,end,i*.45),color,.42,`DIN.MOD.${pin}`,`${ref}.${pad}`);
  });
 });
 dinPart.caution='Check the moulded DIN pin numbers on the exact socket before soldering. This is a custom expansion connection carrying +5 V and GPIO/I²C, not a MIDI pinout.';
 harness(matrixGroup,'WIRE.MATRIX.MOD','Matrix power and data cable','J9.1 data (yellow), J9.2 GND (black), J9.3 switched supply (red). Routed around the PCB left edge, through the 15 × 9 mm matrix cable opening, to three solder pads on the rear of the matrix FPC. Routing is illustrative.','MATRIX',group=>{
  const ends=connector('J9',group),[sx,sy]=data.matrixCableSlot;
  [colors.yellow,colors.black,colors.red].forEach((color,i)=>{
   const end=position(sx+(i-1)*1.3,sy,.14),start=ends.get(String(i+1)),lane=(i-1)*1.25;
   wire(group,[start,start.clone().add(new THREE.Vector3(0,-4,0)),new THREE.Vector3(-85+lane,-25,start.z-5),new THREE.Vector3(-85+lane,-6,start.z-11),new THREE.Vector3(-85+lane,-5,end.z+7),new THREE.Vector3(end.x,-5,end.z),position(sx+(i-1)*1.3,sy,-2.8),end],color,.38,`J9.${i+1}`,['Matrix DIN','Matrix GND','Matrix +V'][i]);
   const pad=new THREE.Mesh(new THREE.BoxGeometry(.95,.12,2.2),tin);pad.position.copy(position(sx+(i-1)*1.3,sy,.34));group.add(pad);bead(group,end,.35);
  });
 });
 for(const spec of data.usbC.ports){
  const host=spec.pcb_header==='J34';
  const mapping=[[colors.red,'1','5V-HOST'],[colors.white,'2','D−'],[colors.blue,'3','D+'],[colors.black,'4','GND']];
  const usbHarness=harness(usbGroup,host?'WIRE.USB.MOD':'WIRE.USB.MOD.POWER',`USB-C ${spec.role} cable`,`Four-wire pigtail from ${spec.ref} to ${spec.pcb_header}; red VBUS, white D−, blue D+, black GND.`,spec.ref,group=>{
   const ends=connector(spec.pcb_header,group);
   mapping.forEach(([color,pin,signal],i)=>{const start=position(spec.center_mm[0]+(i-1.5)*1.05,spec.center_mm[1],-data.usbC.rear_body_length_mm),end=ends.get(pin);wire(group,rearRoute(start,end,i*.6),color,.4,`${spec.ref}.${signal}`,`${spec.pcb_header}.${pin}`);});
  });
  usbHarness.caution=host?'J34 host selectors JP2/JP3 remain a PCB configuration requirement.':'J35 is on the J33 host branch: pin 1 is 5V-HOST. POWER is the requested panel label; this is not the J4 device/power interface. Use one host receptacle at a time.';
 }

 return {groups,routes};
}
