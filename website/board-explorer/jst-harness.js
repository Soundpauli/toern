import * as THREE from 'three';

// Fit one rigid housing to all of its leads, rather than moving its individual
// terminals independently. Floor coordinates are X/Z, with the wire face -Z.
export function fitJstHarness(wires,attachments,world,box,floorY=null,exploded=false){
 const frame=new THREE.Matrix4().makeRotationX(exploded?-Math.PI/2:0),inverseFrame=frame.clone().invert();
 const sourceWorld=frame.clone().multiply(world),sourceBox=box.clone().applyMatrix4(frame);
 const freeCenter=new THREE.Vector3(0,4.5,0).applyMatrix4(sourceWorld);
 const starts=attachments.map(p=>p.clone().applyMatrix4(frame));
 // Actual pin offsets in the connector's local row, including unpopulated pins.
 const invSource=sourceWorld.clone().invert();
 const offsets=wires.map(w=>w.free.clone().applyMatrix4(frame).applyMatrix4(invSource).x);
 const mean=starts.reduce((p,v)=>p.add(v),new THREE.Vector3()).multiplyScalar(1/starts.length);
 const inverseRotation=new THREE.Matrix4().extractRotation(sourceWorld).invert();
 const lateral=Math.max(6,(Math.max(...starts.map(p=>p.x))-Math.min(...starts.map(p=>p.x)))/2+6);
 let best;
 for(const angle of [0,Math.PI/2,Math.PI,Math.PI*1.5]){
  let x=mean.x,z=mean.z+wires.reduce((sum,w)=>sum+w.length,0)/wires.length*.95,yaw=angle;
  const rotation=new THREE.Matrix4().makeRotationY(yaw).multiply(new THREE.Matrix4().makeRotationX(-Math.PI/2)).multiply(inverseRotation);
  const relative=sourceBox.clone().translate(freeCenter.clone().negate()).applyMatrix4(rotation);
  const y=floorY===null?mean.y:floorY-relative.min.y;
  for(let iteration=0;iteration<45;iteration++){
   const h=Array(9).fill(0),gradient=[0,0,0];
   for(let i=0;i<wires.length;i++){
    const px=offsets[i]*Math.cos(yaw),pz=-offsets[i]*Math.sin(yaw);
    const dx=x+px-starts[i].x,dy=y-starts[i].y,dz=z+pz-starts[i].z;
    const length=Math.hypot(dx,dy,dz)||1,error=length-wires[i].length;
    const jacobian=[dx/length,dz/length,(-dx*offsets[i]*Math.sin(yaw)-dz*offsets[i]*Math.cos(yaw))/length];
    for(let r=0;r<3;r++){gradient[r]+=jacobian[r]*error;for(let c=0;c<3;c++)h[r*3+c]+=jacobian[r]*jacobian[c];}
   }
   for(const i of [0,4,8])h[i]+=.0001;
   const step=new THREE.Vector3(...gradient).negate().applyMatrix3(new THREE.Matrix3().set(...h).invert());
   x=THREE.MathUtils.clamp(x+THREE.MathUtils.clamp(step.x,-8,8),mean.x-lateral,mean.x+lateral);z+=THREE.MathUtils.clamp(step.y,-8,8);yaw+=THREE.MathUtils.clamp(step.z,-.3,.3);
   if(step.length()<1e-7)break;
  }
  const errors=starts.map((start,i)=>Math.hypot(x+offsets[i]*Math.cos(yaw)-start.x,y-start.y,z-offsets[i]*Math.sin(yaw)-start.z)-wires[i].length);
  const score=errors.reduce((sum,e)=>sum+e*e,0)+Math.abs(x-mean.x)*1e-7;
  if(!best||score<best.score)best={x,y,z,yaw,score};
 }
 // An unequal lead pair may need a small service bend. Keep every chord no
 // longer than its measured cable, then preserve the surplus in the lead.
 const valid=t=>starts.every((start,i)=>Math.hypot(mean.x+(best.x-mean.x)*t+offsets[i]*Math.cos(best.yaw)-start.x,best.y-start.y,mean.z+(best.z-mean.z)*t-offsets[i]*Math.sin(best.yaw)-start.z)<=wires[i].length+1e-7);
 let low=0,high=1;
 if(!valid(1)){for(let i=0;i<35;i++){const t=(low+high)/2;if(valid(t))low=t;else high=t;}best.x=mean.x+(best.x-mean.x)*low;best.z=mean.z+(best.z-mean.z)*low;}
 const rotation=new THREE.Matrix4().makeRotationY(best.yaw).multiply(new THREE.Matrix4().makeRotationX(-Math.PI/2)).multiply(inverseRotation);
 const delta=new THREE.Matrix4().makeTranslation(best.x,best.y,best.z).multiply(rotation).multiply(new THREE.Matrix4().makeTranslation(...freeCenter.clone().negate().toArray()));
 return inverseFrame.multiply(delta).multiply(frame);
}

export function leadCurve(start,end,length){
 if(length-start.distanceTo(end)<.02)return new THREE.LineCurve3(start,end);
 const direction=end.clone().sub(start),side=new THREE.Vector3(-direction.z,0,direction.x).normalize();
 if(side.lengthSq()<.1)side.set(1,0,0);
 // Keep the main run straight; take up unavoidable unequal-lead slack only
 // in the short service section next to the rigid housing.
 const join=start.clone().addScaledVector(direction,.8),tail=end.clone().sub(join);
 const make=offset=>{
  const path=new THREE.CurvePath();path.add(new THREE.LineCurve3(start,join));
  path.add(new THREE.CubicBezierCurve3(join,join.clone().addScaledVector(tail,1/3).addScaledVector(side,offset),join.clone().addScaledVector(tail,2/3).addScaledVector(side,offset),end));
  return path;
 };
 let low=0,high=length;
 for(let i=0;i<28;i++){const offset=(low+high)/2;if(make(offset).getLength()<length)low=offset;else high=offset;}
 return make((low+high)/2);
}
