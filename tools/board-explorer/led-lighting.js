import * as THREE from 'three';

// Keep LED radiance above display white until the final pass. Only the brightest
// sources contribute a lens halo; the housing and its engravings stay sharp.
export function createLightRenderer(renderer){
 const makeTarget=()=>new THREE.WebGLRenderTarget(1,1,{
  type:THREE.HalfFloatType,
  minFilter:THREE.LinearFilter,
  magFilter:THREE.LinearFilter,
  depthBuffer:false,
 });
 const sceneTarget=makeTarget();
 sceneTarget.depthBuffer=true;
 sceneTarget.samples=Math.min(4,renderer.capabilities.maxSamples);
 const glowTarget=makeTarget(),blurTarget=makeTarget();
 const vertexShader=`varying vec2 vUv;
  void main(){vUv=uv;gl_Position=vec4(position.xy,0.0,1.0);}`;
 const material=(uniforms,fragmentShader,toneMapped=false)=>new THREE.ShaderMaterial({
  uniforms,vertexShader,fragmentShader,depthTest:false,depthWrite:false,toneMapped,
 });
 const extract=material({source:{value:sceneTarget.texture}},`
  uniform sampler2D source;varying vec2 vUv;
  void main(){
   vec3 color=texture2D(source,vUv).rgb;
   float peak=max(color.r,max(color.g,color.b));
   float highlight=smoothstep(1.5,3.0,peak);
   gl_FragColor=vec4(color*highlight,1.0);
  }`);
 const blur=material({source:{value:glowTarget.texture},stepUv:{value:new THREE.Vector2()}},`
  uniform sampler2D source;uniform vec2 stepUv;varying vec2 vUv;
  void main(){
   vec3 light=texture2D(source,vUv).rgb*0.227027;
   light+=(texture2D(source,vUv+stepUv*1.384615).rgb
          +texture2D(source,vUv-stepUv*1.384615).rgb)*0.316216;
   light+=(texture2D(source,vUv+stepUv*3.230769).rgb
          +texture2D(source,vUv-stepUv*3.230769).rgb)*0.070270;
   gl_FragColor=vec4(light,1.0);
  }`);
 const composite=material({source:{value:sceneTarget.texture},glow:{value:glowTarget.texture}},`
  uniform sampler2D source;uniform sampler2D glow;varying vec2 vUv;
  void main(){
   vec4 surface=texture2D(source,vUv);
   vec3 halo=texture2D(glow,vUv).rgb*0.38;
   float haloAlpha=clamp(max(halo.r,max(halo.g,halo.b)),0.0,1.0);
   gl_FragColor=vec4(surface.rgb+halo,max(surface.a,haloAlpha));
   #include <tonemapping_fragment>
   #include <colorspace_fragment>
  }`,true);
 const quad=new THREE.Mesh(new THREE.PlaneGeometry(2,2),extract);
 quad.frustumCulled=false;
 const passScene=new THREE.Scene();passScene.add(quad);
 const passCamera=new THREE.Camera();
 function pass(target,shader){
  renderer.setRenderTarget(target);quad.material=shader;renderer.render(passScene,passCamera);
 }
 return {
  setSize(width,height){
   const ratio=renderer.getPixelRatio();
   const w=Math.max(1,Math.round(width*ratio)),h=Math.max(1,Math.round(height*ratio));
   sceneTarget.setSize(w,h);
   glowTarget.setSize(Math.max(1,Math.ceil(w/2)),Math.max(1,Math.ceil(h/2)));
   blurTarget.setSize(glowTarget.width,glowTarget.height);
  },
  render(scene,camera){
   renderer.setRenderTarget(sceneTarget);renderer.render(scene,camera);
   pass(glowTarget,extract);
   blur.uniforms.source.value=glowTarget.texture;
   blur.uniforms.stepUv.value.set(1.4/glowTarget.width,0);
   pass(blurTarget,blur);
   blur.uniforms.source.value=blurTarget.texture;
   blur.uniforms.stepUv.value.set(0,1.4/glowTarget.height);
   pass(glowTarget,blur);
   pass(null,composite);
  },
 };
}
