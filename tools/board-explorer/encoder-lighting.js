import * as THREE from 'three';

export const ENCODER_COLORS=[0x707000,0x184f70,0xff3b30,0x707000];

// Pulse once every two quarter notes at 100 BPM; stay dimly red between pulses.
export function createEncoderPlaybackLight(material){
 const litColor=material.color.clone();
 const dimColor=litColor.clone().multiplyScalar(.22);
 const litIntensity=material.emissiveIntensity;
 let previous;
 return now=>{
  const on=now%1200<300;
  if(on===previous)return;
  previous=on;
  material.color.copy(on?litColor:dimColor);
  material.emissiveIntensity=litIntensity*(on?1:.2);
 };
}
