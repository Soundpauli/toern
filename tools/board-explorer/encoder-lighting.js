import * as THREE from 'three';

export const ENCODER_COLORS=[0xffff00,0x38b6ff,0xff3b30,0xffff00];

// Pulse on every quarter note at 100 BPM; keep red dimly lit between beats.
export function createEncoderPlaybackLight(material){
 const litColor=material.color.clone();
 const dimColor=litColor.clone().multiplyScalar(.22);
 const litIntensity=material.emissiveIntensity;
 let previous;
 return now=>{
  const on=now%600<300;
  if(on===previous)return;
  previous=on;
  material.color.copy(on?litColor:dimColor);
  material.emissiveIntensity=litIntensity*(on?1:.2);
 };
}
