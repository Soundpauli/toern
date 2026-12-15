import * as THREE from 'three';
import { GLTFExporter } from 'three/addons/exporters/GLTFExporter.js';

// Export the mechanical model only: no studio, selection proxies or dimensions.
// glTF uses metres; the viewer's assembly coordinates are millimetres.
export async function exportAssemblyModel(roots,layout){
 const scene=new THREE.Scene();scene.name=`TOERN ${layout}`;
 const assembly=new THREE.Group();assembly.name=`${layout} assembly (metres)`;assembly.scale.setScalar(.001);scene.add(assembly);
 const materials=new Map();
 function portableMaterial(source){
  if(materials.has(source))return materials.get(source);
  const material=source.clone();
  if(material.color){
   const peak=Math.max(material.color.r,material.color.g,material.color.b);
   if(peak>1&&material.emissive){material.emissive.copy(material.color).multiplyScalar(1/peak);material.emissiveIntensity=Math.max(material.emissiveIntensity,peak);}
   for(const channel of ['r','g','b'])material.color[channel]=THREE.MathUtils.clamp(material.color[channel],0,1);
  }
  materials.set(source,material);return material;
 }
 const unique=[...new Set(roots)].filter(root=>!roots.some(other=>other!==root&&isAncestor(other,root)));
 for(const root of unique){
  root.updateWorldMatrix(true,true);
  const copy=root.clone(true);copy.matrixAutoUpdate=false;copy.matrix.copy(root.matrixWorld);
  const remove=[];
  copy.traverse(node=>{
   node.visible=true;
   if(node.isMesh&&(node.material?.visible===false||node.material?.isShaderMaterial))remove.push(node);
   else if(node.material)node.material=Array.isArray(node.material)?node.material.map(portableMaterial):portableMaterial(node.material);
  });
  remove.forEach(node=>node.removeFromParent());assembly.add(copy);
 }
 scene.updateMatrixWorld(true);
 return new GLTFExporter().parseAsync(scene,{binary:true,onlyVisible:true,maxTextureSize:2048});
}
function isAncestor(parent,node){for(let p=node.parent;p;p=p.parent)if(p===parent)return true;return false;}
