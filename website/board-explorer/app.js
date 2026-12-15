import { separateTeensy } from './teensy-assembly.js?v=teensy-jst-20261215-final';
import { createAssemblyViews } from './assembly-views.js?v=header-floor-20261215';
import { addDeskScene, deskScenes } from './desk-scene.js?v=branding-strip-center-20261209';
import * as THREE from 'three';
import { OrbitControls } from 'three/addons/controls/OrbitControls.js';
import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js';
import { mergeGeometries } from 'three/addons/utils/BufferGeometryUtils.js';
import { addEncoderAssemblies } from './encoder-assemblies.js?v=branding-strip-center-20261209';
import { addHousingAssembly } from './housing-assembly.js?v=pj392a-clearance-20261215-final';
import { createLightRenderer } from './led-lighting.js';
import { addSpeakerAssembly } from './speaker-assembly.js?v=teensy-jst-20261215';
import { addMinimalHousing, addCaseDimensions } from './minimal-housing.js?v=teensy-jst-20261215';
import { applyMinimalPcb } from './minimal-pcb.js?v=branding-strip-center-20261209';
import { addModularAssembly } from './modular-assembly.js?v=teensy-jst-20261215';

const $ = (id) => document.getElementById(id);
$('dimensions-toggle').closest('label').hidden=false;
const embedded = document.body.classList.contains('embedded');
const requestedLayout=new URLSearchParams(location.search).get('layout');
const layout=['modular','minimal'].includes(requestedLayout)?requestedLayout:'desktop';
const modular=layout==='modular',minimal=layout==='minimal';
let minimalModel=null,dimensionsGroup=null,assemblyViews=null;
const boardTransform=new THREE.Matrix4();
for(const button of document.querySelectorAll('[data-layout]')){
 button.setAttribute('aria-pressed',button.dataset.layout===layout);
 button.onclick=()=>{
  if(button.dataset.layout===layout)return;
  const url=new URL(location.href);url.searchParams.set('layout',button.dataset.layout);url.hash='';location.assign(url);
 };
}
if(modular){
 document.title='TŒRN revJ · Modular 36 HP explorer';
 document.querySelector('.headline').textContent='Inside the modular instrument';
 document.querySelector('[data-view="top"]').textContent='Front';
 document.querySelector('[data-view="bottom"]').hidden=false;
 $('audio-jacks-toggle').closest('label').hidden=false;
 $('usb-port-toggle').closest('label').hidden=false;
 $('din-toggle').closest('label').hidden=false;
 $('cables-toggle').closest('label').hidden=false;
 for(const id of ['encoders','knobs','touch','speaker','foam','battery'])$(id+'-toggle')?.closest('label').setAttribute('hidden','');
}
if(minimal){
 document.title='TŒRN · Minimal-height PCB concept';
 document.querySelector('.headline').textContent='Minimal-height PCB concept';
 document.querySelector('.catalog-lede').textContent='Explore a mechanical concept with compact jacks and encoders mounted directly on the main PCB. The production PCB stays unchanged.';
 document.querySelector('[data-view="bottom"]').hidden=false;
 document.querySelector('[data-view="side"]').hidden=false;
 for(const id of ['speaker','foam','battery','pj'])$(id+'-toggle')?.closest('label').setAttribute('hidden','');
 $('encoders-toggle').closest('label').lastChild.textContent='Encoders';
 $('concept-note').hidden=false;
}
const esc = (s) => String(s ?? '').replace(/[&<>"']/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
const viewport = $('viewport'), canvas = $('scene');
const scene = new THREE.Scene();
const camera = new THREE.PerspectiveCamera(36, 1, 4, 800);
camera.position.set(0, 190, 155);
const renderer = new THREE.WebGLRenderer({canvas, antialias:true, alpha:true, powerPreference:'high-performance'});
renderer.setPixelRatio(Math.min(devicePixelRatio, 2));
renderer.setClearColor(0x000000, 0);
renderer.outputColorSpace = THREE.SRGBColorSpace;
renderer.toneMapping = THREE.ACESFilmicToneMapping;
renderer.toneMappingExposure = 1.0;
renderer.shadowMap.enabled = true;
renderer.shadowMap.type = THREE.VSMShadowMap;
// Static hardware needs a shadow refresh only when its layer/background changes.
renderer.shadowMap.autoUpdate = false;
renderer.shadowMap.needsUpdate = true;
$('layers-rail').addEventListener('change',()=>{renderer.shadowMap.needsUpdate=true;});
const lightRenderer=createLightRenderer(renderer);

function createStudioEnvironment(renderer){
 // Industrial-design product photography light tent: overhead softbox, warm front-left key,
 // cool right-rear rim strip, and dark negative-fill walls for realistic metal & matte acrylic contrast.
 const pmrem = new THREE.PMREMGenerator(renderer);
 const envScene = new THREE.Scene();
 envScene.background = new THREE.Color(0x1f2329);
 const panelGeo = new THREE.PlaneGeometry(1, 1);
 const addCard = (color, intensity, pos, rot, sx, sy) => {
  const mat = new THREE.MeshBasicMaterial({color: new THREE.Color(color).multiplyScalar(intensity), side: THREE.DoubleSide});
  const m = new THREE.Mesh(panelGeo, mat);
  m.position.set(...pos);
  m.rotation.set(...rot);
  m.scale.set(sx, sy, 1);
  envScene.add(m);
 };
 if(modular){
 // Overhead main diffuser softbox
 addCard(0xfffaf2, 2.6, [0, 14, 2], [Math.PI/2, 0, 0], 18, 12);
 // Front-left warm key softbox
 addCard(0xfff4e6, 2.0, [12, 8, 12], [0.45, -Math.PI/4, 0], 12, 8);
 // Cool right-rear rim strip (defines anodized knobs & matte acrylic edges)
 addCard(0xd4e4ff, 2.4, [-12, 7, -11], [-0.4, Math.PI/4, 0], 16, 4.5);
 // Subtle side fill card
 addCard(0xe6ecf5, 1.1, [-15, 4, 4], [0, Math.PI/2, 0], 10, 6);
 // Soft neutral studio floor bounce
 addCard(0xc8ccd2, 0.45, [0, -10, 0], [-Math.PI/2, 0, 0], 28, 28);
 }else{
 // One large daylight window and the room's soft wall/floor bounce.
 addCard(0xf1f5ff,3.0,[-12,9,-7],[0,Math.PI/2,0],14,18);
 addCard(0xc9c5b9,.35,[0,-10,0],[-Math.PI/2,0,0],28,28);
 }
 const env = pmrem.fromScene(envScene, 0.045);
 panelGeo.dispose();
 envScene.traverse(o => { if (o.material) o.material.dispose(); });
 pmrem.dispose();
 return env.texture;
}

scene.environment = createStudioEnvironment(renderer);
scene.environmentIntensity = .72;
// Modular orbits around the panel's vertical axis rather than its face normal.
if(modular)camera.up.set(0,0,-1);
const controls = new OrbitControls(camera, canvas);
controls.enableDamping = true;
if(embedded){
controls.enableZoom = false;
canvas.addEventListener('wheel',event=>{controls.enableZoom=event.ctrlKey||event.metaKey;},{capture:true,passive:true});
canvas.addEventListener('touchstart',event=>{controls.enableZoom=event.touches.length>1;},{passive:true});
}
controls.dampingFactor = .09;
controls.minDistance = 6;
controls.maxDistance = 650;
controls.target.set(0, 2, 0);

// Camera-relative soft studio rig: key comes from the viewer's side, angled up-left enough
// to sculpt 3D form and cast a visible soft shadow beside the housing (not hidden directly behind it).
scene.add(new THREE.HemisphereLight(0xf4f7fb, 0x484e57, modular?.52:.9));
const keyLight = new THREE.DirectionalLight(0xfff9f2, modular?1.72:1.4);
keyLight.position.set(62, 190, 92);
keyLight.castShadow = !modular;
keyLight.shadow.mapSize.set(2048, 2048);
keyLight.shadow.camera.near = 40;
keyLight.shadow.camera.far = 520;
keyLight.shadow.camera.left = -165;
keyLight.shadow.camera.right = 165;
keyLight.shadow.camera.top = 145;
keyLight.shadow.camera.bottom = -145;
keyLight.shadow.bias = -0.0005;
keyLight.shadow.normalBias = 0.45;
keyLight.shadow.radius = 4;
keyLight.shadow.blurSamples = 8;
scene.add(keyLight);
scene.add(keyLight.target);

const fillLight = new THREE.DirectionalLight(0xe2ecf8, modular?.62:.35);
fillLight.position.set(-145, 95, -65);
scene.add(fillLight);
scene.add(fillLight.target);

const rimLight = new THREE.DirectionalLight(0xeef4ff, modular?.78:.15);
rimLight.position.set(-35, 85, -170);
scene.add(rimLight);
scene.add(rimLight.target);

const _lightForward = new THREE.Vector3(), _lightRight = new THREE.Vector3(), _lightUp = new THREE.Vector3();
function updateCameraLights(){
 if(modular&&assemblyViews?.mode!=='side-by-side'){
  _lightForward.subVectors(camera.position,controls.target).normalize();
  _lightRight.set(1,0,0).applyQuaternion(camera.quaternion);
  _lightUp.set(0,1,0).applyQuaternion(camera.quaternion);
  keyLight.position.copy(controls.target).addScaledVector(_lightForward,230*.88).addScaledVector(_lightRight,-230*.24).addScaledVector(_lightUp,230*.40);
  fillLight.position.copy(controls.target).addScaledVector(_lightForward,230*.84).addScaledVector(_lightRight,230*.45).addScaledVector(_lightUp,230*.18);
  rimLight.position.copy(controls.target).addScaledVector(_lightForward,-230*.72).addScaledVector(_lightRight,230*.25).addScaledVector(_lightUp,230*.58);
  for(const light of [keyLight,fillLight,rimLight])light.target.position.copy(controls.target);
  return;
 }
 // Fixed daylight for the desktop and minimal layouts. Orbiting does not move
 // the window or make the tabletop highlights follow the camera.
 keyLight.position.set(-180,280,-90);keyLight.target.position.set(0,0,0);
 fillLight.position.set(180,120,100);fillLight.target.position.set(0,0,0);
 rimLight.position.set(0,150,-180);rimLight.target.position.set(0,0,0);
}

// Grounded studio shadow catcher + subtle radial contact AO (auto-hides in bottom view)
let studioFloorGroup = null, studioFloorY = -10, deskSetting=null;
let deskPreset='blue';
try{deskPreset=localStorage.getItem(modular?'toern-modular-background-v2':'toern-desk-setting-v2')||deskPreset;}catch{}
const allowedSettings=deskScenes.filter(p=>!modular||p.id!=='oak');
if(!allowedSettings.some(p=>p.id===deskPreset))deskPreset='blue';
$('desk-scene').replaceChildren(...allowedSettings.map(p=>{const option=document.createElement('option');option.value=p.id;option.textContent=p.name;return option;}));
$('desk-scene').value=deskPreset;
$('desk-scene').onchange=e=>{
 deskPreset=e.target.value;deskSetting?.setPreset(deskPreset);updateInspectionShadows();
 try{localStorage.setItem(modular?'toern-modular-background-v2':'toern-desk-setting-v2',deskPreset);}catch{}
};
function buildStudioFloor(bounds){
 deskSetting=addDeskScene({scene,bounds,preset:deskPreset,workspace:$('workspace')});
 const g = new THREE.Group();
 const y = deskSetting.floorY;
 studioFloorY = y;
 const center = bounds.getCenter(new THREE.Vector3());
 const size = bounds.getSize(new THREE.Vector3());
 // Soft directional cast shadow receiver
 const shadowPlane = new THREE.Mesh(
  new THREE.PlaneGeometry(520, 420),
  new THREE.ShadowMaterial({color: 0x0b0e14, opacity: .32, depthWrite: false})
 );
 shadowPlane.rotation.x = -Math.PI / 2;
 shadowPlane.position.set(center.x, y, center.z);
 shadowPlane.receiveShadow = true;
 g.add(shadowPlane);
 // Soft radial ambient-occlusion contact shadow directly under the housing footprint
 const c = document.createElement('canvas');
 c.width = 256; c.height = 256;
 const ctx = c.getContext('2d');
 const grad = ctx.createRadialGradient(128, 128, 22, 128, 128, 122);
 grad.addColorStop(0, 'rgba(10,12,16,0.30)');
 grad.addColorStop(0.55, 'rgba(10,12,16,0.14)');
 grad.addColorStop(1, 'rgba(10,12,16,0.0)');
 ctx.fillStyle = grad;
 ctx.fillRect(0, 0, 256, 256);
 const aoTex = new THREE.CanvasTexture(c);
 const aoPlane = new THREE.Mesh(
  new THREE.PlaneGeometry(size.x * 1.32, size.z * 1.36),
  new THREE.MeshBasicMaterial({map: aoTex, transparent: true, depthWrite: false})
 );
 aoPlane.rotation.x = -Math.PI / 2;
 aoPlane.position.set(center.x, y + 0.04, center.z);
 g.add(aoPlane);
 scene.add(g);
 studioFloorGroup = deskSetting.group;studioFloorGroup.userData.contactShadows=g;studioFloorGroup.userData.floorY=y;g.userData.receiver=shadowPlane;g.userData.ao=aoPlane;
}
const modelGroup = new THREE.Group();
modelGroup.scale.setScalar(1000);
scene.add(modelGroup);
const raycaster = new THREE.Raycaster(), mouse = new THREE.Vector2();
const objects = new Map(), boxes = new Map(), labelNodes = new Map();
const pickMeshes = [];
// Oriented selection wireframe (object-local AABB → world). Drawn in a post-pass
// overlay scene after clearing depth so frosted acrylic never hides it.
const overlayScene=new THREE.Scene();
const _selLocalBox=new THREE.Box3(), _selCorner=new THREE.Vector3(), _selInv=new THREE.Matrix4();
const selectionOutline=new THREE.LineSegments(
 (()=>{
  const g=new THREE.BufferGeometry();
  g.setIndex(new THREE.BufferAttribute(new Uint16Array([0,1,1,2,2,3,3,0,4,5,5,6,6,7,7,4,0,4,1,5,2,6,3,7]),1));
  g.setAttribute('position',new THREE.BufferAttribute(new Float32Array(24),3));
  return g;
 })(),
 new THREE.LineBasicMaterial({color:0xff3b30,depthTest:false,depthWrite:false,toneMapped:false})
);
selectionOutline.visible=false;
selectionOutline.frustumCulled=false;
overlayScene.add(selectionOutline);
function writeSelectionCorners(corners){
 const pos=selectionOutline.geometry.attributes.position;
 for(let i=0;i<8;i++)pos.setXYZ(i,corners[i].x,corners[i].y,corners[i].z);
 pos.needsUpdate=true;
 selectionOutline.geometry.computeBoundingSphere();
}
function computeObjectLocalBox(object,target){
 target.makeEmpty();
 object.updateWorldMatrix(true,true);
 _selInv.copy(object.matrixWorld).invert();
 object.traverse(child=>{
  if(!child.isMesh||!child.geometry)return;
  if(child.material&&child.material.visible===false)return;
  const geo=child.geometry;
  if(!geo.boundingBox)geo.computeBoundingBox();
  const bb=geo.boundingBox;
  for(const x of [bb.min.x,bb.max.x])for(const y of [bb.min.y,bb.max.y])for(const z of [bb.min.z,bb.max.z]){
   _selCorner.set(x,y,z).applyMatrix4(child.matrixWorld).applyMatrix4(_selInv);
   target.expandByPoint(_selCorner);
  }
 });
 return target;
}
const pinGroup = new THREE.Group(); overlayScene.add(pinGroup);
let data, parts=[], byRef, boardRoot, selected, selectedPin=null, category='Connectors', query='';
let origin = new THREE.Vector3(), animation=null, pointerDown=null, currentView='iso';
let moduleVisible=true, teensyHardwareVisible=true, teensyAssembly={roots:[],hardware:[]}, ready=false;
let encodersVisible=true, encoderGroup, setEncoderColor;
let housingVisible=true, knobsVisible=true, touchVisible=true;
let matrixVisible=true, foamVisible=true, batteryVisible=true, pjVisible=true;
let speakerVisible=true,speakerGroup;
let audioJacksVisible=true,housingAudioGroup;
let usbPortVisible=true,housingUsbGroup;
let dinVisible=true,housingDinGroup;
let cablesVisible=true,housingCableGroups=[];
let housingGroup, endCapsGroup, housingKnobsGroup, housingTouchGroup, housingMatrixGroup, housingFoamGroup, housingBatteryGroup, housingPjGroup;
let updateMatrixLeds=null;
const encoderLightUpdates=[];
function isPartVisible(ref){
 const cableOwner=byRef?.get(ref)?.cableOwnerRef;
 if(cableOwner)return cablesVisible&&isPartVisible(cableOwner);
 if(ref==='DIN.MOD')return dinVisible;
 if(ref.startsWith('USB.MOD.'))return usbPortVisible;
 if(ref.startsWith('AJ.MOD.'))return audioJacksVisible;
 if(ref.startsWith('MOD.')||ref.startsWith('BOX.MIN.'))return housingVisible;
 if(ref==='U6')return moduleVisible;
 if(ref.startsWith('U6.HEADER')||['J28','J29','J30','J31'].includes(ref))return teensyHardwareVisible;
 if(ref.endsWith('.KNOB'))return knobsVisible;
 if(ref.startsWith('ENC'))return encodersVisible;
 if(ref.startsWith('TOUCH'))return touchVisible;
 if(ref==='MATRIX')return matrixVisible;
 if(ref==='FOAM1')return foamVisible;
 if(ref==='BAT1')return batteryVisible;
 if(ref==='SPK1')return speakerVisible;
 if(ref.startsWith('PJ'))return pjVisible;
 return true;
}
const pcbMaterials=[];
function setPcbColor(value){
 const mask=value==='black'?0x16191d:0x0b512f;
 const edge=value==='black'?0x111417:0x30452b;
 for(const [material,isEdge] of pcbMaterials){
  material.color.set(isEdge?edge:mask);
  if(!isEdge&&value==='black'){material.roughness=.48;material.metalness=.04;}
 }
 setEncoderColor?.(mask);
}
const dotMaterial = new THREE.MeshBasicMaterial({color:0xff3b30,depthTest:false});
const peerMaterial = new THREE.MeshBasicMaterial({color:0xff3b30,depthTest:false});
const guideMaterial = new THREE.LineBasicMaterial({color:0xff3b30,transparent:true,opacity:.55,depthTest:false});
const point = (p, height=3.2, ref) => {const v=new THREE.Vector3(p.x-origin.x, (p.height??height)-origin.y, p.z-origin.z).applyMatrix4(boardTransform);return assemblyViews?assemblyViews.transformPoint(v,objects.get(ref)||modelGroup):v;};
const sanitize = THREE.PropertyBinding.sanitizeNodeName;
const categoryMatches = (p) => category==='All' || (category==='Connectors' ? ['I/O','JST','Audio'].includes(p.category) && p.ref!=='MK1' : category==='Housing' ? p.category==='Housing'||Boolean(p.housing) : p.category===category);
const queryMatches = (p) => !query || `${p.ref} ${p.title} ${p.value} ${p.footprint} ${p.description} ${p.pads.map(x=>x.net).join(' ')}`.toLowerCase().includes(query);
const isMatch = p => categoryMatches(p) && queryMatches(p);

function lowerSwitchHandle(root){
 const powerSwitch=root.getObjectByName(sanitize('S1'));
 if(!powerSwitch)return;
 const handle=new THREE.Group();
 handle.name='S1_HANDLE';
 const faces=[];
 powerSwitch.traverse(mesh=>{
  if(!mesh.isMesh)return;
  const color=mesh.material.color;
  // Export material numbers change as PCB components are added or removed.
  if(!color||Math.max(color.r,color.g,color.b)>.15||Math.max(color.r,color.g,color.b)-Math.min(color.r,color.g,color.b)>.02)return;
  if(!mesh.geometry.boundingBox)mesh.geometry.computeBoundingBox();
  const box=mesh.geometry.boundingBox;
  // EG2219 actuator faces, including its narrow root, in the GLB's metre units.
  // The wide black housing, metal shell, and contacts stay in their original positions.
  if(box.max.z>0.00331||(box.min.z>=0.00269&&box.max.x<0.0005))faces.push(mesh);
 });
 if(!faces.length)return;
 faces.forEach(face=>handle.add(face));
 handle.position.y=-0.0005; // lower the handle by 0.5 mm
 powerSwitch.add(handle);
}

function finishMaterials(root){
 // These jack STEP files contain unpainted solids (or one blue CAD color),
 // rather than the black molded housing finish of the fitted connectors.
 for(const ref of ['J1','J3','J5','J6','J7','J17']){
  const copies=new Map();
  root.getObjectByName(sanitize(ref))?.traverse(mesh=>{if(!mesh.isMesh)return;
   const finish=m=>{if(copies.has(m))return copies.get(m);const material=m.clone();material.name='jack-housing';material.userData.toernFinish='plastic';material.color.set(0x363a3e);copies.set(m,material);return material;};
   mesh.material=Array.isArray(mesh.material)?mesh.material.map(finish):finish(mesh.material);
  });
 }
 const moduleCopies=new Map();
 root.getObjectByName(sanitize('U6'))?.traverse(mesh=>{if(!mesh.isMesh)return;
  const finish=m=>{
   if(m.name)return m;
   if(moduleCopies.has(m))return moduleCopies.get(m);
   const material=m.clone();
   material.name='teensy-module';
   material.color.set(0xffffff);
   material.metalness=.08;
   material.roughness=.50;
   // Color the single-material Teensy 4.1 STEP solid: classic emerald green PCB (y=0..1.6 mm),
   // matte charcoal-black MCU/IC packages, and silver microUSB + microSD metal cages.
   material.onBeforeCompile=shader=>{
    shader.vertexShader='varying vec3 vTeensyPos;\n'+shader.vertexShader;
    shader.vertexShader=shader.vertexShader.replace('#include <begin_vertex>','#include <begin_vertex>\nvTeensyPos = position;');
    shader.fragmentShader='varying vec3 vTeensyPos;\n'+shader.fragmentShader;
    shader.fragmentShader=shader.fragmentShader.replace('#include <color_fragment>',`#include <color_fragment>
     bool isTeensyPcb = vTeensyPos.y >= -0.00002 && vTeensyPos.y <= 0.00162 && abs(vTeensyPos.x) <= 0.03055;
     bool isMetalShell = vTeensyPos.y > 0.00162 && (vTeensyPos.x < -0.0255 || (vTeensyPos.x > 0.0186 && abs(vTeensyPos.z) < 0.0061));
     vec3 teensyGreen = vec3(0.016, 0.195, 0.048);
     vec3 teensyBlack = vec3(0.018, 0.020, 0.024);
     vec3 teensyMetal = vec3(0.46, 0.49, 0.53);
     diffuseColor.rgb = isTeensyPcb ? teensyGreen : (isMetalShell ? teensyMetal : teensyBlack);`);
   };
   material.customProgramCacheKey=()=>'teensy-green-black-v1';
   moduleCopies.set(m,material);
   return material;
  };
  mesh.material=Array.isArray(mesh.material)?mesh.material.map(finish):finish(mesh.material);
 });
 const finished=new Set();
 // STEP exports omit metallicFactor on plastics; glTF's default of 1 makes
 // them behave like metal. Use a dielectric finish and separate actual metals.
 const metalNames=new Set([6,8,10,14,18,20,21,23,24,28,29,32,36,37].map(i=>`mat_${i}`));
 root.traverse(mesh=>{if(!mesh.isMesh)return;
  for(const material of Array.isArray(mesh.material)?mesh.material:[mesh.material]){
   if(finished.has(material))continue;finished.add(material);
   const color=material.color,finish=material.userData.toernFinish;
   if(material.name==='teensy-module'){
    material.needsUpdate=true;continue;
   }else if(finish==='soldermask'||(!finish&&(material.name==='mat_39'||material.name==='mat_40'))){
    pcbMaterials.push([material,false]);
    color.set(0x0b512f);material.metalness=0;material.roughness=.58;
    material.opacity=1;material.transparent=false;material.depthWrite=true;
   }else if(finish==='pcb-edge'||(!finish&&material.name==='mat_41')){
    pcbMaterials.push([material,true]);
    color.set(0x30452b);material.metalness=0;material.roughness=.9;
   }else if(finish==='metal'||(!finish&&metalNames.has(material.name))){
    material.metalness=.82;material.roughness=.32;
   }else{
    material.metalness=0;material.roughness=.72;
    if(Math.max(color.r,color.g,color.b)<.15){
     color.set(0x363a3e);material.roughness=.86;
     // Fine molded-plastic grain in world millimetres, without requiring UVs.
     material.onBeforeCompile=shader=>{
      shader.vertexShader='varying vec3 vFinishPosition;\n'+shader.vertexShader;
      shader.vertexShader=shader.vertexShader.replace('#include <project_vertex>','#include <project_vertex>\nvFinishPosition = (modelMatrix * vec4(transformed, 1.0)).xyz;');
      shader.fragmentShader='varying vec3 vFinishPosition;\n'+shader.fragmentShader;
      shader.fragmentShader=shader.fragmentShader.replace('#include <color_fragment>',`#include <color_fragment>
       vec3 grainCell = floor(vFinishPosition * 10.0);
       float plasticGrain = fract(sin(dot(grainCell, vec3(12.9898,78.233,37.719))) * 43758.5453);
       float grainFootprint = 10.0 * max(length(dFdx(vFinishPosition)), length(dFdy(vFinishPosition)));
       float grainVisibility = 1.0 - smoothstep(0.4, 1.5, grainFootprint);
       diffuseColor.rgb *= 1.0 + 0.20 * (plasticGrain - 0.5) * grainVisibility;`);
     };
     material.customProgramCacheKey=()=> 'charcoal-plastic-grain-v2-filtered';
    }
   }
   material.needsUpdate=true;
  }
 });
}

function makeFilters(){
 $('filters').innerHTML=['Connectors','JST','Audio','Encoders','Housing','Core','Power','Passives','All'].map(x=>`<button aria-pressed="${category===x}" data-category="${x}">${x==='Connectors'?'I/O':x}</button>`).join('');
 for(const b of $('filters').querySelectorAll('button')) b.onclick=()=>{category=b.dataset.category; makeFilters();renderList();};
}
function renderList(){
 const visible=parts.filter(isMatch);
 $('count').textContent=visible.length;
 $('list-title').textContent=category==='Connectors'?'I/O & connectors':category==='All'?'All components':category;
 $('part-list').innerHTML=visible.length ? visible.map(p=>`<button class="part-row" data-ref="${esc(p.ref)}" aria-pressed="${selected?.ref===p.ref}"><span class="ref">${esc(p.ref)}</span><span><span class="part-title">${esc(p.title)}</span><span class="sub">${esc(p.category==='JST'?`JST PH · ${p.pads.length} pin · 2.00 mm`:p.category==='I/O'?'Interface':p.value)}</span></span></button>`).join('') : '<p class="empty">No matching parts or signals.</p>';
 for(const b of $('part-list').querySelectorAll('button')) b.onclick=()=>select(b.dataset.ref);
}
function updateGeometryNotice(){
 const notice=$('geometry-notice'); if(!notice || !selected)return;
 if(!ready){notice.hidden=true;return;}
 notice.textContent=objects.has(selected.ref)?'':'No component solid was exported for this footprint. Selection uses its PCB position and pad extent.';
 notice.hidden=objects.has(selected.ref);
}
const inspectorRoot = () => $('inspector-body') || $('inspector');
const mobileMq = matchMedia('(max-width: 900px)');
const viewerControls=$('layers-rail');
function resetViewerControls(){ if(viewerControls)viewerControls.open=!mobileMq.matches; }
resetViewerControls();
mobileMq.addEventListener?.('change',resetViewerControls);
const panelMap = {catalog:'catalog', inspector:'inspector'};
function openPanel(name){
 const panel = name && panelMap[name] ? name : null;
 document.body.dataset.panel = panel || '';
 document.body.classList.toggle('panel-open', Boolean(panel));
 for(const [key,id] of Object.entries(panelMap)){
  $(id)?.classList.toggle('is-open', panel===key);
 }
 const backdrop=$('sheet-backdrop');
 if(backdrop) backdrop.hidden=!panel;
 for(const b of document.querySelectorAll('#mobile-dock [data-panel]')){
  b.setAttribute('aria-pressed', b.dataset.panel===panel ? 'true' : 'false');
 }
 if(panel==='catalog') queueMicrotask(()=>$('search')?.focus({preventScroll:true}));
}
function closePanel(){ openPanel(null); }
function setInspectorOpen(open){
 const el=$('inspector'); if(!el)return;
 el.hidden=!open;
 el.classList.toggle('is-open',open);
 el.setAttribute('aria-hidden', open?'false':'true');
 if(!open && mobileMq.matches && document.body.dataset.panel==='inspector') closePanel();
 if(!open&&embedded)document.dispatchEvent(new CustomEvent('board-explorer:inspector-closed'));
}
function renderInspector(){
 const p=selected;
 const root=inspectorRoot();
 const el=$('inspector');
 if(!p){
  root.innerHTML='';
  setInspectorOpen(false);
  return;
 }
 setInspectorOpen(true);
 root.innerHTML=`<div class="inspector-head"><div class="eyebrow">COMPONENT INSPECTOR</div><button type="button" class="inspector-close" id="inspector-close" aria-label="Close inspector">×</button></div><div class="component-ref">${esc(p.ref)}</div><h2>${esc(p.title)}</h2><span class="tag">${esc(p.category)}</span>${p.category==='JST'?`<span class="tag">PH · 2.00 mm · ${p.pads.length} pin</span>`:''}<p class="description">${esc(p.description || `${p.value}. Select a pin to inspect its electrical connections.`)}</p>${p.caution?`<div class="caution">${esc(p.caution)}</div>`:''}<div id="geometry-notice" class="model-warning" hidden></div><h3 class="section-title">${p.pads.length?'Pin connections':'Footprint'}</h3>${p.pads.length?'<p class="pin-note">Select a pad to mark it in 3D and see parts on the same net. Pad numbers follow KiCad, viewed on the board.</p>':''}<div class="pins">${p.pads.map((pad,i)=>`<button class="pin-row ${pad.net.startsWith('unconnected-')?'nc':''} ${['GND','+5V','+3.3V','+3.3VA','VBAT','VBUS','5V-HOST'].includes(pad.net)?'power':''}" data-pin="${i}" aria-pressed="false"><span class="pin-number">${esc(pad.number)}</span><span class="pin-name">${pad.label?esc(pad.label)+'<br>':''}${esc(pad.net.startsWith('unconnected-')?'Not connected':pad.net||'No assigned net')}</span></button>`).join('')}</div><div id="pin-detail" class="pin-detail" aria-live="polite"></div><h3 class="section-title">Board data</h3><dl class="facts"><dt>Value</dt><dd>${esc(p.value)}</dd><dt>Footprint</dt><dd>${esc(p.footprint)}</dd><dt>Position</dt><dd>${p.x.toFixed(2)}, ${p.z.toFixed(2)} mm</dd><dt>Rotation</dt><dd>${p.angle}° · ${esc(p.side)}</dd>${p.lcsc?`<dt>LCSC</dt><dd>${esc(p.lcsc)}</dd>`:''}</dl>`;
 for(const b of root.querySelectorAll('[data-pin]')) b.onclick=()=>selectPin(Number(b.dataset.pin));
 $('inspector-close')?.addEventListener('click',()=>clearSelection());
 if(embedded){
 const pickerLabel=document.createElement('label');pickerLabel.className='component-picker-label';pickerLabel.textContent='Component';
 const picker=document.createElement('select');picker.id='component-picker';picker.setAttribute('aria-label','Select a board component');
 const categories=[...new Set(parts.map(part=>part.category))];
 for(const category of categories){
  const group=document.createElement('optgroup');group.label=category;
  for(const part of parts.filter(part=>part.category===category)){
   const option=document.createElement('option');option.value=part.ref;option.textContent=`${part.ref} · ${part.title}`;option.selected=part.ref===p.ref;group.append(option);
  }
  picker.append(group);
 }
 picker.onchange=()=>select(picker.value);pickerLabel.append(picker);root.querySelector('.eyebrow')?.parentElement?.after(pickerLabel);
 }
 updateGeometryNotice();
}
function select(ref,{openDetails=true}={}){
 const p=byRef.get(ref); if(!p)return;
 selected=p;selectedPin=null;clearPins();renderList();renderInspector();
 updateSelection();
 history.replaceState(null,'',`#${encodeURIComponent(p.ref)}`);
 if(openDetails){
  if(embedded)document.dispatchEvent(new CustomEvent('board-explorer:part-selected',{detail:{ref:p.ref}}));
  else if(mobileMq.matches)openPanel('inspector');
 }
}
function clearSelection(){
 if(!selected && $('inspector')?.hidden)return;
 selected=null;selectedPin=null;clearPins();
 selectionOutline.visible=false;
 renderList();renderInspector();
 history.replaceState(null,'',`${location.pathname}${location.search}`);
 updateSelection();
}
function clearPins(){
 for(const child of [...pinGroup.children]){pinGroup.remove(child);child.geometry?.dispose();}
}
function selectPin(index){
 selectedPin=selected.pads[index];clearPins();
 for(const b of inspectorRoot().querySelectorAll('[data-pin]')){const active=Number(b.dataset.pin)===index;b.classList.toggle('active',active);b.setAttribute('aria-pressed',active);}
 const pad=selectedPin;
 const endpoints=pad.net.startsWith('unconnected-')||!pad.net?[]:pad.peers.filter(x=>x.ref!==selected.ref);
 const unique=[...new Set(endpoints.map(x=>x.ref))];
 $('pin-detail').innerHTML=`<p><strong>Pad ${esc(pad.number)}</strong> · ${esc(pad.net||'No net')}<br>${unique.length?`${unique.length} other component${unique.length===1?'':'s'} on this net.`:'No other components on this net.'}</p><div class="peer-list">${unique.map(ref=>`<button data-peer="${esc(ref)}">${esc(ref)}</button>`).join('')}</div>${unique.length?'<p style="margin-top:10px">Straight guides show electrical connections, not physical traces.</p>':''}`;
 for(const b of $('pin-detail').querySelectorAll('[data-peer]'))b.onclick=()=>select(b.dataset.peer);
 const pos=point(pad,3.8,selected.ref), marker=new THREE.Mesh(new THREE.SphereGeometry(.85,14,10),dotMaterial);
 marker.position.copy(pos);marker.renderOrder=30;pinGroup.add(marker);
 for(const ref of unique.slice(0,80)){
  const peer=byRef.get(ref);if(!peer)continue;
  const peerPad=peer.pads.find(x=>x.net===pad.net),end=point(peerPad||peer,4,ref);
  const dot=new THREE.Mesh(new THREE.SphereGeometry(.4,8,6),peerMaterial);dot.position.copy(end);dot.renderOrder=25;pinGroup.add(dot);
  const line=new THREE.Line(new THREE.BufferGeometry().setFromPoints([pos,end]),guideMaterial);line.renderOrder=21;pinGroup.add(line);
 }
}
function padBounds(p){
 if(p.assembly==='modular'||p.assembly==='accessory')return boxes.get(p.ref)?.clone()||new THREE.Box3();
 // Fallback volume from footprint pads / placement — used when the GLTF has no solid
 // or only a paper-thin copper/silk fragment that would make an invisible selection box.
 const y0=(p.height??1.6)-origin.y;
 const y1=y0+Math.max(1.4,(p.height??1.6));
 const pts=[];
 if(p.pads?.length){
  for(const pad of p.pads){
   const sx=Math.max((pad.size?.[0]||1.2)/2,.6), sz=Math.max((pad.size?.[1]||1.2)/2,.6);
   const x=pad.x-origin.x, z=pad.z-origin.z;
   pts.push(new THREE.Vector3(x-sx,y0,z-sz),new THREE.Vector3(x+sx,y1,z+sz));
  }
 }else{
  const x=p.x-origin.x, z=p.z-origin.z;
  pts.push(new THREE.Vector3(x-2,y0,z-2),new THREE.Vector3(x+2,y1,z+2));
 }
 return new THREE.Box3().setFromPoints(pts).expandByScalar(.5).applyMatrix4(boardTransform);
}
function ensureSelectionBox(ref){
 const p=byRef.get(ref); if(!p)return null;
 let box=boxes.get(ref)?.clone();
 const pads=padBounds(p);
 if(!box||box.isEmpty()) box=pads.clone();
 else{
  const size=box.getSize(new THREE.Vector3());
  // Paper-thin CAD faces / missing body solids → union pad extent so the red box stays visible
  if(size.x<1.2||size.y<.6||size.z<1.2||size.x*size.y*size.z<1.5) box.union(pads);
 }
 const center=box.getCenter(new THREE.Vector3()), size=box.getSize(new THREE.Vector3());
 box.setFromCenterAndSize(center,new THREE.Vector3(Math.max(size.x,2.4),Math.max(size.y,1.5),Math.max(size.z,2.4)));
 boxes.set(ref,box.clone());
 return box;
}
function updateSelection(){
 if(!selected || !ready){selectionOutline.visible=false;return;}
 if(!isPartVisible(selected.ref)){selectionOutline.visible=false;return;}
 const obj=objects.get(selected.ref);
 const corners=[];
 if(obj){
  computeObjectLocalBox(obj,_selLocalBox);
  if(!_selLocalBox.isEmpty()){
   const size=_selLocalBox.getSize(new THREE.Vector3());
   // Prefer object-oriented box only when it has real volume (not a flat silk fragment)
   if(size.x>=1.2&&size.y>=.6&&size.z>=1.2&&size.x*size.y*size.z>=1.5){
    _selLocalBox.expandByScalar(.45);
    const {min,max}=_selLocalBox;
    const local=[
     [max.x,max.y,max.z],[min.x,max.y,max.z],[min.x,min.y,max.z],[max.x,min.y,max.z],
     [max.x,max.y,min.z],[min.x,max.y,min.z],[min.x,min.y,min.z],[max.x,min.y,min.z],
    ];
    for(const [x,y,z] of local)corners.push(_selCorner.set(x,y,z).applyMatrix4(obj.matrixWorld).clone());
   }
  }
 }
 if(!corners.length){
  const box=ensureSelectionBox(selected.ref);
  if(!box||box.isEmpty()){selectionOutline.visible=false;return;}
  const expanded=box.clone().expandByScalar(.35);
  const {min,max}=expanded;
  corners.push(
   new THREE.Vector3(max.x,max.y,max.z),new THREE.Vector3(min.x,max.y,max.z),
   new THREE.Vector3(min.x,min.y,max.z),new THREE.Vector3(max.x,min.y,max.z),
   new THREE.Vector3(max.x,max.y,min.z),new THREE.Vector3(min.x,max.y,min.z),
   new THREE.Vector3(min.x,min.y,min.z),new THREE.Vector3(max.x,min.y,min.z),
  );
 }
 writeSelectionCorners(corners);
 selectionOutline.visible=true;
}
function fit(view='iso',focus=false){
 currentView=view;
 const box=focus&&selected?boxes.get(selected.ref):new THREE.Box3().setFromObject(modelGroup);
 if(!focus){
  for(const grp of [endCapsGroup,encoderGroup,housingGroup,housingKnobsGroup,housingTouchGroup,housingMatrixGroup,housingFoamGroup,housingBatteryGroup,housingPjGroup,housingAudioGroup,housingUsbGroup,housingDinGroup,speakerGroup,dimensionsGroup,...teensyAssembly.roots]){
   if(grp?.visible)box.union(new THREE.Box3().setFromObject(grp));
  }
 }
 if(!box||box.isEmpty())return;
 const target=box.getCenter(new THREE.Vector3());
 const direction=view==='top'?new THREE.Vector3(0,1,.0001):view==='bottom'?new THREE.Vector3(0,-1,.0001):view==='side'?new THREE.Vector3(0,.06,1):new THREE.Vector3(.12,1,.83).normalize();
 // Fit projected 8-corner bounds to the full canvas on every view (desktop + mobile).
 const right=new THREE.Vector3().crossVectors(camera.up,direction).normalize();
 const up=new THREE.Vector3().crossVectors(direction,right).normalize();
 const tangent=Math.tan(THREE.MathUtils.degToRad(camera.fov/2));
 let distance=6;
 for(const x of [box.min.x,box.max.x])for(const y of [box.min.y,box.max.y])for(const z of [box.min.z,box.max.z]){
  const offset=new THREE.Vector3(x,y,z).sub(target),depth=offset.dot(direction);
  distance=Math.max(distance,depth+Math.abs(offset.dot(right))/(tangent*camera.aspect),depth+Math.abs(offset.dot(up))/tangent);
 }
 controls.maxDistance=Math.max(650,distance*2);
 distance*=focus?1.28:(view==='iso'?1.23:(camera.aspect<1?1.06:1.04));
 animation={start:performance.now(),fromPosition:camera.position.clone(),fromTarget:controls.target.clone(),toPosition:target.clone().addScaledVector(direction,distance),toTarget:target};
 if(matchMedia('(prefers-reduced-motion: reduce)').matches)animation.start-=500;
 for(const b of $('views').querySelectorAll('button'))b.setAttribute('aria-pressed',b.dataset.view===view);
}
function attachLabels(){
 for(const p of parts){
  if(labelNodes.has(p.ref))continue;
  const b=document.createElement('button');b.className='part-label';b.dataset.ref=p.ref;b.setAttribute('aria-label',`${p.ref}: ${p.title}`);b.hidden=true;b.onclick=()=>select(p.ref);$('labels').append(b);labelNodes.set(p.ref,b);
 }
}
const _labelViewDir=new THREE.Vector3();
function updateLabels(){
 const width=viewport.clientWidth,height=viewport.clientHeight;
 const occupied=[];
 const visibleBoxes=[...boxes].filter(([ref])=>isPartVisible(ref));
 // Top-face labels only: hide when looking up at the board underside.
 _labelViewDir.subVectors(controls.target,camera.position).normalize();
 const ordered=[...parts].sort((a,b)=>(a.ref===selected?.ref?-1:b.ref===selected?.ref?1:0));
 for(const p of ordered){
  const el=labelNodes.get(p.ref);if(!el)continue;
  const active=p.ref===selected?.ref;
  const underside=modular&&!p.housing?_labelViewDir.y<-.06:_labelViewDir.y>.06;
  const canShow=active&&isPartVisible(p.ref)&&!underside;
  if(!canShow){el.hidden=true;continue;}
  const box=boxes.get(p.ref);if(!box){el.hidden=true;continue;}
  const anchor=box.getCenter(new THREE.Vector3());
  anchor.y=box.max.y+1;
  const world=anchor.clone();const projection=anchor.project(camera);
  if(projection.z>1||projection.z< -1){el.hidden=true;continue;}
  let x=(projection.x*.5+.5)*width,y=(-projection.y*.5+.5)*height;
  const text=active || (width>620&&['J33','J4','J16','J10','J25','J26'].includes(p.ref));
  const labelHTML=`${esc(p.ref)}${text?`<span class="label-name">${esc(p.title)}</span>`:''}`;
  if(el.innerHTML!==labelHTML)el.innerHTML=labelHTML;
  el.classList.toggle('active',active);
  const w=el.offsetWidth || (text?170:40),h=26;
  if(active){x=Math.max(w/2+10,Math.min(width-w/2-10,x));y=Math.max(h+20,Math.min(height-10,y));}
  const rect={l:x-w/2-3,r:x+w/2+3,t:y-h-12,b:y+3};
  if(rect.l<5||rect.r>width-5||rect.t<5||rect.b>height-5 || (!active&&occupied.some(r=>!(rect.l>r.r||rect.r<r.l||rect.t>r.b||rect.b<r.t)))){el.hidden=true;continue;}
  // Hide labels for solids blocked by other geometry, including pogo contacts under Teensy.
  if(!active){
   const rayDirection=world.clone().sub(camera.position);const d=rayDirection.length();raycaster.set(camera.position,rayDirection.normalize());
   const intersection=new THREE.Vector3();
   const blocked=visibleBoxes.some(([ref,bounds])=>ref!==p.ref && raycaster.ray.intersectBox(bounds,intersection) && camera.position.distanceTo(intersection)<d-1.2);
   if(blocked){el.hidden=true;continue;}
  }
  occupied.push(rect);el.style.left=`${x}px`;el.style.top=`${y-5}px`;el.hidden=false;
 }
}
function resize(){
 const w=viewport.clientWidth,h=viewport.clientHeight;renderer.setSize(w,h,false);lightRenderer.setSize(w,h);camera.aspect=w/h;
 camera.fov=mobileMq.matches?44:36;camera.updateProjectionMatrix();
}
new ResizeObserver(resize).observe(viewport);
function hitPart(event){
 const r=canvas.getBoundingClientRect();mouse.set((event.clientX-r.left)/r.width*2-1,-(event.clientY-r.top)/r.height*2+1);raycaster.setFromCamera(mouse,camera);
 for(const hit of raycaster.intersectObjects(pickMeshes,false)){
  let o=hit.object,visible=true;while(o){if(!o.visible){visible=false;break;}o=o.parent;}
  if(!visible)continue;
  if(hit.object.userData.ref)return hit.object.userData.ref;
  return null;
 }
 return null;
}
canvas.addEventListener('pointerdown',e=>{pointerDown={x:e.clientX,y:e.clientY};animation=null;});
canvas.addEventListener('pointerup',e=>{
 if(pointerDown&&Math.hypot(e.clientX-pointerDown.x,e.clientY-pointerDown.y)<5){
  const ref=hitPart(e);
  if(ref)select(ref);
  else clearSelection();
 }
 pointerDown=null;
});
canvas.addEventListener('pointermove',e=>{
 if(e.buttons||!ready){$('hover').hidden=true;return;}
 const ref=hitPart(e),p=byRef.get(ref);canvas.style.cursor=p?'pointer':'grab';
 if(!p){$('hover').hidden=true;return;}
 const rect=viewport.getBoundingClientRect();$('hover').textContent=`${p.ref} · ${p.title}`;$('hover').hidden=false;
 $('hover').style.left=`${Math.min(e.clientX-rect.left+14,rect.width-240)}px`;$('hover').style.top=`${Math.max(4,e.clientY-rect.top-35)}px`;
});
canvas.addEventListener('pointerleave',()=>{$('hover').hidden=true;});
canvas.addEventListener('dblclick',e=>{const ref=hitPart(e);if(ref){select(ref);fit(currentView,true);}});
for(const b of $('views').querySelectorAll('button'))b.onclick=()=>fit(b.dataset.view);
function updateInspectionShadows(){
 if(!assemblyViews||!studioFloorGroup)return;
 const floor=assemblyViews.mode==='side-by-side',bounds=assemblyViews.bounds(),center=bounds.getCenter(new THREE.Vector3()),size=bounds.getSize(new THREE.Vector3());
 const group=studioFloorGroup.userData.contactShadows;
 group.userData.ao.visible=assemblyViews.mode==='assembled';
 group.userData.receiver.visible=deskPreset!=='oak';
 group.userData.receiver.geometry.dispose();group.userData.receiver.geometry=new THREE.PlaneGeometry(size.x+100,size.z+100);
 group.userData.receiver.position.x=center.x;group.userData.receiver.position.z=center.z;
 const type=floor?THREE.PCFSoftShadowMap:THREE.VSMShadowMap;
 if(renderer.shadowMap.type!==type){
  renderer.shadowMap.type=type;
  keyLight.shadow.map?.dispose();keyLight.shadow.mapPass?.dispose();keyLight.shadow.map=null;keyLight.shadow.mapPass=null;
  scene.traverse(node=>{for(const material of Array.isArray(node.material)?node.material:[node.material])if(material)material.needsUpdate=true;});
 }
 keyLight.castShadow=!modular||floor;keyLight.shadow.mapSize.setScalar(floor?4096:2048);
 keyLight.shadow.normalBias=floor?.025:.45;keyLight.shadow.bias=floor?-.00002:-.0005;keyLight.shadow.radius=floor?1:4;
 updateCameraLights();keyLight.updateMatrixWorld(true);keyLight.target.updateMatrixWorld(true);keyLight.shadow.updateMatrices(keyLight);
 const projected=bounds.clone().expandByScalar(24).applyMatrix4(keyLight.shadow.camera.matrixWorldInverse),camera=keyLight.shadow.camera;
 camera.left=projected.min.x;camera.right=projected.max.x;camera.bottom=projected.min.y;camera.top=projected.max.y;
 camera.near=Math.max(.5,-projected.max.z-40);camera.far=Math.max(camera.near+100,-projected.min.z+60);camera.updateProjectionMatrix();
 renderer.shadowMap.needsUpdate=true;
}
function setArrangement(mode){
 if(!assemblyViews)return;
 assemblyViews.set(mode);clearPins();selectedPin=null;
 if(studioFloorGroup){
  const base=studioFloorGroup.userData.floorY;
  const drop=mode==='exploded'?Math.min(0,assemblyViews.bounds().min.y-base-.2):0;
  studioFloorGroup.position.y=drop;studioFloorGroup.userData.contactShadows.position.y=drop;studioFloorY=base+drop;
 }
 if(dimensionsGroup)dimensionsGroup.visible=mode==='assembled'&&$('dimensions-toggle').checked;
 $('dimensions-toggle').disabled=mode!=='assembled';
 camera.up.set(0,modular&&mode==='assembled'?0:1,modular&&mode==='assembled'?-1:0);

for(const b of $('arrangements').querySelectorAll('button'))b.setAttribute('aria-pressed',b.dataset.arrangement===mode);
 const url=new URL(location.href);if(mode==='assembled')url.searchParams.delete('arrangement');else url.searchParams.set('arrangement',mode);history.replaceState(null,'',url);
 updateInspectionShadows();renderer.shadowMap.needsUpdate=true;fit();updateSelection();
}
for(const b of $('arrangements').querySelectorAll('button'))b.onclick=()=>setArrangement(b.dataset.arrangement);
for(const b of document.querySelectorAll('#mobile-dock [data-panel]')){
 b.addEventListener('click',()=>{
  const name=b.dataset.panel;
  openPanel(document.body.dataset.panel===name ? null : name);
 });
}
$('sheet-backdrop')?.addEventListener('click',closePanel);
for(const b of document.querySelectorAll('[data-close-panel]')) b.addEventListener('click',closePanel);
window.addEventListener('keydown',e=>{ if(e.key==='Escape' && document.body.dataset.panel) closePanel(); });
mobileMq.addEventListener?.('change',()=>{ if(!mobileMq.matches) closePanel(); });
$('search').oninput=e=>{query=e.target.value.trim().toLowerCase();renderList();};
$('teensy-hardware-toggle').onchange=e=>{teensyHardwareVisible=e.target.checked;for(const root of teensyAssembly.hardware)root.visible=teensyHardwareVisible;updateSelection();updateLabels();};
$('module-toggle').onchange=e=>{moduleVisible=e.target.checked;const module=objects.get('U6');if(module)module.visible=moduleVisible;updateSelection();updateLabels();};
$('encoders-toggle').onchange=e=>{encodersVisible=e.target.checked;if(encoderGroup)encoderGroup.visible=encodersVisible;updateSelection();updateLabels();};
if($('knobs-toggle'))$('knobs-toggle').onchange=e=>{knobsVisible=e.target.checked;if(housingKnobsGroup)housingKnobsGroup.visible=knobsVisible;updateSelection();updateLabels();};
if($('touch-toggle'))$('touch-toggle').onchange=e=>{touchVisible=e.target.checked;if(housingTouchGroup)housingTouchGroup.visible=touchVisible;updateSelection();updateLabels();};
if($('matrix-toggle'))$('matrix-toggle').onchange=e=>{matrixVisible=e.target.checked;if(housingMatrixGroup)housingMatrixGroup.visible=matrixVisible;updateSelection();updateLabels();};
if($('foam-toggle'))$('foam-toggle').onchange=e=>{foamVisible=e.target.checked;if(housingFoamGroup)housingFoamGroup.visible=foamVisible;updateSelection();updateLabels();};
if($('battery-toggle'))$('battery-toggle').onchange=e=>{batteryVisible=e.target.checked;if(housingBatteryGroup)housingBatteryGroup.visible=batteryVisible;updateSelection();updateLabels();};
if($('pj-toggle'))$('pj-toggle').onchange=e=>{pjVisible=e.target.checked;if(housingPjGroup)housingPjGroup.visible=pjVisible;updateSelection();updateLabels();};
if($('audio-jacks-toggle'))$('audio-jacks-toggle').onchange=e=>{audioJacksVisible=e.target.checked;if(housingAudioGroup)housingAudioGroup.visible=audioJacksVisible;updateSelection();updateLabels();};
if($('cables-toggle'))$('cables-toggle').onchange=e=>{cablesVisible=e.target.checked;for(const group of housingCableGroups)group.visible=cablesVisible;updateSelection();updateLabels();};
if($('din-toggle'))$('din-toggle').onchange=e=>{dinVisible=e.target.checked;if(housingDinGroup)housingDinGroup.visible=dinVisible;updateSelection();updateLabels();};
if($('usb-port-toggle'))$('usb-port-toggle').onchange=e=>{usbPortVisible=e.target.checked;if(housingUsbGroup)housingUsbGroup.visible=usbPortVisible;updateSelection();updateLabels();};
if($('speaker-toggle'))$('speaker-toggle').onchange=e=>{speakerVisible=e.target.checked;if(speakerGroup)speakerGroup.visible=speakerVisible;updateSelection();updateLabels();};
if($('housing-toggle'))$('housing-toggle').onchange=e=>{housingVisible=e.target.checked;if(housingGroup)housingGroup.visible=housingVisible;updateSelection();updateLabels();};
$('dimensions-toggle').onchange=e=>{if(dimensionsGroup)dimensionsGroup.visible=e.target.checked;fit(currentView);};
window.addEventListener('hashchange',()=>{const ref=decodeURIComponent(location.hash.slice(1));if(byRef?.has(ref))select(ref);});

async function init(){
 const requestedRef=decodeURIComponent(location.hash.slice(1));
 const response=await fetch('./assets/board-data.json',{cache:'no-cache'});if(!response.ok)throw new Error('Could not load board data');data=await response.json();parts=data.parts;byRef=new Map(parts.map(p=>[p.ref,p]));makeFilters();attachLabels();
 if(byRef.has(requestedRef))select(requestedRef,{openDetails:false});
 else{renderList();renderInspector();}
 const [gltf,encoderGLTF,rotaryGLTF,housingData,minimalLogo]=await Promise.all([
  new GLTFLoader().loadAsync(`./assets/revj.glb?v=${data.modelSha256||data.sha256}`,event=>{if(event.total)$('loading-text').textContent=`Loading board geometry · ${Math.round(event.loaded/event.total*100)}%`;}),
  modular?null:new GLTFLoader().loadAsync('./assets/encoder-module.glb'),
  modular?null:new GLTFLoader().loadAsync('./assets/rgb-encoder.glb'),
  minimal?null:fetch(`./assets/housing-${modular?'modular':'32_16'}.json`,{cache:'no-cache'}).then(r=>{if(!r.ok)throw new Error('Could not load housing geometry');return r.json();}),
  (minimal||modular)?fetch('./assets/minimal-logo.json?v=warft-20261207').then(r=>{if(!r.ok)throw new Error('Could not load logo contours');return r.json();}):null
 ]);
 boardRoot=gltf.scene;
 lowerSwitchHandle(boardRoot);
 finishMaterials(boardRoot);
 if(minimal){
  minimalModel=applyMinimalPcb({root:boardRoot,data});parts=data.parts;byRef=new Map(parts.map(p=>[p.ref,p]));
  for(const label of labelNodes.values())label.remove();labelNodes.clear();
  selected=byRef.get(requestedRef)||null;makeFilters();attachLabels();renderList();renderInspector();
 }
 // KiCad emits one primitive per CAD face. Merge by material within each
 // component to keep orbiting smooth while preserving part selection.
 boardRoot.updateMatrixWorld(true);
 for(const node of [...boardRoot.children[0].children]){
  if(node.isMesh||(minimal&&minimalModel.report.jacks.some(jack=>jack.ref===node.name)))continue;
  const groups=new Map(),inverse=node.matrixWorld.clone().invert();
  node.traverse(mesh=>{if(!mesh.isMesh)return;
   const material=mesh.material;if(Array.isArray(material))return;
   const geometry=mesh.geometry.clone().applyMatrix4(new THREE.Matrix4().multiplyMatrices(inverse,mesh.matrixWorld));
   if(!groups.has(material))groups.set(material,[]);groups.get(material).push(geometry);
  });
  if(!groups.size)continue;
  const merged=[];
  for(const [material,geometries] of groups){
   const geometry=mergeGeometries(geometries,false);
   if(!geometry){for(const g of geometries)g.dispose();continue;}
   merged.push(new THREE.Mesh(geometry,material));for(const g of geometries)g.dispose();
  }
  if(merged.length===groups.size){node.clear();for(const mesh of merged)node.add(mesh);}
 }
 // Keep the Teensy PCB, two male header rows and four 1x12 sockets separate.
 const teensyNode=boardRoot.getObjectByName(sanitize('U6'));
 if(teensyNode){
  const pinGold=new THREE.MeshStandardMaterial({color:0xd8b04c,roughness:.26,metalness:.88});
  const solderTin=new THREE.MeshStandardMaterial({color:0xc9cfd6,roughness:.22,metalness:.92});
  const pinBottom=minimal?-minimalModel.report.teensyPcbBottomMm-.7:-7.2,pinTop=minimal?1.9:2.3;
  const dummy=new THREE.Object3D();
  for(const [row,rz] of [-7.62,7.62].entries()){
   const header=new THREE.Group();header.name=`U6.HEADER${row+1}`;header.userData.teensyHeader=true;header.scale.setScalar(.001);
   const pins=new THREE.InstancedMesh(new THREE.BoxGeometry(.64,pinTop-pinBottom,.64),pinGold,24);
   const solderGroup=new THREE.Group();solderGroup.scale.setScalar(.001);
   const domes=new THREE.InstancedMesh(new THREE.ConeGeometry(.74,.56,10),solderTin,24);
   for(let col=0;col<24;col++){
    const rx=(col-11.5)*2.54;
    dummy.position.set(rx,(pinTop+pinBottom)/2,rz);dummy.updateMatrix();pins.setMatrixAt(col,dummy.matrix);
    dummy.position.set(rx,1.88,rz);dummy.updateMatrix();domes.setMatrixAt(col,dummy.matrix);
   }
   pins.instanceMatrix.needsUpdate=true;domes.instanceMatrix.needsUpdate=true;
   header.add(pins);solderGroup.add(domes);teensyNode.add(header,solderGroup);
  }
 }

 modelGroup.add(boardRoot);modelGroup.updateMatrixWorld(true);
 const fullBox=new THREE.Box3().setFromObject(modelGroup);
 origin=fullBox.getCenter(new THREE.Vector3());origin.y=minimal?1.7:0;
 modelGroup.position.copy(origin).multiplyScalar(-1);modelGroup.updateMatrixWorld(true);
 if(modular){
  // Fusion: panel x=PCB x−19.73, panel y=PCB z+18.48;
  // the flat underside faces the panel, on 10 mm standoffs behind the base.
  boardTransform.makeRotationX(Math.PI);
  boardTransform.setPosition(origin.x-110.98,housingData.viewerStack.pcbUnderside,45.77-origin.z);
  modelGroup.applyMatrix4(boardTransform);modelGroup.updateMatrixWorld(true);
 }
 for(const p of parts){
  const obj=boardRoot.getObjectByName(sanitize(p.ref));
  if(obj){objects.set(p.ref,obj);obj.traverse(child=>{if(child.isMesh)child.userData.ref=p.ref;});}
  let box=obj?new THREE.Box3().setFromObject(obj):new THREE.Box3();
  const pads=padBounds(p);
  if(!box||box.isEmpty()) box=pads.clone();
  else{
   const size=box.getSize(new THREE.Vector3());
   if(size.x<1.2||size.y<.6||size.z<1.2||size.x*size.y*size.z<1.5) box.union(pads);
  }
  boxes.set(p.ref,box);
 }
 boardRoot.traverse(o=>{if(o.isMesh){pickMeshes.push(o);o.castShadow=true;o.receiveShadow=true;}});
 const module=objects.get('U6');if(module)module.visible=moduleVisible;
 if($('module-toggle'))$('module-toggle').checked=moduleVisible;
 if(modular){
  setPcbColor('black');
  const housing=addModularAssembly({scene,housingData,byRef,objects,boxes,pickMeshes,boardPoint:point,branding:minimalLogo?.warft});
  housingGroup=housing.group;housingMatrixGroup=housing.matrixGroup;housingPjGroup=housing.pjGroup;updateMatrixLeds=housing.updateMatrixLeds;
  housingAudioGroup=housing.audioGroup;housingAudioGroup.visible=audioJacksVisible;
  housingCableGroups=housing.cableGroups;for(const group of housingCableGroups)group.visible=cablesVisible;
  housingDinGroup=housing.dinGroup;housingDinGroup.visible=dinVisible;
  housingUsbGroup=housing.usbGroup;housingUsbGroup.visible=usbPortVisible;
  housingGroup.visible=housingVisible;housingMatrixGroup.visible=matrixVisible;housingPjGroup.visible=pjVisible;
  parts.push(...housing.parts);makeFilters();attachLabels();renderList();
  if(byRef.has(requestedRef))select(requestedRef,{openDetails:false});
 }else{
 const controlDeck=housingData?.plates.find(plate=>plate.id==='COMMON_1');
 const panelTopY=minimal?11.2+origin.y:controlDeck?controlDeck.origin[1]+housingData.thickness:undefined;
 const encoders=addEncoderAssemblies({scene,moduleModel:encoderGLTF.scene,rotaryModel:rotaryGLTF.scene,byRef,objects,boxes,pickMeshes,origin,panelTopY,headerParts:minimalModel?.encoderHeaders,directSolder:minimalModel?{barePcb:true,boardTop:data.thickness}:null});
 encoderLightUpdates.push(encoders.updateLeds);
 encoderGroup=encoders.group;setEncoderColor=encoders.setColor;setPcbColor('black');encoderGroup.visible=encodersVisible;
 encoderGroup.traverse(o=>{if(o.isMesh){o.castShadow=true;o.receiveShadow=true;}});
 if(minimal){
  const top=Math.max(...encoders.centers.map(c=>c.topY));
  minimalModel.report.encoderBaseMm=top;
  const all=new THREE.Box3().setFromObject(encoders.group);minimalModel.report.shaftTipMm=all.max.y+origin.y;
  const carrierBox=new THREE.Box3().setFromObject(modelGroup);
  const totalTop=Math.max(carrierBox.max.y,all.max.y)+origin.y,bottom=Math.min(carrierBox.min.y,all.min.y)+origin.y;
  minimalModel.report.overallHeightMm=totalTop-bottom;
  minimalModel.report.lowestPointMm=bottom;
  const tallestParts=[...objects].filter(([ref])=>!ref.startsWith('ENC')).map(([ref,node])=>({ref,topMm:new THREE.Box3().setFromObject(node).max.y+origin.y})).sort((a,b)=>b.topMm-a.topMm);
  minimalModel.report.tallestCarrierPart=tallestParts[0];
  minimalModel.report.carrierStackHeightMm=carrierBox.max.y+origin.y-bottom;
  const encoderBodyTop=Math.max(...encoders.centers.map(c=>c.bodyTopY));
  minimalModel.report.encoderBodyTopMm=encoderBodyTop;
  minimalModel.report.bodyStackHeightMm=Math.max(encoderBodyTop,carrierBox.max.y+origin.y)-bottom;
  $('concept-dimensions').textContent=`From PCB underside:\nEncoder mounting plane: ${top.toFixed(1)} mm\nTeensy top: ${minimalModel.report.teensyTopMm.toFixed(1)} mm\n3.5 mm jack tops: 7.2 mm\nEncoder shaft tips: ${(all.max.y+origin.y).toFixed(1)} mm\nEncoder body tops: ${encoderBodyTop.toFixed(1)} mm\nBody stack incl. pins: ${minimalModel.report.bodyStackHeightMm.toFixed(1)} mm\nOverall incl. underside pins: ${(totalTop-bottom).toFixed(1)} mm`;
 }
 parts.push(...encoders.parts);attachLabels();renderList();if(byRef.has(requestedRef))select(requestedRef,{openDetails:false});
 if(minimal){
  const caseOrigin=origin.clone();caseOrigin.y=0;
  const housing=addMinimalHousing({scene,origin:caseOrigin,pcbOffsetMm:-origin.y,encoderCenters:encoders.centers,byRef,objects,boxes,pickMeshes,logo:minimalLogo});
  housingGroup=housing.group;housingKnobsGroup=housing.knobsGroup;housingMatrixGroup=housing.matrixGroup;housingTouchGroup=housing.touchGroup;updateMatrixLeds=housing.updateMatrixLeds;housingTouchGroup.visible=touchVisible;housingGroup.visible=housingVisible;housingKnobsGroup.visible=knobsVisible;housingMatrixGroup.visible=matrixVisible;
  minimalModel.report.housing=housing.report;
  minimalModel.report.pcbOffsetMm=-origin.y;
  minimalModel.report.encoderRoofClearanceMm=housing.report.topPanelUndersideMm-(minimalModel.report.encoderBodyTopMm-origin.y);
  minimalModel.report.solderTipBaseClearanceMm=minimalModel.report.lowestPointMm-origin.y-housing.report.bottomPanelInsideMm;
  dimensionsGroup=addCaseDimensions({scene,origin:caseOrigin,bounds:housing.report.boundsMm});
  encoderLightUpdates.push(housing.updateLeds);parts.push(...housing.parts);makeFilters();attachLabels();renderList();
  $('concept-dimensions').textContent+=`\nAluminium housing: ${housing.report.widthMm} × ${housing.report.depthMm} × ${housing.report.shellHeightMm} mm\nInternal width: ${housing.report.insideWidthMm.toFixed(1)} mm\nSheet: ${housing.report.panelThicknessMm} mm · inside bend R${housing.report.insideBendRadiusMm} mm\nIncluding knobs + feet: ${housing.report.overallWithKnobsMm.toFixed(1)} mm high`;
 }
 if(housingData){
  const housing=addHousingAssembly({scene,housingData,origin,encoderCenters:encoders.centers,byRef,objects,boxes,pickMeshes});
  housingGroup=housing.group;
  endCapsGroup=housing.endCapsGroup;
  housingKnobsGroup=housing.knobsGroup;
  housingTouchGroup=housing.touchGroup;
  housingMatrixGroup=housing.matrixGroup;
  housingFoamGroup=housing.foamGroup;
  housingBatteryGroup=housing.batteryGroup;
  housingPjGroup=housing.pjGroup;
  updateMatrixLeds=housing.updateMatrixLeds||null;
  encoderLightUpdates.push(housing.updateEncoderLeds);
  for(const grp of [endCapsGroup,housingKnobsGroup,housingTouchGroup,housingMatrixGroup,housingFoamGroup,housingBatteryGroup,housingPjGroup]){
   grp?.traverse(o=>{if(o.isMesh){o.castShadow=true;o.receiveShadow=true;}});
  }
  housingGroup.visible=housingVisible;
  housingKnobsGroup.visible=knobsVisible;
  housingTouchGroup.visible=touchVisible;
  housingMatrixGroup.visible=matrixVisible;
  housingFoamGroup.visible=foamVisible;
  housingBatteryGroup.visible=batteryVisible;
  housingPjGroup.visible=pjVisible;
  for(const [id,val] of [['housing-toggle',housingVisible],['knobs-toggle',knobsVisible],['touch-toggle',touchVisible],['matrix-toggle',matrixVisible],['foam-toggle',foamVisible],['battery-toggle',batteryVisible],['pj-toggle',pjVisible]]){
   if($(id))$(id).checked=val;
  }
  parts.push(...housing.parts);
  attachLabels();
  renderList();
  if(byRef.has(requestedRef))select(requestedRef,{openDetails:false});
 }
 const speaker=minimal?null:addSpeakerAssembly({scene,origin,byRef,objects,boxes,pickMeshes,pcbTopY:data.thickness,sdEdgeZ:96});
 if(speaker){
  speakerGroup=speaker.group;speakerGroup.visible=speakerVisible;
  if($('speaker-toggle'))$('speaker-toggle').checked=speakerVisible;
  parts.push(speaker.part);attachLabels();renderList();
  if(byRef.has(requestedRef))select(requestedRef,{openDetails:false});
 }
 }
 if(!minimal){
  if(modular){
   const envelope=new THREE.Box3(),cables=new Set(housingCableGroups);
   // Harnesses are nested inside connector/matrix groups; skip their entire subtrees.
   const includeSolid=object=>{
    if(cables.has(object))return;
    if(object.geometry){
     if(!object.geometry.boundingBox)object.geometry.computeBoundingBox();
     envelope.union(object.geometry.boundingBox.clone().applyMatrix4(object.matrixWorld));
    }
    for(const child of object.children)includeSolid(child);
   };
   for(const g of [modelGroup,housingGroup,housingMatrixGroup,housingPjGroup,housingAudioGroup,housingUsbGroup,housingDinGroup])if(g){g.updateWorldMatrix(true,true);includeSolid(g);}
   dimensionsGroup=addCaseDimensions({scene,origin:new THREE.Vector3(),frontPlane:true,bounds:{min:[-housingData.width/2,envelope.min.y,-housingData.height/2],max:[housingData.width/2,envelope.max.y,housingData.height/2]}});
  }else{
   const envelope=new THREE.Box3();
   for(const plate of housingData.plates)for(const [u,v] of plate.outer)for(const w of [0,housingData.thickness]){
    envelope.expandByPoint(new THREE.Vector3(...plate.origin).addScaledVector(new THREE.Vector3(...plate.ux),u).addScaledVector(new THREE.Vector3(...plate.uy),v).addScaledVector(new THREE.Vector3(...plate.uz),w));
   }
   dimensionsGroup=addCaseDimensions({scene,origin,bounds:{min:envelope.min.toArray(),max:envelope.max.toArray()}});
  }
  dimensionsGroup.visible=$('dimensions-toggle').checked;
 }
 // Grounded studio shadow plane underneath the lowest housing/board point
 const floorBox=new THREE.Box3().setFromObject(modelGroup);
 if(housingGroup)floorBox.expandByObject(housingGroup);
 if(speakerGroup)floorBox.expandByObject(speakerGroup);
 buildStudioFloor(floorBox);
 renderer.shadowMap.needsUpdate=true;
 teensyAssembly=separateTeensy({scene,objects,boxes,pickMeshes,parts,byRef});
 for(const root of teensyAssembly.hardware)root.visible=teensyHardwareVisible;
 attachLabels();renderList();
 if(byRef.has(requestedRef))select(requestedRef,{openDetails:false});
 // Missing / paper-thin solids get a selectable pad-sized volume (invisible) so pick + red box always work.
 for(const p of parts){
  const box=ensureSelectionBox(p.ref); if(!box)continue;
  if(objects.has(p.ref))continue;
  const size=box.getSize(new THREE.Vector3());
  const proxy=new THREE.Mesh(new THREE.BoxGeometry(Math.max(size.x,2.4),Math.max(size.y,1.5),Math.max(size.z,2.4)),new THREE.MeshBasicMaterial({visible:false}));
  proxy.position.copy(box.getCenter(new THREE.Vector3()));
  proxy.userData.ref=p.ref;
  modelGroup.attach(proxy);
  objects.set(p.ref,proxy);
  pickMeshes.push(proxy);
 }
 const roots=[modelGroup,...teensyAssembly.roots,...[housingGroup,endCapsGroup,encoderGroup,housingKnobsGroup,housingTouchGroup,housingMatrixGroup,housingFoamGroup,housingBatteryGroup,housingPjGroup,housingAudioGroup,housingUsbGroup,housingDinGroup].filter(Boolean).flatMap(g=>g.children),...(speakerGroup?[speakerGroup]:[])];
 assemblyViews=createAssemblyViews({scene,roots,objects,boxes,floorY:studioFloorY+1});
 ready=true;resize();fit();
 const arrangement=new URLSearchParams(location.search).get('arrangement');
 if(['exploded','side-by-side'].includes(arrangement))setArrangement(arrangement);
 updateSelection();updateGeometryNotice();$('loading').hidden=true;
 // Bounded diagnostics for browser QA; no source data or credentials leave this page.
 window.boardExplorer={getState:()=>({ready,layout,arrangement:assemblyViews?.mode,concept:minimalModel?.report||null,selected:selected?.ref,pin:selectedPin?.number,category,parts:parts.length,models:objects.size,visibleLabels:[...labelNodes.values()].filter(e=>!e.hidden).map(e=>e.dataset.ref),moduleVisible,teensyHardwareVisible,teensyHardwareParts:teensyAssembly.hardware.length,encodersVisible,knobsVisible,touchVisible,matrixVisible,foamVisible,batteryVisible,pjVisible,speakerVisible,housingVisible}),select,selectPin,fit,setArrangement,exportModels:async()=>{if(assemblyViews.mode!=='assembled')throw new Error('Export models from Assembled view.');const {exportAssemblyModel}=await import('./model-export.js');return exportAssemblyModel(roots,layout);}};
}
let lastLabels=0;
let canvasVisible=true;
new IntersectionObserver(([entry])=>{canvasVisible=entry.isIntersecting;}).observe(canvas);
function updateCameraDepth(){
 // All coordinates are mm. CAD coating layers are only 0.025–0.05 mm
 // apart; a fixed 0.1 mm near plane loses their separation at wide zoom.
 // Keep the near plane at 2% of the orbit distance, leaving ample room
 // for close inspection while retaining precision at the 650 mm limit.
 const distance=camera.position.distanceTo(controls.target);
 const near=Math.max(.25,distance/50),far=Math.max(400,distance+400);
 if(Math.abs(camera.near-near)>near*.001||Math.abs(camera.far-far)>.1){
  camera.near=near;camera.far=far;camera.updateProjectionMatrix();
 }
}
function animate(now){
 requestAnimationFrame(animate);
 if(!canvasVisible)return;
 if(animation){const t=Math.max(0,Math.min((now-animation.start)/500,1)),e=t*t*(3-2*t);camera.position.lerpVectors(animation.fromPosition,animation.toPosition,e);controls.target.lerpVectors(animation.fromTarget,animation.toTarget,e);if(t===1)animation=null;}
 if(studioFloorGroup){const above=camera.position.y>studioFloorY+1;studioFloorGroup.visible=above&&studioFloorGroup.userData.enabled;studioFloorGroup.userData.contactShadows.visible=above;}
 if(matrixVisible&&updateMatrixLeds)updateMatrixLeds(now);
 for(const update of encoderLightUpdates)update?.(now);
 controls.update();updateCameraLights();updateCameraDepth();
 lightRenderer.render(scene,camera);
 // Always draw selection / pin overlays on top of translucent housing
 if(selectionOutline.visible||pinGroup.children.length){
  const prevAutoClear=renderer.autoClear;
  renderer.autoClear=false;
  renderer.clearDepth();
  renderer.render(overlayScene,camera);
  renderer.autoClear=prevAutoClear;
 }
 if(ready&&now-lastLabels>90){updateLabels();lastLabels=now;}
}
requestAnimationFrame(animate);
init().catch(error=>{$('loading-text').textContent=`Unable to load the 3D board: ${error.message}`;console.error(error);});
