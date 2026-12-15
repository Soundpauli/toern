import * as THREE from 'three';

// JST PH/PHR manufacturer drawing, housing table and side view (page 3):
// https://jst.es/wp-content/uploads/2025/06/ph-connector.pdf
// PHR-n: pitch 2, width 2*(n-1)+3.8, depth 4.5, height 6.85 mm.
// The legacy mounting datum is 5.1 mm above the carrier datum; +Y is wire exit.
export function makeJstPlug(pins,position,rotationY=0,ref=''){
 if(!Number.isInteger(pins)||pins<2||pins>16)throw new Error('Invalid PH circuit count');
 const width=2*(pins-1)+3.8,depth=4.5,height=6.85,bottom=-2.35,top=4.5;
 const root=new THREE.Group();root.name=`JST PHR-${pins}${ref?` · ${ref}`:''}`;
 root.position.copy(position);root.rotation.y=rotationY;
 const nylon=new THREE.MeshStandardMaterial({color:0xe9e5d9,roughness:.72});
 const contact=new THREE.MeshStandardMaterial({color:0xbdb6a3,roughness:.45,metalness:.8});
 const ports=Array.from({length:pins},(_,i)=>new THREE.Vector3((i-(pins-1)/2)*2,top,0));
 const shape=new THREE.Shape();shape.moveTo(-width/2,-depth/2);shape.lineTo(width/2,-depth/2);shape.lineTo(width/2,depth/2);shape.lineTo(-width/2,depth/2);shape.closePath();
 for(const port of ports){const hole=new THREE.Path();hole.absarc(port.x,0,.68,0,Math.PI*2,true);shape.holes.push(hole);}
 const geometry=new THREE.ExtrudeGeometry(shape,{depth:height,bevelEnabled:false,curveSegments:12});geometry.rotateX(-Math.PI/2);geometry.translate(0,bottom,0);
 const shell=new THREE.Mesh(geometry,nylon);shell.name='PHR nylon housing · wire-entry cavities';root.add(shell);
 for(const port of ports){
  // Recessed female crimp barrel and the terminal retention inspection window.
  const barrel=new THREE.Mesh(new THREE.CylinderGeometry(.45,.45,2,12,1,true),contact);barrel.position.set(port.x,bottom+1.5,0);root.add(barrel);
  const window=new THREE.Mesh(new THREE.BoxGeometry(.8,1.65,.08),new THREE.MeshStandardMaterial({color:0x78766d,roughness:.9}));window.position.set(port.x,-.4,depth/2+.001);root.add(window);
  const rib=new THREE.Mesh(new THREE.BoxGeometry(.35,.5,.5),nylon);rib.position.set(port.x,top-.25,depth/2-.25);root.add(rib);
 }
 const lock=new THREE.Mesh(new THREE.BoxGeometry(Math.min(width-1,4),.6,.5),nylon);lock.position.set(0,top-1.3,depth/2-.25);lock.name='Friction-lock shoulder';root.add(lock);
 root.userData.jstPlug={ref,pins,width,depth,height,ports:ports.map(p=>p.toArray())};
 root.traverse(node=>{if(node.isMesh){node.castShadow=true;node.receiveShadow=true;}});
 return root;
}

// Bind lead ends to the actual connector ports before capturing assembly poses.
// Port assignments remain explicit during all later inspection transforms.
export function bindJstHarnesses(roots){
 const plugs=[],wires=[];
 for(const root of roots)root.traverse(node=>{if(node.userData.jstPlug)plugs.push(node);if(node.userData.assemblyWire)wires.push(node);});
 const defaults={MATRIX:'J9',BAT1:'J16',SPK1:'J10',PJ3:'J27',PJ4:'J25',PJ5:'J26'};
 const used=new Map();
 for(const wire of wires){
  const ref=wire.userData.connectorRef||wire.userData.harnessRef||defaults[wire.userData.attachmentRef];
  const plug=plugs.find(p=>p.userData.jstPlug.ref===ref);if(!plug)continue;
  wire.updateWorldMatrix(true,false);plug.updateWorldMatrix(true,false);
  const parameters=wire.geometry.parameters,path=parameters.path;
  const attachment=wire.userData.attachmentEnd||(wire.userData.attachmentRef==='SPK1'?'start':'end');
  const freeStart=attachment==='end';
  const old=path.getPoint(freeStart?0:1).applyMatrix4(wire.matrixWorld);
  const ports=plug.userData.jstPlug.ports.map(p=>new THREE.Vector3(...p).applyMatrix4(plug.matrixWorld));
  if(!used.has(plug))used.set(plug,new Set());
  let pin=wire.userData.connectorPin?wire.userData.connectorPin-1:-1;
  if(pin<0)pin=ports.reduce((best,p,i)=>!used.get(plug).has(i)&&(best<0||p.distanceTo(old)<ports[best].distanceTo(old))?i:best,-1);
  if(pin<0||pin>=ports.length)throw new Error(`Missing ${ref} wire port`);
  used.get(plug).add(pin);
  const inverse=wire.matrixWorld.clone().invert(),port=ports[pin].clone().applyMatrix4(inverse);
  const exit=ports[pin].clone().add(new THREE.Vector3(0,2,0).transformDirection(plug.matrixWorld).multiplyScalar(2)).applyMatrix4(inverse);
  const points=path.points.map(p=>p.clone());
  if(freeStart){points[0]=port;points.splice(1,0,exit);}else{points[points.length-1]=port;points.splice(points.length-1,0,exit);}
  const original=wire.geometry;
  wire.geometry=new THREE.TubeGeometry(new THREE.CatmullRomCurve3(points,false,'centripetal'),Math.max(48,parameters.tubularSegments),parameters.radius,parameters.radialSegments,false);
  original.dispose();
  wire.userData.connectorRef=ref;wire.userData.connectorPin=pin+1;
  // Object references stay out of glTF JSON extras.
  wire.jstConnector=plug;
 }
 return plugs;
}
