import * as THREE from 'three';

// Dimensions are millimetres; the header is parented to the metre-scale CAD PCB.
export function makeTeensyHeader(row,{pinBottom=-7.2,pinTop=2.3,pinMaterial,plasticMaterial}={}){
 const header=new THREE.Group(),rz=row?7.62:-7.62;
 header.name=`U6.HEADER${row+1}`;header.userData.teensyHeader=true;header.scale.setScalar(.001);
 const pins=new THREE.InstancedMesh(new THREE.BoxGeometry(.64,pinTop-pinBottom,.64),pinMaterial||new THREE.MeshStandardMaterial({color:0xd8b04c,roughness:.26,metalness:.88}),24);
 const matrix=new THREE.Matrix4();
 for(let col=0;col<24;col++)pins.setMatrixAt(col,matrix.makeTranslation((col-11.5)*2.54,(pinTop+pinBottom)/2,rz));
 pins.instanceMatrix.needsUpdate=true;pins.name='24 gold header pins';
 const spacer=new THREE.Mesh(new THREE.BoxGeometry(24*2.54,2.54,2.54),plasticMaterial||new THREE.MeshStandardMaterial({color:0x17191c,roughness:.65}));
 spacer.name='Black plastic pin spacer';spacer.position.set(0,-1.27,rz);
 header.add(pins,spacer);
 return header;
}

// Four existing 1x12 low-profile socket models stay distinct; do not combine
// them into two imaginary 1x24 female strips. All transforms remain unchanged.
export function separateTeensy({scene,objects,boxes,pickMeshes,parts,byRef}){
 const module=objects.get('U6');if(!module)return {roots:[],hardware:[]};
 const roots=[],hardware=[];
 const headers=module.children.filter(node=>node.userData.teensyHeader);
 for(const [index,header] of headers.entries()){
  const ref=`U6.HEADER${index+1}`;scene.attach(header);header.name=ref;
  header.traverse(mesh=>{if(mesh.isMesh){mesh.userData.ref=ref;mesh.castShadow=true;mesh.receiveShadow=true;if(!pickMeshes.includes(mesh))pickMeshes.push(mesh);}});
  objects.set(ref,header);const box=new THREE.Box3().setFromObject(header);boxes.set(ref,box);
  const center=box.getCenter(new THREE.Vector3());
  const part={ref,title:`Teensy male header · row ${index+1}`,value:'1×24 · 2.54 mm',footprint:'1×24 male header · black plastic spacer',category:'I/O',assembly:'accessory',description:'Separate 24-contact male header row on the Teensy. Mates with two of the four J28–J31 low-profile 1×12 sockets.',pads:[],x:byRef.get('U6')?.x??center.x,z:(byRef.get('U6')?.z??center.z)+(index?7.62:-7.62),height:center.y,angle:0,side:'Assembly',lcsc:'',datasheet:'',caution:'',housing:true};
  parts.push(part);byRef.set(ref,part);roots.push(header);hardware.push(header);
 }
 scene.attach(module);roots.push(module);
 for(const ref of ['J28','J29','J30','J31']){
  const socket=objects.get(ref);if(!socket)continue;
  scene.attach(socket);roots.push(socket);hardware.push(socket);
 }
 return {roots,hardware};
}
