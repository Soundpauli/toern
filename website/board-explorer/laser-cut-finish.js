// Deterministic display tolerances for a carefully assembled, laser-cut case.
// CAD contours and connector centres remain the manufacturing source of truth.
const JOINT_GAP_SCALE=0.9;

export function createLaserCutFinish(plate,thickness){
 let seed=0;
 for(const char of plate.id)seed=(seed*31+char.charCodeAt(0))>>>0;
 const phase=(seed%997)/997*Math.PI*2;
 const outer=plate.outer;
 const area=outer.reduce((sum,p,i)=>{
  const q=outer[(i+1)%outer.length];return sum+p[0]*q[1]-q[0]*p[1];
 },0);
 const winding=area>0?1:-1;
 let perimeter=0;
 const segments=outer.map((a,i)=>{
  const b=outer[(i+1)%outer.length],dx=b[0]-a[0],dy=b[1]-a[1],length=Math.hypot(dx,dy);
  const segment={a,dx,dy,length,start:perimeter,nx:-dy/length*winding,ny:dx/length*winding};
  perimeter+=length;return segment;
 });
 const cache=new Map();
 const smooth=t=>{t=Math.max(0,Math.min(1,t));return t*t*(3-2*t);};
 function sample(x,y){
  const key=`${x},${y}`;
  if(cache.has(key))return cache.get(key);
  let distance2=Infinity,best=0,along=0;
  segments.forEach((s,i)=>{
   const t=Math.max(0,Math.min(1,((x-s.a[0])*s.dx+(y-s.a[1])*s.dy)/(s.length*s.length)));
   const d=(x-s.a[0]-s.dx*t)**2+(y-s.a[1]-s.dy*t)**2;
   if(d<distance2){distance2=d;best=i;along=t;}
  });
  const s=segments[best];let nx=s.nx,ny=s.ny;
  if(along<.0001||along>.9999){
   const next=segments[(best+(along<.0001?-1:1)+segments.length)%segments.length];
   const denominator=Math.max(.4,1+nx*next.nx+ny*next.ny);
   nx=(nx+next.nx)/denominator;ny=(ny+next.ny)/denominator;
  }
  const position=(s.start+along*s.length)/perimeter;
  const wave=1.1*(.018*Math.sin(position*Math.PI*22+phase)+.008*Math.sin(position*Math.PI*54-phase));
  let handling=0;
  for(const centre of [.17,.48,.79]){
   const d=(position-centre)*perimeter/1.4;
   handling+=.055*Math.exp(-d*d);
  }
  const result={nx,ny,weight:1-smooth((Math.sqrt(distance2)-.04)/.61),inset:JOINT_GAP_SCALE*(.085+.015*Math.sin(phase))+wave+handling};
  cache.set(key,result);return result;
 }
 return {
  // Extra contour samples let long cuts have subtle waviness between corners.
  path(points){
   const result=[];
   for(let i=0;i<points.length;i++){
    const a=points[i],b=points[(i+1)%points.length],steps=Math.max(1,Math.ceil(Math.hypot(b[0]-a[0],b[1]-a[1])/2));
    for(let k=0;k<steps;k++)result.push([a[0]+(b[0]-a[0])*k/steps,a[1]+(b[1]-a[1])*k/steps]);
   }
   return result;
  },
  apply(geometry){
   const positions=geometry.attributes.position;
   for(let i=0;i<positions.count;i++){
    const x=positions.getX(i),y=positions.getY(i),z=positions.getZ(i),edge=sample(x,y);
    // Narrow variable kerf clearance and very slight cut taper; holes stay fixed.
    const inset=edge.weight*(edge.inset+1.1*.018*(z/thickness-.5));
    positions.setX(i,x+edge.nx*inset);positions.setY(i,y+edge.ny*inset);
    // A trace of sheet bow, shared by skins and engraved floors. Keep the optical cover planar.
    if(plate.id!=='32_16_2')positions.setZ(i,z+1.1*.025*Math.sin(phase)*Math.sin(Math.PI*x/plate.width)*Math.sin(Math.PI*y/plate.height));
   }
   positions.needsUpdate=true;
   if(geometry.attributes.normal)geometry.computeVertexNormals();
   geometry.computeBoundingBox();geometry.computeBoundingSphere();
   return geometry;
  },
 };
}
