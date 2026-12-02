import * as THREE from 'three';

export const ENCODER_COLORS=[0xffff00,0x38b6ff,0xff3b30,0xffff00];

// Accent beat 1 of each 4/4 bar at 100 BPM; keep red dimly lit on beats 2–4.
export function createEncoderPlaybackLight(material){
 const litColor=material.color.clone();
 const dimColor=litColor.clone().multiplyScalar(.22);
 const litIntensity=material.emissiveIntensity;
 let previous;
 return now=>{
  const on=now%2400<300;
  if(on===previous)return;
  previous=on;
  material.color.copy(on?litColor:dimColor);
  material.emissiveIntensity=litIntensity*(on?1:.2);
 };
}
