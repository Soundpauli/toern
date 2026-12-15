import * as THREE from 'three';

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
  const part={ref,title:`Teensy male header · row ${index+1}`,value:'1×24 · 2.54 mm',footprint:'24 gold male contacts',category:'I/O',assembly:'accessory',description:'Separate 24-contact male header row on the Teensy. Mates with two of the four J28–J31 low-profile 1×12 sockets.',pads:[],x:byRef.get('U6')?.x??center.x,z:(byRef.get('U6')?.z??center.z)+(index?7.62:-7.62),height:center.y,angle:0,side:'Assembly',lcsc:'',datasheet:'',caution:'',housing:true};
  parts.push(part);byRef.set(ref,part);roots.push(header);hardware.push(header);
 }
 scene.attach(module);roots.push(module);
 for(const ref of ['J28','J29','J30','J31']){
  const socket=objects.get(ref);if(!socket)continue;
  scene.attach(socket);roots.push(socket);hardware.push(socket);
 }
 return {roots,hardware};
}
