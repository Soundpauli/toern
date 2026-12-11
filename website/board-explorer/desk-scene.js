import * as THREE from 'three';

export const deskScenes=[
 {id:'oak',name:'Dark oak · window light'},
 {id:'blue',name:'Blue sketch'},
 {id:'white',name:'Grainy white-grey'}
];

// A photographic sphere and one textured solid desk: no animated scenery,
// extra shadow lights, postprocessing or per-frame texture work.
export function addDeskScene({scene,bounds,preset='blue',workspace}){
 const group=new THREE.Group();group.name='Dark oak desk';scene.add(group);
 const center=bounds.getCenter(new THREE.Vector3()),floorY=bounds.min.y-.18;
 let oakBuilt=false,panorama=null;
 const loader=new THREE.TextureLoader();
 function buildOak(){
  oakBuilt=true;
  const wood=loader.load('./assets/desk-oak-table.webp');
  wood.colorSpace=THREE.SRGBColorSpace;wood.wrapS=wood.wrapT=THREE.RepeatWrapping;
  wood.repeat.set(2,2);wood.anisotropy=4;
  const table=new THREE.Mesh(new THREE.BoxGeometry(1100,28,800),new THREE.MeshStandardMaterial({map:wood,color:0xbdb6aa,roughness:.72,metalness:0}));
  table.position.set(center.x,floorY-14,center.z-60);table.receiveShadow=true;table.castShadow=true;group.add(table);
  const room=loader.load('./assets/desk-oak-room.webp');room.colorSpace=THREE.SRGBColorSpace;
  // Project the sphere to the far depth plane, independent of the CAD camera's
  // adaptive near/far clipping. It surrounds every orbit without exposing an edge.
  const material=new THREE.ShaderMaterial({
   uniforms:{room:{value:room}},side:THREE.BackSide,depthWrite:false,depthTest:true,
   vertexShader:'varying vec2 vUv; void main(){vUv=uv;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.0);gl_Position.z=gl_Position.w*0.99999;}',
   fragmentShader:'uniform sampler2D room; varying vec2 vUv; void main(){gl_FragColor=texture2D(room,vUv); #include <colorspace_fragment>\n}'
  });
  // Shader chunks must start on a fresh line.
  material.fragmentShader=material.fragmentShader.replace('; #include',';\n#include');
  panorama=new THREE.Mesh(new THREE.SphereGeometry(6000,48,24),material);
  panorama.name='360° photographic room';panorama.position.copy(center);panorama.rotation.y=-Math.PI*.35;
  panorama.frustumCulled=false;panorama.renderOrder=-10;scene.add(panorama);
 }
 function setPreset(id){
  const oak=id==='oak';
  if(oak&&!oakBuilt)buildOak();
  group.userData.enabled=oak;group.visible=oak;
  if(panorama)panorama.visible=oak;
  scene.background=null;
  if(workspace)workspace.dataset.background=id;
 }
 setPreset(preset);
 return {group,floorY,setPreset};
}
