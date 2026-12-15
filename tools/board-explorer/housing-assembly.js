import { createEncoderPlaybackLight } from './encoder-lighting.js?v=warft-front-smaller-left-20261202';
import * as THREE from 'three';
import { mergeGeometries } from 'three/addons/utils/BufferGeometryUtils.js';
import { createLaserCutFinish } from './laser-cut-finish.js';

function makeShape(outer, holes){
 const shape=new THREE.Shape();
 if(!outer.length)return shape;
 // Normalize winding so ExtrudeGeometry generates outward-facing normals on both outer walls
 // (CCW, positive area) and every cutout hole's 3.2 mm inner wall (CW, negative area).
 const outerPts=polygonArea(outer)<0?outer.slice().reverse():outer;
 shape.moveTo(outerPts[0][0],outerPts[0][1]);
 for(let i=1;i<outerPts.length;i++)shape.lineTo(outerPts[i][0],outerPts[i][1]);
 shape.closePath();
 for(const hole of holes){
  if(hole.length<3)continue;
  const holePts=polygonArea(hole)>0?hole.slice().reverse():hole;
  const path=new THREE.Path();
  path.moveTo(holePts[0][0],holePts[0][1]);
  for(let i=1;i<holePts.length;i++)path.lineTo(holePts[i][0],holePts[i][1]);
  path.closePath();
  shape.holes.push(path);
 }
 return shape;
}

function removeOuterCap(geometry,isBack){
 // The pocket floors and skin close this face. Remove the substrate cap so
 // no engraving floor shares a plane with another rendered triangle.
 const kept=[],groups=[];
 for(const group of geometry.groups){
  const start=kept.length;
  for(let i=group.start;i<group.start+group.count;i+=3){
   const vertex=geometry.index?geometry.index.getX(i):i;
   const normal=geometry.attributes.normal.getZ(vertex);
   if(group.materialIndex===0&&(isBack?normal<-.99:normal>.99))continue;
   for(let j=0;j<3;j++)kept.push(geometry.index?geometry.index.getX(i+j):i+j);
  }
  groups.push({start,count:kept.length-start,materialIndex:group.materialIndex});
 }
 geometry.setIndex(kept);
 geometry.clearGroups();
 groups.forEach(group=>geometry.addGroup(group.start,group.count,group.materialIndex));
 return geometry;
}

function pointInPoly(pt, poly){
 const [px,py]=pt;
 let inside=false;
 for(let i=0,j=poly.length-1;i<poly.length;j=i++){
  const [xi,yi]=poly[i],[xj,yj]=poly[j];
  if(((yi>py)!==(yj>py))&&(px<(xj-xi)*(py-yi)/(yj-yi+1e-12)+xi))inside=!inside;
 }
 return inside;
}

function polygonArea(poly){
 let a=0;
 for(let i=0,j=poly.length-1;i<poly.length;j=i++){
  a+=poly[j][0]*poly[i][1]-poly[i][0]*poly[j][1];
 }
 return a*0.5;
}

function buildEngravingShapes(polylines, tol=0.06){
 // Stitch individual GRAVUR segments end-to-end into closed loops, then nest counter holes inside outer shapes.
 const loops=[];
 const segs=[];
 const dist=(a,b)=>Math.hypot(a[0]-b[0],a[1]-b[1]);
 for(const poly of polylines){
  if(poly.length>=4&&dist(poly[0],poly[poly.length-1])<tol){
   loops.push(poly.slice(0,-1));
  }else if(poly.length>=2){
   segs.push(poly.slice());
  }
 }
 const used=new Array(segs.length).fill(false);
 for(let i=0;i<segs.length;i++){
  if(used[i])continue;
  used[i]=true;
  let chain=segs[i].slice();
  let changed=true;
  while(changed){
   changed=false;
   for(let j=0;j<segs.length;j++){
    if(used[j])continue;
    const s=segs[j];
    if(dist(chain[chain.length-1],s[0])<tol){
     chain.push(...s.slice(1));used[j]=true;changed=true;
    }else if(dist(chain[chain.length-1],s[s.length-1])<tol){
     chain.push(...s.slice(0,-1).reverse());used[j]=true;changed=true;
    }else if(dist(chain[0],s[s.length-1])<tol){
     chain=[...s.slice(0,-1),...chain];used[j]=true;changed=true;
    }else if(dist(chain[0],s[0])<tol){
     chain=[...s.slice(1).reverse(),...chain];used[j]=true;changed=true;
    }
   }
  }
  if(chain.length>=4&&dist(chain[0],chain[chain.length-1])<tol){
   loops.push(chain.slice(0,-1));
  }
 }
 // Remove tiny consecutive duplicates and compute signed area
 const items=loops.map(raw=>{
  const pts=[];
  for(const p of raw){
   if(!pts.length||dist(pts[pts.length-1],p)>1e-4)pts.push(p);
  }
  const area=polygonArea(pts);
  return {pts, absArea:Math.abs(area), area};
 }).filter(it=>it.pts.length>=3&&it.absArea>1e-4);

 // Sort largest first so parent outer contours precede inner counter holes
 items.sort((a,b)=>b.absArea-a.absArea);
 const shapeByIndex=new Map();
 const shapes=[];
 for(let i=0;i<items.length;i++){
  const cur=items[i];
  // Find immediate smallest enclosing container and total nesting depth
  let parentIdx=-1,depth=0;
  for(let j=0;j<i;j++){
   if(pointInPoly(cur.pts[0],items[j].pts)){
    depth++;
    parentIdx=j; // items sorted largest -> smallest, so last match is tightest container
   }
  }
  if(depth%2===0){
   const pts=cur.area<0?cur.pts.slice().reverse():cur.pts;
   const sh=new THREE.Shape();
   sh.moveTo(pts[0][0],pts[0][1]);
   for(let k=1;k<pts.length;k++)sh.lineTo(pts[k][0],pts[k][1]);
   sh.closePath();
   shapes.push(sh);
   shapeByIndex.set(i,sh);
  }else if(parentIdx>=0&&shapeByIndex.has(parentIdx)){
   const pts=cur.area>0?cur.pts.slice().reverse():cur.pts;
   const hole=new THREE.Path();
   hole.moveTo(pts[0][0],pts[0][1]);
   for(let k=1;k<pts.length;k++)hole.lineTo(pts[k][0],pts[k][1]);
   hole.closePath();
   shapeByIndex.get(parentIdx).holes.push(hole);
  }
 }
 return shapes;
}

function makeSatinFrostedTexture(){
 // Fine bead-blasted / sandpaper-like matte tooth for PLEXIGLAS LED B&W II 9H04 SC (Satinice).
 // Builds a crisp tangent-space normalMap + subtle graphite micro-speckle albedo + matte roughnessMap.
 const size=256;
 const H=new Float32Array(size*size);
 let seed=424242;
 const rand=()=>{seed=(seed*1664525+1013904223)>>>0;return (seed>>>8)/16777215;};
 // Pure fine isotropic sandpaper grit (sharp micro-grains, zero blobby waves even at macro zoom)
 for(let i=0;i<size*size;i++){
  H[i]=(rand()+rand()*0.5)/1.5;
 }

 const normCanvas=document.createElement('canvas');
 normCanvas.width=size;normCanvas.height=size;
 const normCtx=normCanvas.getContext('2d');
 const normImg=normCtx.createImageData(size,size);
 const nData=normImg.data;

 const roughCanvas=document.createElement('canvas');
 roughCanvas.width=size;roughCanvas.height=size;
 const roughCtx=roughCanvas.getContext('2d');
 const roughImg=roughCtx.createImageData(size,size);
 const rData=roughImg.data;

 const colCanvas=document.createElement('canvas');
 colCanvas.width=size;colCanvas.height=size;
 const colCtx=colCanvas.getContext('2d');
 const colImg=colCtx.createImageData(size,size);
 const cData=colImg.data;

 const strength=3.8;
 for(let y=0;y<size;y++){
  const ym=(y-1+size)%size, yp=(y+1)%size;
  for(let x=0;x<size;x++){
   const xm=(x-1+size)%size, xp=(x+1)%size;
   const hL=H[y*size+xm], hR=H[y*size+xp], hU=H[ym*size+x], hD=H[yp*size+x];
   const dx=(hL-hR)*strength, dy=(hU-hD)*strength, dz=1.0;
   const inv=1/Math.hypot(dx,dy,dz);
   const idx=(y*size+x)*4;
   nData[idx]=Math.round((dx*inv*0.5+0.5)*255);
   nData[idx+1]=Math.round((dy*inv*0.5+0.5)*255);
   nData[idx+2]=Math.round((dz*inv*0.5+0.5)*255);
   nData[idx+3]=255;

   const hv=H[y*size+x];
   // Very dry matte roughness (210..255) — zero wet/glossy patches
   const rv=Math.max(205,Math.min(255,Math.round(210+45*hv)));
   rData[idx]=rData[idx+1]=rData[idx+2]=rv; rData[idx+3]=255;

   // Subtle-to-medium dry sandpaper mineral-grit speckle
   const cv=Math.round(194+61*hv);
   cData[idx]=cData[idx+1]=cData[idx+2]=cv; cData[idx+3]=255;
  }
 }
 normCtx.putImageData(normImg,0,0);
 roughCtx.putImageData(roughImg,0,0);
 colCtx.putImageData(colImg,0,0);

 const setup=(c, isColor=false)=>{
  const t=new THREE.CanvasTexture(c);
  t.colorSpace=isColor?THREE.SRGBColorSpace:THREE.NoColorSpace;
  t.wrapS=THREE.RepeatWrapping;
  t.wrapT=THREE.RepeatWrapping;
  t.repeat.set(.105,.105); // ~9.5 mm tile -> clear tactile sandpaper grain at normal & close zoom
  t.anisotropy=8;
  return t;
 };
 return {normalTex:setup(normCanvas), roughTex:setup(roughCanvas), colorTex:setup(colCanvas, true)};
}

function makeMoosgummiTextures(){
 // Closed-cell EVA craft foam ("Moosgummi") fine charcoal porous texture + bump map
 const size=256;
 const colCanvas=document.createElement('canvas');
 colCanvas.width=size;colCanvas.height=size;
 const colCtx=colCanvas.getContext('2d');
 const colImg=colCtx.createImageData(size,size);
 const bumpCanvas=document.createElement('canvas');
 bumpCanvas.width=size;bumpCanvas.height=size;
 const bumpCtx=bumpCanvas.getContext('2d');
 const bumpImg=bumpCtx.createImageData(size,size);

 let seed=918273;
 for(let i=0;i<size*size;i++){
  seed=(seed*1664525+1013904223)>>>0;
  const r1=(seed>>>24)/255;
  seed=(seed*1664525+1013904223)>>>0;
  const r2=(seed>>>24)/255;
  // Occasional tiny dark micro-pores typical of closed-cell EVA foam
  const pore=r1<0.12?0.55:1.0;
  const base=(40+18*r2)*pore;
  const idx=i*4;
  colImg.data[idx]=Math.round(base*0.96);
  colImg.data[idx+1]=Math.round(base*1.00);
  colImg.data[idx+2]=Math.round(base*1.07);
  colImg.data[idx+3]=255;
  const b=Math.round((110+125*r2)*pore);
  bumpImg.data[idx]=bumpImg.data[idx+1]=bumpImg.data[idx+2]=b;
  bumpImg.data[idx+3]=255;
 }
 colCtx.putImageData(colImg,0,0);
 bumpCtx.putImageData(bumpImg,0,0);
 const colorTex=new THREE.CanvasTexture(colCanvas);
 colorTex.colorSpace=THREE.SRGBColorSpace;
 colorTex.wrapS=colorTex.wrapT=THREE.RepeatWrapping;
 colorTex.repeat.set(.055,.055);
 const bumpTex=new THREE.CanvasTexture(bumpCanvas);
 bumpTex.wrapS=bumpTex.wrapT=THREE.RepeatWrapping;
 bumpTex.repeat.set(.055,.055);
 return {colorTex, bumpTex};
}

function makeDiamondKnurlMaps(){
 const w=512,h=128;
 const cols=54,rows=10;
 const height=new Float32Array(w*h);
 const sample=(u,v)=>{
  const a=Math.abs(((u*cols+v*rows)%1+1)%1-0.5)*2;
  const b=Math.abs(((u*cols-v*rows)%1+1)%1-0.5)*2;
  return Math.pow(Math.min(a,b),1.15);
 };
 for(let y=0;y<h;y++){
  const v=y/h;
  for(let x=0;x<w;x++)height[y*w+x]=sample(x/w,v);
 }
 const bumpCanvas=document.createElement('canvas');
 bumpCanvas.width=w;bumpCanvas.height=h;
 const bumpImg=bumpCanvas.getContext('2d').createImageData(w,h);
 const bumpData=bumpImg.data;
 const normCanvas=document.createElement('canvas');
 normCanvas.width=w;normCanvas.height=h;
 const normImg=normCanvas.getContext('2d').createImageData(w,h);
 const normData=normImg.data;
 const strength=4.4;
 for(let y=0;y<h;y++){
  const ym=(y-1+h)%h, yp=(y+1)%h;
  for(let x=0;x<w;x++){
   const xm=(x-1+w)%w, xp=(x+1)%w;
   const hv=height[y*w+x];
   const dx=(height[y*w+xp]-height[y*w+xm])*strength;
   const dy=(height[yp*w+x]-height[ym*w+x])*strength;
   const inv=1/Math.hypot(dx,dy,1);
   const idx=(y*w+x)*4;
   const shade=Math.round(8+247*hv);
   bumpData[idx]=bumpData[idx+1]=bumpData[idx+2]=shade;bumpData[idx+3]=255;
   normData[idx]=Math.round((-dx*inv)*127.5+127.5);
   normData[idx+1]=Math.round((-dy*inv)*127.5+127.5);
   normData[idx+2]=Math.round(inv*127.5+127.5);
   normData[idx+3]=255;
  }
 }
 const colCanvas=document.createElement('canvas');
 colCanvas.width=w;colCanvas.height=h;
 const colImg=colCanvas.getContext('2d').createImageData(w,h);
 const colData=colImg.data;
 for(let i=0;i<w*h;i++){
  const ridge=height[i];
  // Mild ridge/valley albedo so knurl reads without overpowering the form
  const c=Math.round(32+48*ridge);
  const idx=i*4;
  colData[idx]=c;colData[idx+1]=c+2;colData[idx+2]=c+6;colData[idx+3]=255;
 }
 bumpCanvas.getContext('2d').putImageData(bumpImg,0,0);
 normCanvas.getContext('2d').putImageData(normImg,0,0);
 colCanvas.getContext('2d').putImageData(colImg,0,0);
 const bumpMap=new THREE.CanvasTexture(bumpCanvas);
 const normalMap=new THREE.CanvasTexture(normCanvas);
 const colorMap=new THREE.CanvasTexture(colCanvas);
 for(const tex of [bumpMap,normalMap]){
  tex.wrapS=THREE.RepeatWrapping;
  tex.wrapT=THREE.ClampToEdgeWrapping;
  tex.anisotropy=8;
  tex.colorSpace=THREE.NoColorSpace;
 }
 colorMap.wrapS=THREE.RepeatWrapping;
 colorMap.wrapT=THREE.ClampToEdgeWrapping;
 colorMap.anisotropy=8;
 colorMap.colorSpace=THREE.SRGBColorSpace;
 return {bumpMap, normalMap, colorMap};
}

function makeRubberFootGeometry(){
 // 10×10 mm square adhesive rubber bumper with soft beveled crown (~2.7 mm tall),
 // matching common self-adhesive cabinet/device feet.
 const half=5, r=1.25;
 const shape=new THREE.Shape();
 shape.moveTo(-half+r,-half);
 shape.lineTo(half-r,-half);
 shape.quadraticCurveTo(half,-half,half,-half+r);
 shape.lineTo(half,half-r);
 shape.quadraticCurveTo(half,half,half-r,half);
 shape.lineTo(-half+r,half);
 shape.quadraticCurveTo(-half,half,-half,half-r);
 shape.lineTo(-half,-half+r);
 shape.quadraticCurveTo(-half,-half,-half+r,-half);
 const geo=new THREE.ExtrudeGeometry(shape,{
  depth:0.7,
  bevelEnabled:true,
  bevelThickness:2.15,
  bevelSize:1.55,
  bevelSegments:5,
  curveSegments:8,
 });
 // Extrude was +Z; rotate so the adhesive face sits at y=0 and the body hangs in −Y.
 geo.rotateX(Math.PI/2);
 // Reduce every dimension by 10% about the existing mounting centre.
 geo.scale(0.9,0.9,0.9);
 return geo;
}

function makeConcentricGrooveTexture(){
 const size=256;
 const canvas=document.createElement('canvas');
 canvas.width=size;canvas.height=size;
 const ctx=canvas.getContext('2d');
 const img=ctx.createImageData(size,size);
 const data=img.data;
 const half=size/2;
 for(let y=0;y<size;y++){
  for(let x=0;x<size;x++){
   const r=Math.hypot(x-half,y-half)/half;
   const groove=0.5+0.5*Math.sin(r*28*Math.PI*2);
   const val=Math.round(80+155*groove);
   const idx=(y*size+x)*4;
   data[idx]=data[idx+1]=data[idx+2]=val;
   data[idx+3]=255;
  }
 }
 ctx.putImageData(img,0,0);
 const tex=new THREE.CanvasTexture(canvas);
 tex.anisotropy=4;
 return tex;
}

export function makeTouchStudGeometry(plateThickness){
 // Satin black capacitive touch stud (Ø 9.5 mm cap, Ø 5.0 mm shaft through Ø 5.25 mm hole).
 // Local +Y points outward from outer face (y=0); inner face sits at y=-plateThickness (-3.2 mm).
 // Leaves a 0.48 mm ring seat (y = -t-0.48..-t) so the 5.2 mm crimp-ring solder lug clamps tightly
 // inside the touchbutton between the inner acrylic face and the lower backing flange.
 const t=plateThickness;
 const ringSeat=0.48;
 const topHeight=1.95*0.8; // 20% closer to the outer housing face (the cap base).
 const profile=[
  new THREE.Vector2(0.0, -t-ringSeat-1.65),
  new THREE.Vector2(4.05, -t-ringSeat-1.65),
  new THREE.Vector2(4.75, -t-ringSeat-1.10),
  new THREE.Vector2(4.75, -t-ringSeat),
  new THREE.Vector2(2.50, -t-ringSeat),
  new THREE.Vector2(2.50, 0.0),
  new THREE.Vector2(3.75, 0.0),
  new THREE.Vector2(4.75, 0.45),
  new THREE.Vector2(4.75, 0.95),
  new THREE.Vector2(3.30, topHeight),
  new THREE.Vector2(0.0, topHeight),
 ];
 // Separate profile segments preserve the hard junctions between the straight
 // conical bevel, cylindrical shoulder, and small planar top.
 const sections=profile.slice(1).map((point,i)=>new THREE.LatheGeometry([profile[i],point],48));
 const geometry=mergeGeometries(sections,false);
 geometry.normalizeNormals();
 sections.forEach(section=>section.dispose());
 return geometry;
}

function makeCrimpRingTerminalGeometry(){
 // 5.2 mm ID silver-plated copper solder lug / crimp-ring terminal (EMSea B0C745922M 5.2 mm variant):
 // Ø 9.0 mm OD ring, Ø 5.2 mm ID bore around the touchbutton M5 shaft, 0.45 mm thick plate,
 // and a radial solder flag extending along local +X to x = 11.2 mm with a Ø 1.4 mm wire eyelet at x = 9.2 mm.
 // Extruded along local +Y (y = 0..0.45 mm).
 const R=4.50, rIn=2.60, tabHalfW=1.40, tipCx=9.80, tipR=1.40, holeX=9.20, holeR=0.72, thick=0.45;
 const joinAng=Math.asin(tabHalfW/R);
 const shape=new THREE.Shape();
 shape.absarc(0, 0, R, joinAng, Math.PI*2-joinAng, false);
 shape.lineTo(tipCx, -tabHalfW);
 shape.absarc(tipCx, 0, tipR, -Math.PI/2, Math.PI/2, false);
 shape.lineTo(Math.cos(joinAng)*R, tabHalfW);
 shape.closePath();

 const bore=new THREE.Path();
 bore.absarc(0, 0, rIn, 0, Math.PI*2, true);
 shape.holes.push(bore);

 const eyelet=new THREE.Path();
 eyelet.absarc(holeX, 0, holeR, 0, Math.PI*2, true);
 shape.holes.push(eyelet);

 const geo=new THREE.ExtrudeGeometry(shape, {
  depth:thick,
  bevelEnabled:true,
  bevelThickness:0.04,
  bevelSize:0.04,
  bevelSegments:1,
  curveSegments:28,
 });
 geo.rotateX(-Math.PI/2);
 geo.translate(0, 0.04, 0);
 return geo;
}

export function makeHexNutGeometry(acrossFlats, thickness, boreRadius, bevel=0.28){
 // 6-sided chamfered hex nut extruded along local +Y (resting at y=0..thickness)
 const R=(acrossFlats/2)/Math.cos(Math.PI/6);
 const hex=new THREE.Shape();
 for(let i=0;i<6;i++){
  const a=i*Math.PI/3+Math.PI/6;
  const x=Math.cos(a)*R,y=Math.sin(a)*R;
  if(i===0)hex.moveTo(x,y);else hex.lineTo(x,y);
 }
 hex.closePath();
 const hole=new THREE.Path();
 hole.absarc(0, 0, boreRadius, 0, Math.PI*2, true);
 hex.holes.push(hole);
 const bodyDepth=Math.max(0.2, thickness-bevel*2);
 const geo=new THREE.ExtrudeGeometry(hex, {
  depth:bodyDepth,
  bevelEnabled:true,
  bevelThickness:bevel,
  bevelSize:bevel*0.85,
  bevelSegments:2,
  curveSegments:24,
 });
 geo.rotateX(-Math.PI/2);
 geo.translate(0, bevel, 0);
 return geo;
}

function makeAudioJackEndCap(materials, rotateNut=false){
 // 6.35 mm (1/4") Neutrik panel end-cap mounted on outside of housing wall (local +Y outward, y=0 at outer wall):
 // Matte black stepped/beveled shoulder collar + satin metal hex nut (11.0 mm AF) + sleeve lip + dark 6.35 mm bore.
 const cap=new THREE.Group();

 // Stepped & beveled matte black shoulder collar (Ø 16.2 mm base -> Ø 12.4 mm nut seat, y = 0..2.0 mm)
 const washerProfile=[
  new THREE.Vector2(4.00, 0.0),
  new THREE.Vector2(8.10, 0.0),
  new THREE.Vector2(8.10, 0.55),
  new THREE.Vector2(7.70, 0.78),
  new THREE.Vector2(7.70, 1.05),
  new THREE.Vector2(6.20, 2.00),
  new THREE.Vector2(4.00, 2.00),
 ];
 cap.add(new THREE.Mesh(new THREE.LatheGeometry(washerProfile, 40), materials.blackCollar));

 // Satin metal hex nut: same 11.0 mm flats, 20% thinner (1.90 -> 1.52 mm).
 const nut=new THREE.Mesh(materials.jack635NutGeo, materials.endCapMetal);
 nut.scale.y=0.8;
 nut.position.y=1.95;
 if(rotateNut)nut.rotation.y=Math.PI/2;
 cap.add(nut);

 // Sleeve lip follows the thinner nut (outer tip 3.86 -> 3.48 mm).
 // Extends through the 3.2 mm housing wall to meet the Neutrik jack nose cleanly even with housing hidden.
 const sleeveProfile=[
  new THREE.Vector2(3.25, -3.80),
  new THREE.Vector2(3.95, -3.80),
  new THREE.Vector2(3.95, 3.68-0.38),
  new THREE.Vector2(3.75, 3.86-0.38),
  new THREE.Vector2(3.38, 3.86-0.38),
  new THREE.Vector2(3.25, 3.65-0.38),
  new THREE.Vector2(3.25, -3.80),
 ];
 cap.add(new THREE.Mesh(new THREE.LatheGeometry(sleeveProfile, 36), materials.endCapMetal));

 // Deep matte-black recessed 6.35 mm TRS bore
 const boreGeo=new THREE.CylinderGeometry(3.22, 3.22, 7.5, 28);
 boreGeo.translate(0, 0.0, 0);
 cap.add(new THREE.Mesh(boreGeo, materials.darkBore));

 return cap;
}

export function makePJ392A(plateThickness, materials){
 // PJ-392A 3.5 mm stereo 3-pin panel-mount audio jack (exact drawing: Ø 10.2 mm head x 3.3 mm outside,
 // 12.7 mm inner body -> 16 mm plastic body, M8x0.75 thread Ø 7.8 mm, 9.5 mm AF x 2.0 mm chrome nut inside,
 // Ø 7.0 mm rear barrel + 3 solder lugs -> 21 mm total length).
 // Local +Y points outward from outer acrylic wall (y=0); inner face sits at y=-plateThickness (-3.2 mm).
 const jack=new THREE.Group();
 const t=plateThickness;

 // Exterior wider black cylindrical head (Ø 10.2 mm, y = 0..+3.3 mm) + threaded neck (Ø 7.8 mm) + rear body (Ø 7.0 mm, y = 0..-12.7 mm)
 const bodyProfile=[
  new THREE.Vector2(0.0,  -12.70),
  new THREE.Vector2(3.40, -12.70),
  new THREE.Vector2(3.50, -12.40),
  new THREE.Vector2(3.50, -5.80),
  new THREE.Vector2(3.90, -5.50), // M8x0.75 threaded section (Ø 7.8 mm)
  new THREE.Vector2(3.90,  0.00),
  new THREE.Vector2(5.10,  0.00), // Wider Ø 10.2 mm front flange flush against outer wall
  new THREE.Vector2(5.10,  2.95),
  new THREE.Vector2(4.75,  3.30),
  new THREE.Vector2(3.00,  3.30),
  new THREE.Vector2(3.00,  2.80),
  new THREE.Vector2(1.80,  2.80),
  new THREE.Vector2(1.80,  0.00),
 ];
 jack.add(new THREE.Mesh(new THREE.LatheGeometry(bodyProfile, 36), materials.nylonBlack));

 // Front brass/gold 3.5 mm socket bushing ring (Ø 6.0 mm OD, Ø 3.6 mm ID) flush in the outer black head
 const brassRingProfile=[
  new THREE.Vector2(1.80, 2.75),
  new THREE.Vector2(3.00, 2.75),
  new THREE.Vector2(3.00, 3.32),
  new THREE.Vector2(1.92, 3.32),
  new THREE.Vector2(1.80, 3.18),
  new THREE.Vector2(1.80, 2.75),
 ];
 jack.add(new THREE.Mesh(new THREE.LatheGeometry(brassRingProfile, 32), materials.brass));

 // Deep dark recessed 3.5 mm bore
 const boreGeo=new THREE.CylinderGeometry(1.78, 1.78, 12.0, 24);
 boreGeo.translate(0, -2.9, 0);
 jack.add(new THREE.Mesh(boreGeo, materials.darkBore));

 // Interior chrome M8x0.75 hex nut (9.5 mm AF, 2.0 mm thick) screwed tight against the inner wall (y = -t-2.0..-t)
 const nut=new THREE.Mesh(materials.pjNutGeo, materials.chrome);
 nut.position.y=-t-2.0;
 jack.add(nut);

 // 3x silver-tin solder lugs (Sleeve / Ring / Tip) extending from rear of body to y = -17.2 mm (~20.5-21 mm overall)
 const lugLayout=[
  {x:0.0,   z:2.20,  len:4.5, rotY:0},          // Sleeve / long center lug (21 mm total)
  {x:-2.25, z:-1.10, len:3.3, rotY:Math.PI/2},  // Ring
  {x:2.25,  z:-1.10, len:3.3, rotY:Math.PI/2},  // Tip
 ];
 for(const l of lugLayout){
  const lug=new THREE.Mesh(new THREE.BoxGeometry(2.1, l.len, 0.42), materials.solderTin);
  lug.position.set(l.x, -12.7-l.len/2, l.z);
  lug.rotation.y=l.rotY;
  jack.add(lug);
 }

 return jack;
}

export function makeEncoderKnob(colorHex, materials){
 // DuPPa FT-XZN-C-01 illuminated aluminum knob:
 // Ø 22.20 mm OD, 15.00 mm tall, Ø 21.70 mm x 2.0 mm bottom skirt, C1.10 top chamfer -> Ø 20.00 mm top,
 // slightly translucent top LED diffuser ring (r=8.15..9.82 mm) + spun black center cap (Ø 16.3 mm).
 const knob=new THREE.Group();

 // Smooth bottom skirt with an Ø15 mm underside counterbore around the
 // bushing and hex nut, allowing 0.5 mm push travel. It narrows to the Ø6.2 mm shaft bore above it.
 const skirtProfile=[
  new THREE.Vector2(3.10, 2.05),
  new THREE.Vector2(7.50, 2.05),
  new THREE.Vector2(7.50, 0.0),
  new THREE.Vector2(10.85, 0.0),
  new THREE.Vector2(10.85, 2.05),
  new THREE.Vector2(11.10, 2.15),
 ];
 knob.add(new THREE.Mesh(new THREE.LatheGeometry(skirtProfile, 48), materials.anodized));

 // Diamond-knurled barrel (Ø 22.20 mm, y = 2.0..13.9 mm)
 const barrelGeo=new THREE.CylinderGeometry(11.10, 11.10, 11.90, 64, 1, true);
 barrelGeo.translate(0, 2.0+11.90/2, 0);
 knob.add(new THREE.Mesh(barrelGeo, materials.knurled));

 // Top C1.10 chamfer collar (Ø 22.20 -> Ø 20.00 mm, y = 13.9..15.0 mm)
 const chamferProfile=[
  new THREE.Vector2(11.10, 13.90),
  new THREE.Vector2(10.00, 15.00),
  new THREE.Vector2(9.80, 15.00),
  new THREE.Vector2(9.80, 14.82),
 ];
 knob.add(new THREE.Mesh(new THREE.LatheGeometry(chamferProfile, 48), materials.anodized));

 // Opaque inner walls, floor and LED backing close the hollow barrel. The
 // translucent diffuser must reveal black material, never the scene behind it.
 const linerMaterial=materials.anodized.clone();
 linerMaterial.side=THREE.DoubleSide;
 linerMaterial.transparent=false;
 linerMaterial.opacity=1;
 linerMaterial.depthWrite=true;
 const linerProfile=[
  new THREE.Vector2(3.10,2.05),
  new THREE.Vector2(10.95,2.05),
  new THREE.Vector2(10.95,14.53),
  new THREE.Vector2(3.10,14.53),
  new THREE.Vector2(3.10,2.05),
 ];
 const liner=new THREE.Mesh(new THREE.LatheGeometry(linerProfile,64),linerMaterial);
 liner.name='Opaque knob interior and diffuser backing';
 knob.add(liner);

 // Frosted RGB diffuser ring — tinted by the encoder LED color (not washed-out white/gray)
 const ringColor=new THREE.Color(colorHex);
 const ringMat=new THREE.MeshPhysicalMaterial({
  color:new THREE.Color(0x2a2e34).lerp(ringColor, 0.72),
  emissive:ringColor.clone().multiplyScalar(0.85),
  emissiveIntensity:.55,
  roughness:.42,
  metalness:0,
  clearcoat:.18,
  clearcoatRoughness:.55,
  transparent:true,
  depthWrite:false,
  opacity:.78,
  side:THREE.DoubleSide,
 });
 const ringProfile=[
  new THREE.Vector2(9.82, 14.55),
  new THREE.Vector2(9.82, 15.01),
  new THREE.Vector2(8.15, 15.01),
  new THREE.Vector2(8.15, 14.55),
 ];
 const ringMesh=new THREE.Mesh(new THREE.LatheGeometry(ringProfile, 48), ringMat);
 ringMesh.renderOrder=7;
 knob.add(ringMesh);
 knob.userData.updatePlaybackLight=createEncoderPlaybackLight(ringMat);

 // Center spun-aluminum black top cap with concentric grooves (Ø 16.30 mm, y = 14.98 mm)
 const capGeo=new THREE.CylinderGeometry(8.15, 8.15, 0.35, 48);
 capGeo.translate(0, 14.84, 0);
 knob.add(new THREE.Mesh(capGeo, [materials.anodized, materials.spunTop, materials.anodized]));

 return knob;
}

function makePerforatedMatrixTexture(cols, rows, boardW, boardD, pitch){
 // 2048x1024 RGBA texture matching the real perforated black 32x16 2020-LED FPC mesh:
 // dark matte black solder mask, subtle copper traces & tin solder lands, and real round
 // transparent cutouts between LEDs so the LiPo battery, Moosgummi and J9 wire show through.
 const cw=2048,ch=1024;
 const canvas=document.createElement('canvas');
 canvas.width=cw;canvas.height=ch;
 const ctx=canvas.getContext('2d');
 const sx=cw/boardW,sz=ch/boardD;

 // Matte black flexible PCB base
 ctx.fillStyle='#14171b';
 ctx.fillRect(0,0,cw,ch);

 // Subtle horizontal & vertical copper-under-mask bus rails along LED rows/columns
 const x0=(boardW-(cols-1)*pitch)/2;
 const z0=(boardD-(rows-1)*pitch)/2;
 ctx.strokeStyle='#242a31';
 ctx.lineWidth=Math.max(2, 0.55*sx);
 for(let r=0;r<rows;r++){
  const py=(z0+r*pitch)*sz;
  ctx.beginPath();ctx.moveTo(0,py);ctx.lineTo(cw,py);ctx.stroke();
 }
 for(let c=0;c<cols;c++){
  const px=(x0+c*pitch)*sx;
  ctx.beginPath();ctx.moveTo(px,0);ctx.lineTo(px,ch);ctx.stroke();
 }

 // Tin-silver solder pads flanking each 2020 LED footprint
 ctx.fillStyle='#8d959e';
 const padW=0.55*sx,padH=0.55*sz,padOffX=1.18*sx,padOffZ=0.58*sz;
 for(let r=0;r<rows;r++){
  const py=(z0+r*pitch)*sz;
  for(let c=0;c<cols;c++){
   const px=(x0+c*pitch)*sx;
   ctx.fillRect(px-padOffX-padW/2, py-padOffZ-padH/2, padW, padH);
   ctx.fillRect(px-padOffX-padW/2, py+padOffZ-padH/2, padW, padH);
   ctx.fillRect(px+padOffX-padW/2, py-padOffZ-padH/2, padW, padH);
   ctx.fillRect(px+padOffX-padW/2, py+padOffZ-padH/2, padW, padH);
  }
 }

 // Gold +5V / GND test pads along top and bottom borders (as on the Maxtronics 16x32 FPC)
 ctx.fillStyle='#b9964c';
 for(const fx of [0.16, 0.50, 0.84]){
  ctx.fillRect(fx*cw-14, 4, 28, 8);
  ctx.fillRect(fx*cw-14, ch-12, 28, 8);
 }

 // Punch real circular mesh perforations in the open cells between LEDs (Ø 3.25 mm)
 ctx.globalCompositeOperation='destination-out';
 ctx.fillStyle='#000000';
 const holeRx=1.62*sx,holeRz=1.62*sz;
 for(let r=0;r<rows-1;r++){
  const py=(z0+(r+0.5)*pitch)*sz;
  for(let c=0;c<cols-1;c++){
   const px=(x0+(c+0.5)*pitch)*sx;
   ctx.beginPath();
   ctx.ellipse(px, py, holeRx, holeRz, 0, 0, Math.PI*2);
   ctx.fill();
  }
 }
 ctx.globalCompositeOperation='source-over';

 const tex=new THREE.CanvasTexture(canvas);
 tex.colorSpace=THREE.SRGBColorSpace;
 tex.anisotropy=8;
 return tex;
}

function makeWireCurve(points, radius, color, segments=44){
 const curve=new THREE.CatmullRomCurve3(points);
 const geo=new THREE.TubeGeometry(curve, segments, radius, 8, false);
 const mat=new THREE.MeshStandardMaterial({color, roughness:.62, metalness:.05});
 const wire=new THREE.Mesh(geo, mat);wire.userData.assemblyWire=true;wire.userData.attachmentRef=points.at(-1).attachmentRef;wire.userData.attachmentEnd='end';wire.userData.harnessRef=points.at(-1).harnessRef;return wire;
}

export function makeJstPlug(pins, position, rotationY=0){
 // Molded off-white JST-PH mating plug seated over carrier pin header
 const w=pins*2.0+1.8,h=4.6,d=4.4;
 const mat=new THREE.MeshStandardMaterial({color:0xe3e1da, roughness:.68, metalness:0});
 const mesh=new THREE.Mesh(new THREE.BoxGeometry(w, h, d), mat);
 mesh.position.copy(position);
 mesh.rotation.y=rotationY;
 return mesh;
}

function makeMoosgummiLayer(origin){
 // Closed-cell charcoal EVA craft foam ("Moosgummi") spacer resting on 32_16_1 (Y = -2.325..+2.175 mm, 4.5 mm thick)
 // beneath the LED matrix, with generous tolerant clearances:
 //  - ~1.0 mm wall inset inside the 31.2..190.8 x -63.24..+17.76 compartment
 //  - ~5.5 mm left/right and ~5.0 mm front tolerance around the LP503759 battery (130.5..167.5 x -42.5..+16.5)
 //  - open rear pocket toward J16 for the battery leads + ~1.15 mm air space below matrix for the J9 cable
 const xMin=32.4,xMax=189.6,zMin=-62.0,zMax=15.6;
 const cutXMin=124.8,cutXMax=173.2,cutZMin=-48.0;
 const r=2.5,thickness=4.5,yBot=-2.325;

 // Build 2D footprint in (x, -z) plane so rotateX(-PI/2) maps (shapeX, shapeY, extrudeZ) -> (x, +y, -shapeY = z)
 const s=new THREE.Shape();
 s.moveTo(xMin, -zMin);
 s.lineTo(xMax, -zMin);
 s.lineTo(xMax, -zMax);
 s.lineTo(cutXMax, -zMax);
 s.lineTo(cutXMax, -(cutZMin+r));
 s.quadraticCurveTo(cutXMax, -cutZMin, cutXMax-r, -cutZMin);
 s.lineTo(cutXMin+r, -cutZMin);
 s.quadraticCurveTo(cutXMin, -cutZMin, cutXMin, -(cutZMin+r));
 s.lineTo(cutXMin, -zMax);
 s.lineTo(xMin, -zMax);
 s.closePath();

 const geo=new THREE.ExtrudeGeometry(s, {
  depth:thickness,
  bevelEnabled:true,
  bevelThickness:.25,
  bevelSize:.25,
  bevelSegments:2,
  curveSegments:8,
 });
 geo.rotateX(-Math.PI/2);

 const {colorTex, bumpTex}=makeMoosgummiTextures();
 const mat=new THREE.MeshStandardMaterial({
  map:colorTex,
  bumpMap:bumpTex,
  bumpScale:.32,
  roughness:.94,
  metalness:0,
 });
 const mesh=new THREE.Mesh(geo, mat);
 mesh.name='FOAM1';
 mesh.position.set(-origin.x, yBot-origin.y+0.25, -origin.z);
 return {mesh, cx:(xMin+xMax)/2, cz:(zMin+zMax)/2, yTop:yBot+thickness};
}

export function makeLedMatrix(origin){
 // 32x16 perforated black flexible WS2812B-2020 LED matrix (159.2 x 79.6 mm, 4.95 mm pitch)
 // Seated inside the front acrylic compartment (X=31.2..190.8, Z=-63.24..+17.76, Y=-2.325..+5.175)
 // directly under the 32_16_2 cover and above the Moosgummi spacer + LP503759 LiPo battery.
 const cols=32,rows=16,pitch=4.95;
 const boardW=159.2,boardD=79.6,boardT=0.46;
 const cx=111.0,cz=-23.2,yBot=3.35,yTop=yBot+boardT;

 const root=new THREE.Group();
 root.name='MATRIX';

 const body=new THREE.Group();
 body.name='MATRIX_BODY';
 body.position.set(cx-origin.x, yBot-origin.y, cz-origin.z);
 root.add(body);

 // Perforated black FPC top & bottom faces (alphaTest=0.5 renders in opaque pass with crisp holes)
 const fpcTex=makePerforatedMatrixTexture(cols, rows, boardW, boardD, pitch);
 const fpcMat=new THREE.MeshStandardMaterial({
  map:fpcTex,
  alphaTest:.5,
  roughness:.58,
  metalness:.14,
  side:THREE.DoubleSide,
 });
 const planeGeo=new THREE.PlaneGeometry(boardW, boardD);
 planeGeo.rotateX(-Math.PI/2);
 const topFpc=new THREE.Mesh(planeGeo, fpcMat);
 topFpc.position.y=boardT;
 body.add(topFpc);
 const botFpc=new THREE.Mesh(planeGeo, fpcMat);
 botFpc.position.y=0;
 body.add(botFpc);

 // Solid black FPC outer edge rim strips (0.46 mm tall)
 const rimMat=new THREE.MeshStandardMaterial({color:0x14171b, roughness:.62, metalness:.1});
 const rimFrontBack=new THREE.BoxGeometry(boardW, boardT, 0.8);
 const rimFront=new THREE.Mesh(rimFrontBack, rimMat);
 rimFront.position.set(0, boardT/2, -boardD/2+0.4);
 body.add(rimFront);
 const rimBack=new THREE.Mesh(rimFrontBack, rimMat);
 rimBack.position.set(0, boardT/2, boardD/2-0.4);
 body.add(rimBack);
 const rimLeftRight=new THREE.BoxGeometry(0.8, boardT, boardD-1.6);
 const rimLeft=new THREE.Mesh(rimLeftRight, rimMat);
 rimLeft.position.set(-boardW/2+0.4, boardT/2, 0);
 body.add(rimLeft);
 const rimRight=new THREE.Mesh(rimLeftRight, rimMat);
 rimRight.position.set(boardW/2-0.4, boardT/2, 0);
 body.add(rimRight);

 // 512x WS2812B-2020 SMD LED beads (white ceramic package + emissive silicon die)
 const count=cols*rows;
 const pkgGeo=new THREE.BoxGeometry(1.92, 0.72, 1.92);
 const pkgMat=new THREE.MeshStandardMaterial({color:0xe5e8ec, roughness:.38, metalness:.06});
 const pkgInst=new THREE.InstancedMesh(pkgGeo, pkgMat, count);
 const dieGeo=new THREE.BoxGeometry(1.16, 0.22, 1.16);
 // Preserve radiance above display white for exposed dies and the lens halo.
 const dieMat=new THREE.MeshBasicMaterial({color:new THREE.Color(6,6,6),toneMapped:false});
 const dieInst=new THREE.InstancedMesh(dieGeo, dieMat, count);
 dieInst.instanceColor=new THREE.InstancedBufferAttribute(new Float32Array(count*3),3);

 const dummy=new THREE.Object3D();
 const startX=-(cols-1)*pitch/2;
 const startZ=-(rows-1)*pitch/2;
 let idx=0;
 for(let r=0;r<rows;r++){
  const lz=startZ+r*pitch;
  for(let c=0;c<cols;c++){
   const lx=startX+c*pitch;
   dummy.position.set(lx, boardT+0.36, lz);
   dummy.updateMatrix();
   pkgInst.setMatrixAt(idx, dummy.matrix);
   dummy.position.set(lx, boardT+0.74, lz);
   dummy.updateMatrix();
   dieInst.setMatrixAt(idx, dummy.matrix);
   idx++;
  }
 }
 pkgInst.instanceMatrix.needsUpdate=true;
 dieInst.instanceMatrix.needsUpdate=true;
 body.add(pkgInst);
 body.add(dieInst);

 // Firmware coords: x=1..32 left→right, y=1..16 bottom→top (r=0 → y=1 at −Z).
 // COL / COL_BASE match tools/sim scheme 0 — DRAW-mode row stripes + note colors.
 const COL=[
  [0,0,0],[255,0,0],[255,69,0],[255,255,0],[0,200,0],[0,255,255],[0,0,255],[255,0,255],
  [220,100,100],[0,0,0],[0,0,0],[120,120,120],[0,0,0],[0,255,70],[255,50,50],[40,40,40],
 ];
 const COL_BASE=[
  [0,0,0],[5,0,0],[18,4,0],[10,10,0],[0,4,0],[0,5,5],[0,0,4],[15,1,4],
  [22,12,16],[0,0,0],[0,0,0],[6,6,6],[0,0,0],[0,10,4],[18,4,4],
 ];
 // The same per-die radiance drives the exposed dies and light transmitted by the cover.
 const BASE_GAIN=2;
 const ledRGB=dieInst.instanceColor.array;
 const radiance=new Float32Array(count*4);
 const lightTexture=new THREE.DataTexture(radiance,cols,rows,THREE.RGBAFormat,THREE.FloatType);
 lightTexture.magFilter=THREE.NearestFilter;
 lightTexture.minFilter=THREE.NearestFilter;
 lightTexture.generateMipmaps=false;

 const setLed=(x,y,r,g,b)=>{
  if(x<1||x>cols||y<1||y>rows)return;
  // Firmware Y runs toward the control deck; X follows the physical left/right axis.
  // Share this mapping between the exposed dies and the light through the acrylic.
  const physicalPixel=(rows-y)*cols+(x-1);
  const i=physicalPixel*3;
  ledRGB[i]=Math.min(1,r/255);ledRGB[i+1]=Math.min(1,g/255);ledRGB[i+2]=Math.min(1,b/255);
  const pixel=physicalPixel*4;
  radiance[pixel]=ledRGB[i];radiance[pixel+1]=ledRGB[i+1];radiance[pixel+2]=ledRGB[i+2];
 };
 // A few notes on page 1 so DRAW mode looks alive (channel colors on their home rows)
 const DEMO_NOTES=[
  // kicks (ch1) on row 2
  [1,2,1],[9,2,1],[17,2,1],[25,2,1],
  // snares (ch2) on row 3
  [5,3,2],[13,3,2],[21,3,2],[29,3,2],
  // hats (ch3) on row 4 — leave (8,4) empty for the cursor
  [1,4,3],[3,4,3],[5,4,3],[7,4,3],[9,4,3],[11,4,3],[13,4,3],[15,4,3],
  [17,4,3],[19,4,3],[21,4,3],[23,4,3],[25,4,3],[27,4,3],[29,4,3],[31,4,3],
  // bass (ch8) accents
  [1,9,8],[9,9,8],[17,9,8],[25,9,8],
  // perc (ch4)
  [7,5,4],[15,5,4],[23,5,4],[31,5,4],
 ];
 const DEMO_BPM=100;
 const STEP_MS=60000/DEMO_BPM/4; // Sixteenth notes: 150 ms, 32 steps per loop.
 function paintDrawMode(now=0){
  const playhead=1+Math.floor(now/STEP_MS)%cols;
  // Row base stripes (y=1..15) + black page strip (y=16)
  for(let y=1;y<rows;y++){
   const base=COL_BASE[y-1]||[0,0,0];
   const r=base[0]*BASE_GAIN,g=base[1]*BASE_GAIN,b=base[2]*BASE_GAIN;
   for(let x=1;x<=cols;x++)setLed(x,y,r,g,b);
  }
  for(let x=1;x<=cols;x++)setLed(x,rows,0,0,0);
  // Monitor helper dots on y=1 every 4 steps
  for(let x=1;x<=cols-3;x+=4)setLed(x,1,50,50,50);
  // Page indicators on y=16: page 1 playing+edit (yellow-green), others empty dim red
  for(let p=1;p<=8;p++){
   if(p===1)setLed(p,rows,255,255,50);
   else setLed(p,rows,40,0,0);
  }
  // Moving DRAW playhead; active notes below override its dim red column.
  for(let y=1;y<rows;y++)setLed(playhead,y,10,0,0);
  // Demo notes turn white for the step in which they are playing.
  for(const [x,y,ch] of DEMO_NOTES){
   const c=x===playhead?[255,255,255]:(COL[ch]||[255,255,255]);
   setLed(x,y,c[0],c[1],c[2]);
  }
  // Blinking DRAW cursor at (8,4) — HSV pulse like firmware drawCursor on an empty cell
  const pulse=0.5+0.5*Math.sin(now*0.0225);
  const hue=(now*0.12)%360;
  const h=hue/60, hi=Math.floor(h), f=h-hi;
  const q=1-f;
  let cr,cg,cb;
  if(hi===0){cr=1;cg=f;cb=0;}
  else if(hi===1){cr=q;cg=1;cb=0;}
  else if(hi===2){cr=0;cg=1;cb=f;}
  else if(hi===3){cr=0;cg=q;cb=1;}
  else if(hi===4){cr=f;cg=0;cb=1;}
  else{cr=1;cg=0;cb=q;}
  const v=0.45+0.55*pulse;
  setLed(8,4,cr*255*v,cg*255*v,cb*255*v);
  dieInst.instanceColor.needsUpdate=true;
  lightTexture.needsUpdate=true;
 }
 paintDrawMode(0);

 // 3-wire JST-PH cable (yellow DIN, black GND, red +5V) from J9 diagonally across the top of the
 // Moosgummi layer (Y ~ 2.75 mm) under the perforated matrix to the top-left corner, matching open-hackable.jpg.
 const cableGroup=new THREE.Group();cableGroup.userData.assemblyHarness=true;
 cableGroup.name='MATRIX_CABLE';
 const p=(x,y,z)=>new THREE.Vector3(x-origin.x, y-origin.y, z-origin.z);
 cableGroup.add(makeJstPlug(3, p(80.4, 5.1, 30.0), 0));

 const wires=[
  {color:0xe5be28, x0:78.4, offX:-1.1, offY:0.0},  // Pin 1 DIN (yellow)
  {color:0x1b1d20, x0:80.4, offX:0.0,  offY:-0.1}, // Pin 2 GND (black)
  {color:0xd12c26, x0:82.4, offX:1.1,  offY:0.0},  // Pin 3 +5V (red)
 ];
 for(const w of wires){
  cableGroup.add(makeWireCurve([
   p(w.x0,          6.8,          30.0),
   p(w.x0+4.5,      5.5,          24.0),
   p(88.0+w.offX,   3.1+w.offY,   18.5),
   p(84.0+w.offX,   2.8+w.offY,   12.0),
   p(66.0+w.offX,   2.8+w.offY,  -14.0),
   p(48.0+w.offX,   2.8+w.offY,  -40.0),
   p(35.5+w.offX,   2.9+w.offY,  -59.5),
  ], 0.48, w.color));
 }
 cableGroup.traverse(mesh=>{if(mesh.userData.assemblyWire){mesh.userData.attachmentRef='MATRIX';mesh.userData.attachmentEnd='end';}});
 root.add(cableGroup);

 return {root, body, cable:cableGroup, cx, cz, yTop:yTop+0.77, updateLeds:paintDrawMode, lightTexture};
}

function makeBatteryPouchTexture(){
 const w=512,h=768;
 const canvas=document.createElement('canvas');
 canvas.width=w;canvas.height=h;
 const ctx=canvas.getContext('2d');

 // Brushed aluminum-laminate pouch gradient
 const grad=ctx.createLinearGradient(0,0,w,h);
 grad.addColorStop(0,'#d4dae2');
 grad.addColorStop(0.35,'#eef2f6');
 grad.addColorStop(0.68,'#cad1da');
 grad.addColorStop(1,'#dfe5ec');
 ctx.fillStyle=grad;
 ctx.fillRect(0,0,w,h);

 // Subtle fine foil brush streaks
 ctx.strokeStyle='rgba(255,255,255,0.08)';
 ctx.lineWidth=2;
 for(let y=0;y<h;y+=6){
  ctx.beginPath();ctx.moveTo(0,y);ctx.lineTo(w,y);ctx.stroke();
 }

 // Edge seam shadow borders
 ctx.strokeStyle='rgba(70,76,84,0.32)';
 ctx.lineWidth=14;
 ctx.strokeRect(7,7,w-14,h-14);

 // Printed laser cell markings (oriented like real EFASO LP503759 cell)
 ctx.save();
 ctx.translate(w/2, h/2);
 ctx.rotate(-Math.PI/2);
 ctx.fillStyle='rgba(40,45,52,0.72)';
 ctx.textAlign='center';
 ctx.font='600 34px ui-monospace, SFMono-Regular, Menlo, monospace';
 ctx.fillText('-  LP 503759  +', 0, -56);
 ctx.font='500 28px ui-monospace, SFMono-Regular, Menlo, monospace';
 ctx.fillText('3.7V   1500mAh   5.55Wh', 0, -8);
 ctx.font='400 22px ui-monospace, SFMono-Regular, Menlo, monospace';
 ctx.fillStyle='rgba(50,55,62,0.58)';
 ctx.fillText('EFASO · Li-Polymer · PCM', 0, 36);
 ctx.fillText('MAX CHARGE 4.2V', 0, 72);
 ctx.restore();

 const tex=new THREE.CanvasTexture(canvas);
 tex.colorSpace=THREE.SRGBColorSpace;
 tex.anisotropy=4;
 return tex;
}

function makeBattery(origin){
 // EFASO LP503759 3.7V 1500mAh (5.55Wh) LiPo pouch battery (Amazon B0DLGT7DD1):
 // Exact dimensions: 5.0 mm (H) x 37.0 mm (W in X) x 59.0 mm (L in Z), PCM + amber Kapton tape + JST-PH 2-pin.
 // Seated flat on 32_16_1 bottom plate (Y = -2.325..+2.675) inside the tolerant Moosgummi cutout
 // under the right half of the LED matrix (X = 130.5..167.5, Z = -42.5..+16.5), matching open-hackable.jpg.
 const w=37.0,h=5.0,l=59.0;
 const pcmL=5.2,cellL=l-pcmL,flangeW=1.4,cellW=w-flangeW*2;
 const cx=149.0,cz=-13.0,yBot=-2.325;

 const root=new THREE.Group();
 root.name='BAT1';

 const body=new THREE.Group();
 body.name='BAT1_BODY';
 body.position.set(cx-origin.x, yBot-origin.y, cz-origin.z);
 root.add(body);

 // Rounded pillowed silver foil cell body (34.2 x 5.0 x 53.8 mm)
 const pouchTex=makeBatteryPouchTexture();
 const foilSideMat=new THREE.MeshStandardMaterial({
  color:0xd8dfe8,
  metalness:.58,
  roughness:.26,
 });
 const foilTopMat=new THREE.MeshStandardMaterial({
  map:pouchTex,
  metalness:.50,
  roughness:.28,
 });

 // Rounded-corner cross-section extruded along Z for pillowed pouch sides
 const rx=1.8,ry=1.6,hw=cellW/2,hh=h/2;
 const cellShape=new THREE.Shape();
 cellShape.moveTo(-hw+rx, -hh);
 cellShape.lineTo(hw-rx, -hh);
 cellShape.quadraticCurveTo(hw, -hh, hw, -hh+ry);
 cellShape.lineTo(hw, hh-ry);
 cellShape.quadraticCurveTo(hw, hh, hw-rx, hh);
 cellShape.lineTo(-hw+rx, hh);
 cellShape.quadraticCurveTo(-hw, hh, -hw, hh-ry);
 cellShape.lineTo(-hw, -hh+ry);
 cellShape.quadraticCurveTo(-hw, -hh, -hw+rx, -hh);
 const cellGeo=new THREE.ExtrudeGeometry(cellShape, {
  depth:cellL,
  bevelEnabled:true,
  bevelThickness:.45,
  bevelSize:.45,
  bevelSegments:3,
  curveSegments:6,
 });
 cellGeo.translate(0, h/2, -l/2);
 body.add(new THREE.Mesh(cellGeo, foilSideMat));

 // Printed top & bottom label skins sitting flush on the flat faces of the pouch
 const topSkinGeo=new THREE.PlaneGeometry(cellW-2.0, cellL-1.0);
 topSkinGeo.rotateX(-Math.PI/2);
 const topSkin=new THREE.Mesh(topSkinGeo, foilTopMat);
 topSkin.position.set(0, h+0.03, -pcmL/2);
 body.add(topSkin);
 const botSkinGeo=new THREE.PlaneGeometry(cellW-2.0, cellL-1.0);
 botSkinGeo.rotateX(Math.PI/2);
 const botSkin=new THREE.Mesh(botSkinGeo, foilTopMat);
 botSkin.position.set(0, -0.03, -pcmL/2);
 body.add(botSkin);

 // Thin heat-sealed crimped aluminum foil side flanges (left & right)
 const flangeGeo=new THREE.BoxGeometry(flangeW, 0.36, cellL-1.0);
 const flangeMat=new THREE.MeshStandardMaterial({color:0xb8c0c9, metalness:.82, roughness:.28});
 const leftFlange=new THREE.Mesh(flangeGeo, flangeMat);
 leftFlange.position.set(-w/2+flangeW/2, h*0.42, -pcmL/2);
 body.add(leftFlange);
 const rightFlange=new THREE.Mesh(flangeGeo, flangeMat);
 rightFlange.position.set(w/2-flangeW/2, h*0.42, -pcmL/2);
 body.add(rightFlange);

 // PCM protection board + glossy amber Kapton polyimide tape along the +Z PCB-facing end
 const pcmCore=new THREE.Mesh(
  new THREE.BoxGeometry(cellW-1.2, h-1.2, pcmL-0.8),
  new THREE.MeshStandardMaterial({color:0x1b3324, roughness:.65, metalness:.15})
 );
 pcmCore.position.set(0, h/2, l/2-pcmL/2);
 body.add(pcmCore);

 const kaptonMat=new THREE.MeshPhysicalMaterial({
  color:0xe89614,
  emissive:0x734100,
  emissiveIntensity:.24,
  roughness:.18,
  metalness:.06,
  clearcoat:.75,
  clearcoatRoughness:.14,
  transparent:true,
  opacity:.88,
 });
 const kapton=new THREE.Mesh(new THREE.BoxGeometry(w-0.4, h-0.3, pcmL), kaptonMat);
 kapton.position.set(0, h/2, l/2-pcmL/2);
 kapton.renderOrder=3;
 body.add(kapton);

 // Red (+ VBAT -> J16 pin 2 at X=186.0) & Black (- GND -> J16 pin 1 at X=188.0) silicone leads + JST-PH 2-pin plug
 const cableGroup=new THREE.Group();cableGroup.userData.assemblyHarness=true;
 cableGroup.name='BAT1_CABLE';
 const p=(x,y,z)=>new THREE.Vector3(x-origin.x, y-origin.y, z-origin.z);
 cableGroup.add(makeJstPlug(2, p(187.0, 5.1, 28.5), 0));

 // Black GND lead -> J16 pin 1 (188.0, 28.5)
 cableGroup.add(makeWireCurve([
  p(162.5, 0.3, 16.5),
  p(171.0, 0.5, 19.2),
  p(181.5, 1.2, 20.5),
  p(187.8, 3.6, 23.2),
  p(188.0, 6.8, 28.5),
 ], 0.48, 0x1a1c1f));

 // Red VBAT lead -> J16 pin 2 (186.0, 28.5)
 cableGroup.add(makeWireCurve([
  p(165.0, 0.5, 16.5),
  p(173.0, 0.7, 18.0),
  p(180.5, 1.5, 20.8),
  p(185.6, 3.8, 24.0),
  p(186.0, 6.8, 28.5),
 ], 0.48, 0xd42c26));

 cableGroup.traverse(mesh=>{if(mesh.userData.assemblyWire){mesh.userData.attachmentRef='BAT1';mesh.userData.attachmentEnd='start';}});
 root.add(cableGroup);

 return {root, body, cable:cableGroup, cx, cz, yTop:yBot+h};
}

const TOUCH_SPECS=[
 {
  ref:'TOUCH4', wireRef:'TOUCH1', title:'Touch 4 · Audition', j13Pin:'1', net:'2_OUT2', gpio:'GPIO2',
  plate:'COMMON_1', side:'left', flagYaw:Math.PI,
  description:'Left capacitive touch stud on the top control deck (COMMON_1) with 5.2 mm silver-plated solder lug clamped inside, wired to J13 pin 1 (Teensy GPIO2). Auditions the selected voice; press together with Touch 5 during playback to queue a two-page performance fill.',
 },
 {
  ref:'TOUCH5', wireRef:'TOUCH2', title:'Touch 5 · FN (Multi-Use)', j13Pin:'3', net:'3_LRCLK2', gpio:'GPIO3',
  plate:'COMMON_1', side:'right', flagYaw:Math.PI,
  description:'Right capacitive touch stud on the top control deck (COMMON_1) with 5.2 mm silver-plated solder lug clamped inside, wired to J13 pin 3 (Teensy GPIO3). Multi-use FN modifier for pattern generation, subpatterns, reverse playback and AGEN motif switching; pairs with Touch 4 for fills.',
 },
 {
  ref:'TOUCH3', title:'Touch 3 · Record', j13Pin:'2', net:'4_BCLK2', gpio:'GPIO4',
  plate:'32_16_3', side:'any', flagYaw:Math.PI/2,
  description:'Bottom-right edge capacitive touch stud on the front rim wall (32_16_3) with 5.2 mm silver-plated solder lug clamped inside, wired to J13 pin 2 (Teensy GPIO4). Dedicated to live / fast sample recording on the grid and record mode in the sample browser.',
 },
 {
  ref:'TOUCH2', wireRef:'TOUCH4', title:'Touch 2 · Singlemode', j13Pin:'4', net:'6_OUT1D', gpio:'GPIO6',
  plate:'COMMON_2', side:'left', flagYaw:0.40,
  description:'Left capacitive touch stud on the angled bezel (COMMON_2) with 5.2 mm silver-plated solder lug clamped inside, wired to J13 pin 4 (Teensy GPIO6). Toggles DRAW / SINGLE mode; tap left-first with Touch 1 for the sample browser; hold at power-on for FULL / RAM reset.',
 },
 {
  ref:'TOUCH1', wireRef:'TOUCH5', title:'Touch 1 · Menu', j13Pin:'5', net:'39_MISO1_OUT1A', gpio:'GPIO39',
  plate:'COMMON_2', side:'right', flagYaw:Math.PI,
  description:'Right capacitive touch stud on the angled bezel (COMMON_2) with 5.2 mm silver-plated solder lug clamped inside, wired to J13 pin 5 (Teensy GPIO39). Opens or exits the menu; tap right-first with Touch 2 for filters; flips filter pages.',
 },
];

const ENCODER_ROLES=[
 'Encoder 1 ("Where" · row / voice selector)',
 'Encoder 2 ("Layer" · page, volume & mute)',
 'Encoder 3 ("Sound" · filter macro & play/pause transport)',
 'Encoder 4 ("When" · column / time & menu navigator)',
];

const PJ_CLOCK_SPECS=[
 {
  plate:'32_16_4', zTarget:38.16,
  title:'Sidechain out · 3.5 mm (SIDEC-5V)',
  headerRef:'J27', signalNet:'Net-(J27-Pin_1)',
  tipLabel:'Tip · J27 pin 1 (SIDEC-5V · GPIO28 via U16/R32)',
  sleeveLabel:'Sleeve · J27 pin 2 (GND)',
  description:'3.5 mm TS/TRS panel-mount jack (PJ-392A) beside the chain engraving on 32_16_4, wired with a 2-pin JST-PH harness to J27 (SIDEC-5V). Buffered 5 V voice-trigger output from Teensy GPIO28 through U16 (74AHCT1G125) and R32.',
  caution:'5 V digital trigger output (not an audio input). Tip = J27 pin 1, Sleeve = J27 pin 2 (GND).',
 },
 {
  plate:'32_16_4', zTarget:50.16,
  title:'Clock out · 3.5 mm (CLK-OUT 5V)',
  headerRef:'J25', signalNet:'Net-(J25-Pin_1)',
  tipLabel:'Tip · J25 pin 1 (CLK-OUT 5V · GPIO37 via U15/R28)',
  sleeveLabel:'Sleeve · J25 pin 2 (GND)',
  description:'3.5 mm TS/TRS panel-mount jack (PJ-392A) above the outgoing chevron engraving on 32_16_4, wired with a 2-pin JST-PH harness to J25 (CLK-OUT 5V). Buffered 5 V PPQN pulse output (1–32 PPQN) from Teensy GPIO37 through U15 (74AHCT1G125) and R28.',
  caution:'5 V analog clock pulse output. Tip = J25 pin 1, Sleeve = J25 pin 2 (GND).',
 },
 {
  plate:'32_16_4', zTarget:62.16,
  title:'Clock in · 3.5 mm (CLK-IN 3–5V)',
  headerRef:'J26', signalNet:'Net-(J26-Pin_1)',
  tipLabel:'Tip · J26 pin 1 (CLK-IN 3–5V · GPIO38 via R30/D2/U14)',
  sleeveLabel:'Sleeve · J26 pin 2 (GND)',
  description:'3.5 mm TS/TRS panel-mount jack (PJ-392A) above the incoming chevron engraving on 32_16_4, wired with a 2-pin JST-PH harness to J26 (CLK-IN 3–5V). Feeds R30, BAT54S clamp D2, Schmitt buffer U14, and Teensy GPIO38.',
  caution:'Accepts 3–5 V clock pulses only; do not feed raw bipolar Eurorack voltages directly. Tip = J26 pin 1, Sleeve = J26 pin 2 (GND).',
 },
];

function matchPjClockSpec(plateId, kicadZ){
 return PJ_CLOCK_SPECS.find(s=>s.plate===plateId&&Math.abs(kicadZ-s.zTarget)<1.5)||null;
}

function buildInternalWiring({origin, touchTerminals, pjTerminals, materials}){
 // Internal wire harnesses routed strictly inside the 32x16 acrylic housing cavity:
 //  - 5-wire JST-PH harness on J13 -> 5.2 mm crimp-ring lug flags on TOUCH1..TOUCH5
 //  - 3x 2-wire JST-PH harnesses on J25 (CLK-OUT), J26 (CLK-IN), J27 (SIDEC-5V) -> PJ4, PJ5, PJ3
 // Touch and jack harnesses are separate groups so each follows its own layer toggle.
 const touchWires=new THREE.Group();
 touchWires.name='Touch button wiring';touchWires.userData.assemblyHarness=true;
 const pjWires=new THREE.Group();
 pjWires.name='3.5 mm jack wiring';pjWires.userData.assemblyHarness=true;
 const p=(x,y,z)=>new THREE.Vector3(x-origin.x, y-origin.y, z-origin.z);
 const solderBeadGeo=new THREE.SphereGeometry(0.72, 10, 8);

 function addBead(group, worldPos,ref){
  const m=new THREE.Mesh(solderBeadGeo, materials.solderTin);
  m.position.copy(worldPos);m.userData.attachmentRef=ref;
  group.add(m);
 }

 // 1) 5-pin JST-PH plug on J13 (X = 74.5..82.5, Z = 38.0, angle = 0 deg)
 const j13Plug=makeJstPlug(5, p(78.5, 5.1, 38.0), 0);
 j13Plug.name='J13_PLUG';
 touchWires.add(j13Plug);

 // Solder bead directly on each touchbutton's 5.2 mm crimp-ring lug flag eyelet
 function touchFlagTerm(ref){
  const t=touchTerminals.get(ref);
  if(!t)return null;
  addBead(touchWires, t.flagEyelet,t.ref);
  t.wireEnd.attachmentRef=t.ref;t.wireEnd.harnessRef='J13';
  return t.wireEnd;
 }

 const rTouch=0.44;
 // J13 Pin 1 (74.5, 38.0) -> TOUCH1 flag (-X, COMMON_1 left)
 const t1=touchFlagTerm('TOUCH1');
 if(t1){
  touchWires.add(makeWireCurve([
   p(74.5, 7.2, 38.0),
   p(72.6, 12.0, 38.4),
   p(68.2, 17.5, 38.0),
   p(65.0, 20.6, 37.6),
   t1,
  ], rTouch, 0xe5b82e, 36));
 }

 // J13 Pin 2 (76.5, 38.0) -> TOUCH3 flag (+Y upward on 32_16_3 front-right)
 // Rises through GAP 1-2 (between ENC1 and ENC2) to Y=19.6 mm, clearing J7/J6 (Y<=17.25) and J17/J3 (Y<=14.08)
 // with >2 mm headroom below COMMON_1 (Y=22.28), then lands directly on TOUCH3's upward solder flag.
 const t3=touchFlagTerm('TOUCH3');
 if(t3){
  touchWires.add(makeWireCurve([
   p(76.5, 7.2, 38.0),
   p(76.0, 11.4, 41.2),
   p(74.2, 16.0, 46.5),
   p(74.2, 19.4, 58.5),
   p(75.5, 19.6, 72.5),
   p(86.0, 19.6, 76.5),
   p(120.0, 19.6, 79.5),
   p(158.0, 19.6, 84.0),
   p(178.5, 19.6, 90.5),
   p(183.4, 19.4, 94.6),
   t3,
  ], rTouch, 0xd43832, 76));
 }

 // J13 Pin 3 (78.5, 38.0) -> TOUCH2 flag (-X, COMMON_1 right)
 // Sweeps cleanly above Teensy U6 (Y<=12.9) and below COMMON_1 underside (Y=22.28).
 const t2=touchFlagTerm('TOUCH2');
 if(t2){
  touchWires.add(makeWireCurve([
   p(78.5, 7.2, 38.0),
   p(80.6, 13.8, 38.4),
   p(88.5, 17.6, 38.4),
   p(114.0, 18.2, 38.2),
   p(134.5, 19.0, 37.8),
   p(138.2, 20.6, 37.6),
   t2,
  ], rTouch, 0x2f7dd4, 52));
 }

 // J13 Pin 4 (80.5, 38.0) -> TOUCH4 flag (angled along COMMON_2 inner bezel, clearing J5 Z>=26.1)
 const t4=touchFlagTerm('TOUCH4');
 if(t4){
  touchWires.add(makeWireCurve([
   p(80.5, 7.2, 38.0),
   p(78.6, 11.2, 35.6),
   p(68.0, 11.4, 33.8),
   p(59.2, 11.2, 28.0),
   p(56.6, 10.6, 24.4),
   t4,
  ], rTouch, 0x2fa85e, 48));
 }

 // J13 Pin 5 (82.5, 38.0) -> TOUCH5 flag (-X, COMMON_2 angled bezel right)
 // Runs above Teensy U6 (Y<=12.9) and dips cleanly onto TOUCH5's solder flag.
 const t5=touchFlagTerm('TOUCH5');
 if(t5){
  touchWires.add(makeWireCurve([
   p(82.5, 7.2, 38.0),
   p(85.5, 14.4, 36.2),
   p(108.0, 15.8, 35.4),
   p(142.0, 15.8, 34.4),
   p(164.0, 15.2, 31.6),
   p(168.4, 14.0, 27.8),
   t5,
  ], rTouch, 0xe87a24, 56));
 }

 // 2) Clock & Sidechain 3.5 mm panel jacks (PJ3..PJ5 on 32_16_4) -> J27, J25, J26
 const rClk=0.45;
 const gndColor=0x1a1d21;

 // J25 CLK-OUT(5V) (2-pin JST-PH at X=149.20, Z=60.25/62.25, rotY=PI/2) -> PJ4 (32_16_4, Z=50.16, OUT chevron)
 const j25Plug=makeJstPlug(2, p(149.20, 5.1, 61.25), Math.PI/2);
 j25Plug.name='J25_PLUG';
 pjWires.add(j25Plug);
 const pjOut=pjTerminals.get('J25');
 if(pjOut){
  addBead(pjWires, pjOut.tip,pjOut.ref);addBead(pjWires, pjOut.sleeve,pjOut.ref);
  // Pin 1 signal (149.20, 60.25) -> PJ4 Tip lug
  pjWires.add(makeWireCurve([
   p(149.20, 7.2, 60.25),
   p(150.4, 11.8, 56.2),
   p(151.6, 15.6, 48.2),
   p(160.0, 16.2, 47.6),
   p(173.4, 15.8, 48.8),
   p(175.8, 15.7, 51.2),
   pjOut.tip,
  ], rClk, 0x269ad6, 44));
  // Pin 2 GND (149.20, 62.25) -> PJ4 Sleeve lug
  pjWires.add(makeWireCurve([
   p(149.20, 7.2, 62.25),
   p(151.2, 12.2, 58.0),
   p(152.2, 16.8, 49.4),
   p(160.5, 17.8, 48.6),
   p(173.2, 18.4, 49.2),
   p(175.4, 18.8, 49.8),
   pjOut.sleeve,
  ], rClk, gndColor, 44));
 }

 // J26 CLK-IN(3-5V) (2-pin JST-PH at X=149.20, Z=53.25/55.25, rotY=PI/2) -> PJ5 (32_16_4, Z=62.16, IN chevron)
 const j26Plug=makeJstPlug(2, p(149.20, 5.1, 54.25), Math.PI/2);
 j26Plug.name='J26_PLUG';
 pjWires.add(j26Plug);
 const pjIn=pjTerminals.get('J26');
 if(pjIn){
  addBead(pjWires, pjIn.tip,pjIn.ref);addBead(pjWires, pjIn.sleeve,pjIn.ref);
  // Pin 1 signal (149.20, 53.25) -> PJ5 Tip lug (passes left of J25 plug inside GAP 3-4, then south of ENC4 shaft)
  pjWires.add(makeWireCurve([
   p(149.20, 7.2, 53.25),
   p(145.6, 11.4, 55.6),
   p(145.4, 15.4, 62.5),
   p(148.5, 16.2, 67.6),
   p(160.5, 16.2, 68.0),
   p(174.2, 15.8, 66.8),
   p(176.2, 15.7, 65.2),
   pjIn.tip,
  ], rClk, 0xe5a825, 48));
  // Pin 2 GND (149.20, 55.25) -> PJ5 Sleeve lug
  pjWires.add(makeWireCurve([
   p(149.20, 7.2, 55.25),
   p(146.4, 12.0, 57.6),
   p(146.4, 16.4, 64.0),
   p(149.5, 17.6, 68.8),
   p(161.5, 18.0, 69.0),
   p(174.4, 18.4, 66.4),
   p(175.6, 18.8, 63.4),
   pjIn.sleeve,
  ], rClk, gndColor, 48));
 }

 // J27 SIDEC-5V (2-pin JST-PH at X=185.25/187.25, Z=68.15, rotY=0) -> PJ3 (32_16_4, Z=38.16, lightning bolt)
 // Runs north along the open right margin at Y=11.4 (above J15<=7.6 & S1<=9.6, below PJ5/PJ4 barrels>=13.3).
 const j27Plug=makeJstPlug(2, p(186.25, 5.1, 68.15), 0);
 j27Plug.name='J27_PLUG';
 pjWires.add(j27Plug);
 const pjSidec=pjTerminals.get('J27');
 if(pjSidec){
  addBead(pjWires, pjSidec.tip,pjSidec.ref);addBead(pjWires, pjSidec.sleeve,pjSidec.ref);
  // Pin 1 signal (185.25, 68.15) -> PJ3 Tip lug
  pjWires.add(makeWireCurve([
   p(185.25, 7.2, 68.15),
   p(183.0, 11.2, 64.5),
   p(182.6, 11.4, 54.5),
   p(182.6, 11.4, 44.5),
   p(181.0, 13.6, 41.4),
   pjSidec.tip,
  ], rClk, 0xd93832, 44));
  // Pin 2 GND (187.25, 68.15) -> PJ3 Sleeve lug
  pjWires.add(makeWireCurve([
   p(187.25, 7.2, 68.15),
   p(184.4, 11.2, 64.5),
   p(184.0, 11.4, 54.5),
   p(184.0, 11.4, 44.2),
   p(181.2, 16.4, 39.4),
   pjSidec.sleeve,
  ], rClk, gndColor, 44));
 }

 return {touchWires, pjWires};
}

function matchTouchSpec(plateId, worldX){
 return TOUCH_SPECS.find(s=>s.plate===plateId&&(s.side==='any'||(s.side==='left'?worldX<111:worldX>=111)));
}

function match635JackRef(plateId, worldX, worldZ){
 if(plateId==='32_16_5')return worldZ>60?'J1':'J5';
 if(plateId==='32_16_3')return worldX>153?'J6':'J7';
 return null;
}

export function makeHousingMaterials({matrixCenter,coverTop,emitterY}){
 // PLEXIGLAS® LED Black & White II 9H04 SC (3.2 mm cast PMMA):
 // Opaque satin faces occlude the internals. LED transmission is calculated
 // explicitly below, without blending rear geometry into the housing.
 const {normalTex:satinNormalTex, roughTex:satinRoughTex, colorTex:satinColorTex}=makeSatinFrostedTexture();
 const plexiMaterial=new THREE.MeshPhysicalMaterial({
  color:0x363b43,
  map:satinColorTex,
  roughness:.88,
  roughnessMap:satinRoughTex,
  normalMap:satinNormalTex,
  normalScale:new THREE.Vector2(.62,.62),
  metalness:0,
  ior:1.49,
  specularIntensity:.18,
  specularColor:new THREE.Color(0xdce2ea),
  clearcoat:0,
  envMapIntensity:.48,
  transparent:false,
  opacity:1,
  depthWrite:true,
  side:THREE.FrontSide,
 });
 // Keep dry sandpaper grain crisp even at full-board distance (prevents mipmaps from averaging noise to flat gray).
 plexiMaterial.onBeforeCompile=shader=>{
  shader.vertexShader='varying vec3 vPlexiWorldPos;\n'+shader.vertexShader;
  shader.vertexShader=shader.vertexShader.replace(
   '#include <project_vertex>',
   '#include <project_vertex>\nvPlexiWorldPos = (modelMatrix * vec4(transformed, 1.0)).xyz;'
  );
  shader.fragmentShader='varying vec3 vPlexiWorldPos;\n'+shader.fragmentShader;
  shader.fragmentShader=shader.fragmentShader.replace(
   '#include <color_fragment>',
   `#include <color_fragment>
   vec3 gFine = floor(vPlexiWorldPos * 4.2);
   vec3 gMed  = floor(vPlexiWorldPos * 1.6);
   float nFine = fract(sin(dot(gFine, vec3(12.9898, 78.233, 37.719))) * 43758.5453);
   float nMed  = fract(sin(dot(gMed,  vec3(39.346, 11.135, 83.155))) * 24634.6345);
   float pxSize = max(length(dFdx(vPlexiWorldPos)), length(dFdy(vPlexiWorldPos)));
   float visFine = 1.0 - smoothstep(0.28, 0.95, pxSize * 4.2);
   float visMed  = 1.0 - smoothstep(0.35, 1.25, pxSize * 1.6);
   float sand = (nFine - 0.5) * 0.14 * visFine + (nMed - 0.5) * 0.08 * visMed;
   diffuseColor.rgb *= (1.0 + sand);`
  );
 };
 plexiMaterial.customProgramCacheKey=()=>'plexi-9h04sc-sandpaper-v5';

 // Trace through the satin acrylic to the recessed LED plane. The bright centre
 // moves with the viewing angle; scattered light spreads within the cover.
 const matrixLightUniforms={
  matrixRadiance:{value:null},
  matrixLightEnabled:{value:0},
  matrixCenter:{value:matrixCenter},
  matrixCoverTop:{value:coverTop},
  matrixEmitterY:{value:emitterY},
 };
 const matrixCoverMaterial=plexiMaterial.clone();
 matrixCoverMaterial.onBeforeCompile=shader=>{
  plexiMaterial.onBeforeCompile(shader);
  Object.assign(shader.uniforms,matrixLightUniforms);
  shader.fragmentShader=`uniform sampler2D matrixRadiance;
   uniform float matrixLightEnabled;
   uniform vec2 matrixCenter;
   uniform float matrixCoverTop;
   uniform float matrixEmitterY;
   `+shader.fragmentShader;
  shader.fragmentShader=shader.fragmentShader.replace(
   '#include <emissivemap_fragment>',
   `#include <emissivemap_fragment>
   if(matrixLightEnabled>0.5 && vPlexiWorldPos.y>matrixCoverTop-0.01){
    vec3 surfaceToEye=normalize(cameraPosition-vPlexiWorldPos);
    vec3 intoAcrylic=refract(-surfaceToEye,vec3(0.0,1.0,0.0),1.0/1.49);
    float acrylicDepth=3.2;
    float airGap=max(0.0,matrixCoverTop-acrylicDepth-matrixEmitterY);
    vec2 rayShift=intoAcrylic.xz*acrylicDepth/max(0.2,-intoAcrylic.y)
     -surfaceToEye.xz*airGap/max(0.2,surfaceToEye.y);
    vec2 grid=(vPlexiWorldPos.xz+rayShift-matrixCenter)/4.95+vec2(15.5,7.5);
    vec2 gridDx=dFdx(grid*4.95),gridDy=dFdy(grid*4.95);
    float pixelSpread=(dot(gridDx,gridDx)+dot(gridDy,gridDy))/12.0;
    vec2 nearestDie=floor(grid+0.5);
    vec3 transmitted=vec3(0.0);
    for(int row=-1;row<=1;row++){
     for(int col=-1;col<=1;col++){
      vec2 die=nearestDie+vec2(float(col),float(row));
      if(die.x>=0.0 && die.x<32.0 && die.y>=0.0 && die.y<16.0){
       vec2 delta=(grid-die)*4.95;
       float distanceSquared=dot(delta,delta);
       vec3 radiance=texture2D(matrixRadiance,(die+0.5)/vec2(32.0,16.0)).rgb;
       // A hot die seen through the diffuser, surrounded by scattered coloured light.
       float core=0.85/(0.85+pixelSpread)*exp(-distanceSquared/(0.85+pixelSpread));
       float scatter=5.5/(5.5+pixelSpread)*exp(-distanceSquared/(5.5+pixelSpread));
       float energy=max(radiance.r,max(radiance.g,radiance.b));
       transmitted+=radiance*(core*2.6+scatter*0.22)
        +vec3(energy*energy)*core*0.08;
      }
     }
    }
    // The recessed emitters fade behind the diffuser at oblique viewing angles.
    float escape=pow(clamp(surfaceToEye.y,0.0,1.0),1.65);
    totalEmissiveRadiance+=transmitted*escape;
   }`
  );
 };
 matrixCoverMaterial.customProgramCacheKey=()=>'plexi-recessed-led-cover-v4';

 // Laser-cut 3.2 mm acrylic edges & hole walls are flame-polished by the laser beam:
 // solid dark charcoal with crisp specular edge sheen so the 3.2 mm plate thickness reads clearly.
 const plexiCutEdgeMaterial=new THREE.MeshPhysicalMaterial({
  color:0x22262e,
  roughness:.26,
  metalness:0,
  ior:1.49,
  specularIntensity:.65,
  specularColor:new THREE.Color(0xeef3fa),
  envMapIntensity:.95,
  transparent:false,
  opacity:1,
  depthWrite:true,
  side:THREE.FrontSide,
 });
 // Fine laser travel striations and a little uneven edge haze. Filter the
 // bands by pixel footprint so this finish cannot reintroduce shimmering.
 plexiCutEdgeMaterial.onBeforeCompile=shader=>{
  shader.vertexShader='varying vec3 vLaserCutLocal;\n'+shader.vertexShader;
  shader.vertexShader=shader.vertexShader.replace('#include <begin_vertex>',
   '#include <begin_vertex>\nvLaserCutLocal=position;');
  shader.fragmentShader='varying vec3 vLaserCutLocal;\n'+shader.fragmentShader;
  shader.fragmentShader=shader.fragmentShader.replace('#include <color_fragment>',
   `#include <color_fragment>
    float phase=(vLaserCutLocal.x*.71+vLaserCutLocal.y*.93)*85.0;
    float footprint=fwidth(phase);
    float striation=sin(phase)*exp(-footprint*footprint);
    float haze=sin(vLaserCutLocal.x*.19+vLaserCutLocal.y*.13+vLaserCutLocal.z*.7);
    diffuseColor.rgb*=1.0+1.1*(.065*striation+.045*haze);`);
 };
 plexiCutEdgeMaterial.customProgramCacheKey=()=>'laser-cut-satin-edge-v3';

 return {plexiMaterial,matrixCoverMaterial,matrixLightUniforms,plexiCutEdgeMaterial};
}

export function makeJackMaterials(){
 return {
  blackCollar:new THREE.MeshStandardMaterial({color:0x1c1f24, metalness:.12, roughness:.54}),
  nylonBlack:new THREE.MeshStandardMaterial({color:0x191b1f, metalness:.04, roughness:.68}),
  chrome:new THREE.MeshStandardMaterial({color:0xdde2e8, metalness:.92, roughness:.16, envMapIntensity:1.15}),
  endCapMetal:new THREE.MeshStandardMaterial({color:0xdde2e8, metalness:.92, roughness:.45, envMapIntensity:.75}),
  brass:new THREE.MeshStandardMaterial({color:0xd8b153, metalness:.88, roughness:.24, envMapIntensity:1.1}),
  solderTin:new THREE.MeshStandardMaterial({color:0xc9cfd6, metalness:.88, roughness:.24}),
  darkBore:new THREE.MeshStandardMaterial({color:0x060709, metalness:0, roughness:.95}),
  jack635NutGeo:makeHexNutGeometry(11.0, 1.9, 3.90, 0.22),
  pjNutGeo:makeHexNutGeometry(9.5, 2.0, 3.85, 0.20),
 };
}

export function addHousingAssembly({scene, housingData, origin, encoderCenters=[], byRef, objects, boxes, pickMeshes}){
 const group=new THREE.Group();
 group.name='Housing 32x16';
 scene.add(group);

 // Mount each toggleable sub-assembly at scene root so its checkbox works independently of the acrylic housing;
 // 6.35 mm jack end-caps belong permanently to the PCB assembly.
 const endCapsGroup=new THREE.Group();
 endCapsGroup.name='6.35mm jack end-caps';
 scene.add(endCapsGroup);

 const touchGroup=new THREE.Group();
 touchGroup.name='Touch 1-5 studs';
 scene.add(touchGroup);

 const knobsGroup=new THREE.Group();
 knobsGroup.name='Encoder knobs';
 const encoderPlaybackLights=[];
 scene.add(knobsGroup);

 const matrixGroup=new THREE.Group();
 matrixGroup.name='LED matrix 32x16';
 scene.add(matrixGroup);

 const foamGroup=new THREE.Group();
 foamGroup.name='Matrix isolation (Moosgummi)';
 scene.add(foamGroup);

 const batteryGroup=new THREE.Group();
 batteryGroup.name='LiPo battery';
 scene.add(batteryGroup);

 const pjGroup=new THREE.Group();
 pjGroup.name='PJ392A 3.5mm jacks';
 scene.add(pjGroup);

 const added=[];
 function register(ref, pickRoot, boxRoot=pickRoot){
  if(!objects||!boxes||!pickMeshes)return;
  objects.set(ref, pickRoot);
  pickRoot.updateWorldMatrix(true, true);
  boxRoot.updateWorldMatrix(true, true);
  boxes.set(ref, new THREE.Box3().setFromObject(boxRoot));
  pickRoot.traverse(mesh=>{if(mesh.isMesh){mesh.userData.ref=ref;pickMeshes.push(mesh);}});
 }

 const {plexiMaterial,matrixCoverMaterial,matrixLightUniforms,plexiCutEdgeMaterial}=makeHousingMaterials({
  matrixCenter:new THREE.Vector2(111-origin.x,-23.2-origin.z),coverTop:8.375-origin.y,emitterY:4.55-origin.y,
 });

 const edgeMaterial=new THREE.LineBasicMaterial({
  color:0x4a515d,
  transparent:true,
  opacity:.14,
  depthWrite:false,
 });

 // Matte pale engraving floors, physically recessed into the outer face.
 const engravingFillMaterial=new THREE.MeshStandardMaterial({
  color:0xdfe3e8,
  roughness:.92,
  metalness:0,
  envMapIntensity:.35,
  side:THREE.FrontSide,
  depthWrite:true,
 });
 const engravingBackMaterial=engravingFillMaterial.clone();
 engravingBackMaterial.side=THREE.BackSide;

 const touchStudMaterial=new THREE.MeshStandardMaterial({
  color:0x1b1e23,
  metalness:.68,
  roughness:.36,
 });
 const silverLugMaterial=new THREE.MeshStandardMaterial({
  color:0xe6ebf0,
  metalness:.94,
  roughness:.18,
  envMapIntensity:1.2,
 });
 const touchStudGeo=makeTouchStudGeometry(housingData.thickness);
 const crimpRingGeo=makeCrimpRingTerminalGeometry();

 const jackMaterials=makeJackMaterials();

 const depth=housingData.thickness;
 const basis=new THREE.Matrix4();
 const ux=new THREE.Vector3(),uy=new THREE.Vector3(),uz=new THREE.Vector3(),pos=new THREE.Vector3();
 const upAxis=new THREE.Vector3(0,1,0);

 let topDeckOuterY=25.475;
 const pjPlacements=[];
 const touchTerminals=new Map();
 const pjTerminals=new Map();

 for(const plate of housingData.plates){
  const holder=new THREE.Group();
  holder.name=plate.id;
  ux.set(...plate.ux);
  uy.set(...plate.uy);
  uz.set(...plate.uz);
  pos.set(plate.origin[0]-origin.x,plate.origin[1]-origin.y,plate.origin[2]-origin.z);
  basis.makeBasis(ux,uy,uz);
  basis.setPosition(pos);
  holder.matrixAutoUpdate=false;
  holder.matrix.copy(basis);

  if(plate.id==='COMMON_1')topDeckOuterY=plate.origin[1]+depth;

  const laserFinish=createLaserCutFinish(plate,depth);
  const laserShape=region=>makeShape(laserFinish.path(region.outer),region.holes.map(path=>laserFinish.path(path)));
  const shape=laserShape(plate);
  const engrShapes=plate.engravingPockets
   ?plate.engravingPockets.map(laserShape)
   :buildEngravingShapes(plate.engravings||[]);
  const isBack=plate.engraveW===0;
  const recess=engrShapes.length&&plate.surface?.length?(housingData.engravingDepth??0.2):0;
  const geometry=new THREE.ExtrudeGeometry(shape,{
   depth:depth-recess,
   bevelEnabled:false,
   curveSegments:1,
  });
  if(recess){
   if(isBack)geometry.translate(0,0,recess);
   removeOuterCap(geometry,isBack);
  }
  laserFinish.apply(geometry);
  // Group 0 = satin matte faces (SC), Group 1 = smoother laser-cut 3.2 mm acrylic edges
  const mesh=new THREE.Mesh(geometry,[plate.id==='32_16_2'?matrixCoverMaterial:plexiMaterial,plexiCutEdgeMaterial]);
  mesh.receiveShadow=true;
  mesh.castShadow=true;
  mesh.renderOrder=2; // after opaque PCB/internals, before outer engravings
  holder.add(mesh);

  if(recess){
   const skinGeometry=new THREE.ExtrudeGeometry(
    plate.surface.map(laserShape),
    {depth:recess,bevelEnabled:false,curveSegments:1}
   );
   if(!isBack)skinGeometry.translate(0,0,depth-recess);
   laserFinish.apply(skinGeometry);
   const skin=new THREE.Mesh(skinGeometry,[plexiMaterial,plexiCutEdgeMaterial]);
   skin.name=`${plate.id}_engraved_skin`;
   skin.receiveShadow=true;skin.castShadow=true;
   holder.add(skin);
  }

  const outlineGeometry=recess?new THREE.ExtrudeGeometry(shape,{depth,bevelEnabled:false,curveSegments:1}):geometry;
  if(recess)laserFinish.apply(outlineGeometry);
  const edges=new THREE.LineSegments(new THREE.EdgesGeometry(outlineGeometry,35),edgeMaterial);
  if(recess)outlineGeometry.dispose();
  edges.renderOrder=3;
  holder.add(edges);

  if(engrShapes.length){
   const w=recess?(isBack?recess:depth-recess):(plate.engraveW??depth)+(isBack?-0.04:0.04);
   const engrGeo=new THREE.ShapeGeometry(engrShapes, 8);
   engrGeo.translate(0, 0, w);
   laserFinish.apply(engrGeo);
   const engrMesh=new THREE.Mesh(engrGeo, isBack?engravingBackMaterial:engravingFillMaterial);
   engrMesh.receiveShadow=true;
   engrMesh.name=`${plate.id}_engraving_floor`;
   holder.add(engrMesh);
  }

  // Fit panel-mounted hardware into housing cutouts:
  //  - Ø 5.25 mm holes -> Touch 1-5 capacitive studs
  //  - Ø 12.00 mm holes -> 6.35 mm audio jack exterior end-caps (black beveled washer + chrome hex nut)
  //  - Ø 6.30 mm holes -> PJ392A 3.5 mm stereo 3-pin panel-mount jacks (4x, centered to hole)
  for(const hole of plate.holes){
   let minX=Infinity,maxX=-Infinity,minY=Infinity,maxY=-Infinity;
   for(const [hx,hy] of hole){
    if(hx<minX)minX=hx;if(hx>maxX)maxX=hx;
    if(hy<minY)minY=hy;if(hy>maxY)maxY=hy;
   }
   const hw=maxX-minX,hh=maxY-minY;
   const cu=(minX+maxX)/2,cv=(minY+maxY)/2;
   const outerW=plate.engraveW??depth;
   const localOuter=new THREE.Vector3(cu,cv,outerW);
   const worldOuter=localOuter.applyMatrix4(basis);
   const outwardNormal=uz.clone().multiplyScalar(outerW>0?1:-1).normalize();
   const kicadX=worldOuter.x+origin.x;
   const kicadY=worldOuter.y+origin.y;
   const kicadZ=worldOuter.z+origin.z;

   if(Math.abs(hw-5.25)<0.2&&Math.abs(hh-5.25)<0.2){
    const spec=matchTouchSpec(plate.id, kicadX);
    const ref=spec?spec.ref:`TOUCH_${plate.id}`;
    const studAssembly=new THREE.Group();
    studAssembly.name=ref;
    studAssembly.position.copy(worldOuter);
    studAssembly.quaternion.setFromUnitVectors(upAxis,outwardNormal);
    const studMesh=new THREE.Mesh(touchStudGeo,touchStudMaterial);
    studAssembly.add(studMesh);
    // 5.2 mm silver-plated copper crimp-ring solder lug seated inside the touchbutton,
    // clamped tightly against the lower-part flange (y = -depth-0.47..-depth-0.02)
    const flagYaw=spec?.flagYaw??0;
    const lugMesh=new THREE.Mesh(crimpRingGeo,silverLugMaterial);
    lugMesh.name=`${ref}_LUG`;
    lugMesh.position.y=-(depth+0.47);
    lugMesh.rotation.y=flagYaw;
    studAssembly.add(lugMesh);
    touchGroup.add(studAssembly);
    register(ref, studAssembly, studMesh);
    if(spec){
     // Compute exact world positions of the solder eyelet (r=9.2 mm on flag) & wire solder point
     const localEyelet=new THREE.Vector3(Math.cos(flagYaw)*9.2, -(depth+0.46), -Math.sin(flagYaw)*9.2);
     const flagEyelet=localEyelet.clone().applyQuaternion(studAssembly.quaternion).add(studAssembly.position);
     const localWireEnd=new THREE.Vector3(Math.cos(flagYaw)*9.2, -(depth+0.62), -Math.sin(flagYaw)*9.2);
     const wireEnd=localWireEnd.clone().applyQuaternion(studAssembly.quaternion).add(studAssembly.position);
     touchTerminals.set(spec.wireRef??spec.ref, {ref,worldOuter:worldOuter.clone(), outwardNormal:outwardNormal.clone(), flagEyelet, wireEnd});
     added.push({
      ref:spec.ref,
      title:spec.title,
      value:'Capacitive stud · Ø 9.5 mm + 5.2 mm solder lug',
      category:'Housing',
      housing:true,
      footprint:`Housing:Ø5.25mm_TouchStud (${plate.id})`,
      x:kicadX,
      z:kicadZ,
      height:kicadY,
      angle:0,
      side:'Housing',
      lcsc:'',
      datasheet:'',
      description:spec.description,
      caution:'Single-wire capacitive electrode (no power or GND). 5.2 mm silver-plated ring lug clamps inside the stud; wire solders to the lug flag and runs to J13.',
      pads:[{
       number:'1',
       net:spec.net,
       label:`J13 pin ${spec.j13Pin} · ${spec.gpio}`,
       x:flagEyelet.x+origin.x,
       z:flagEyelet.z+origin.z,
       height:flagEyelet.y+origin.y,
       size:[3,3],
       peers:[],
      }],
     });
    }
   }else if(Math.abs(hw-12.0)<0.2&&Math.abs(hh-12.0)<0.2){
    const jackRef=match635JackRef(plate.id, kicadX, kicadZ);
    const rotateNut=jackRef==='J6'||jackRef==='J7';
    const endCap=makeAudioJackEndCap(jackMaterials, rotateNut);
    endCap.name=jackRef?`${jackRef}_CAP`:`JACK635_CAP`;
    endCap.position.copy(worldOuter);
    endCap.quaternion.setFromUnitVectors(upAxis, outwardNormal);
    endCapsGroup.add(endCap);
    // Part of the PCB: clicking the exterior chrome nut/washer selects its 6.35 mm jack (J1/J5/J6/J7)
    // and extends the jack's selection bounding box to include the end-cap.
    if(jackRef&&pickMeshes){
     endCap.updateWorldMatrix(true, true);
     if(boxes?.has(jackRef))boxes.get(jackRef).union(new THREE.Box3().setFromObject(endCap));
     endCap.traverse(m=>{if(m.isMesh){m.userData.ref=jackRef;pickMeshes.push(m);}});
    }
   }else if(Math.abs(hw-6.30)<0.2&&Math.abs(hh-6.30)<0.2){
    pjPlacements.push({plateId:plate.id, worldOuter, outwardNormal, kicadX, kicadY, kicadZ});
   }
  }

  group.add(holder);
 }

 // Four rubber feet, 90% of their original size, at the same underside mounting centres.
 {
  const bottom=housingData.plates.find(p=>p.id==='32_16_1');
  if(bottom){
   const footMat=new THREE.MeshStandardMaterial({color:0x121214,roughness:.78,metalness:0,envMapIntensity:.55});
   const footGeo=makeRubberFootGeometry();
   const inset=10; // 1 cm from edge to near face of the 10 mm foot → center at 15 mm
   const center=inset+5;
   const uv=[[center,center],[bottom.width-center,center],[center,bottom.height-center],[bottom.width-center,bottom.height-center]];
   const bx=new THREE.Vector3(...bottom.ux), by=new THREE.Vector3(...bottom.uy);
   const bOrigin=new THREE.Vector3(...bottom.origin).sub(origin);
   for(const [u,v] of uv){
    const foot=new THREE.Mesh(footGeo,footMat);
    foot.position.copy(bOrigin).addScaledVector(bx,u).addScaledVector(by,v);
    // Seat adhesive face flush on the underside (local extrude z=0 / plate outer face at depth 0)
    foot.castShadow=true;
    foot.receiveShadow=true;
    group.add(foot);
   }
  }
 }

 // Fit 4x PJ392A 3.5 mm stereo 3-pin panel jacks centered on all Ø 6.30 mm housing holes (rotated 90° CW looking from outside)
 const pjCwRot=new THREE.Quaternion().setFromAxisAngle(upAxis, -Math.PI/2);
 pjPlacements.sort((a,b)=>a.plateId===b.plateId?(a.kicadZ-b.kicadZ||a.kicadX-b.kicadX):a.plateId.localeCompare(b.plateId));
 for(const pj of pjPlacements){
  const clkSpec=matchPjClockSpec(pj.plateId, pj.kicadZ);
  // Preserve connector identities after removing PJ1 and moving PJ2 over the SD slot.
  const ref=clkSpec?({J27:'PJ3',J25:'PJ4',J26:'PJ5'}[clkSpec.headerRef]):'PJ2';
  const jack=makePJ392A(depth, jackMaterials);
  jack.name=ref;
  jack.position.copy(pj.worldOuter);
  jack.quaternion.setFromUnitVectors(upAxis, pj.outwardNormal).multiply(pjCwRot);
  pjGroup.add(jack);
  register(ref, jack);
  let pads=[];
  if(clkSpec){
   // Compute exact world positions of Tip (local x=+2.25, y=-15.6, z=-1.10) & Sleeve (local x=0, y=-16.4, z=+2.20) solder lugs
   const tipWorld=new THREE.Vector3(2.25, -15.6, -1.10).applyQuaternion(jack.quaternion).add(jack.position);
   const sleeveWorld=new THREE.Vector3(0.0, -16.4, 2.20).applyQuaternion(jack.quaternion).add(jack.position);
   tipWorld.attachmentRef=ref;sleeveWorld.attachmentRef=ref;
   pjTerminals.set(clkSpec.headerRef, {ref, tip:tipWorld, sleeve:sleeveWorld});
   pads=[
    {number:'T', net:clkSpec.signalNet, label:clkSpec.tipLabel, x:tipWorld.x+origin.x, z:tipWorld.z+origin.z, height:tipWorld.y+origin.y, size:[2,2], peers:[]},
    {number:'S', net:'GND', label:clkSpec.sleeveLabel, x:sleeveWorld.x+origin.x, z:sleeveWorld.z+origin.z, height:sleeveWorld.y+origin.y, size:[2,2], peers:[]},
   ];
  }
  added.push({
   ref,
   title:clkSpec?clkSpec.title:`PJ392A 3.5 mm jack ${ref.slice(2)}`,
   value:'PJ392A · 3.5 mm stereo · 3-pin',
   category:'Housing',
   housing:true,
   footprint:`Panel:PJ392A_Ø6.3mm (${pj.plateId})`,
   x:pj.kicadX,
   z:pj.kicadZ,
   height:pj.kicadY,
   angle:0,
   side:'Housing',
   lcsc:'',
   datasheet:'',
   description:clkSpec?clkSpec.description:`3-pin 3.5 mm stereo panel-mount jack (PJ-392A, Ø 10.2 × 21 mm) centered in the Ø 6.3 mm cutout on ${pj.plateId}. Wider Ø 10.2 mm black bezel + brass bushing sit outside the wall; M8×0.75 chrome hex nut (9.5 mm AF) tightens on the inside with three rear solder lugs (Sleeve, Ring, Tip).`,
   caution:clkSpec?clkSpec.caution:'Unassigned front-panel 3.5 mm cutout; wire to expansion headers as needed.',
   pads,
  });
 }

 // Build internal wiring harnesses; parent under touch / jack groups so layer toggles carry cables with them.
 const {touchWires, pjWires}=buildInternalWiring({origin, touchTerminals, pjTerminals, materials:jackMaterials});
 touchGroup.add(touchWires);
 pjGroup.add(pjWires);

 // Sort Touch 1..5 ahead of other housing entries
 added.sort((a,b)=>a.ref.localeCompare(b.ref));

 // Add Moosgummi (charcoal EVA foam) layer under LED matrix with tolerant cutout around battery
 const foam=makeMoosgummiLayer(origin);
 foamGroup.add(foam.mesh);
 register('FOAM1', foam.mesh);
 added.push({
  ref:'FOAM1',
  title:'Moosgummi foam spacer',
  value:'Closed-cell EVA foam · 4.5 mm',
  category:'Housing',
  housing:true,
  footprint:'157.2 × 77.6 × 4.5 mm · battery cutout',
  x:foam.cx,
  z:foam.cz,
  height:foam.yTop,
  angle:0,
  side:'Housing',
  lcsc:'',
  datasheet:'',
  description:'4.5 mm charcoal closed-cell EVA craft foam ("Moosgummi") spacer resting on bottom plate 32_16_1 beneath the perforated LED matrix. Cut out generously around the LP503759 LiPo battery (~5 mm clearance) while supporting the LED matrix and J9 wire harness.',
  caution:'',
  pads:[],
 });

 // Add 32x16 perforated WS2812B-2020 LED matrix inside the front housing compartment
 const matrix=makeLedMatrix(origin);
 matrixGroup.add(matrix.root);
 matrixLightUniforms.matrixRadiance.value=matrix.lightTexture;
 matrixGroup.updateWorldMatrix(true,true);
 // The cover keeps its own visibility; emitted light follows the LED assembly toggle.
 const cover=group.getObjectByName('32_16_2');
 if(cover)cover.traverse(mesh=>{
  if(mesh.isMesh)mesh.onBeforeRender=()=>{
   matrixLightUniforms.matrixLightEnabled.value=matrixGroup.visible&&matrix.root.visible&&matrix.body.visible?1:0;
  };
 });
 register('MATRIX', matrix.root, matrix.body);
 added.push({
  ref:'MATRIX',
  title:'32×16 WS2812B LED matrix',
  value:'512 × WS2812B-2020 · 160 × 80 mm',
  category:'Housing',
  housing:true,
  footprint:'Perforated black FPC · 32×16 (4.95 mm pitch)',
  x:matrix.cx,
  z:matrix.cz,
  height:matrix.yTop,
  angle:0,
  side:'Housing',
  lcsc:'',
  datasheet:'',
  description:'512-pixel (32×16) perforated black flexible PCB populated with 2020 addressable RGB WS2812B LEDs. Sits directly beneath the frosted 32_16_2 acrylic cover and above the Moosgummi spacer and LiPo battery, with circular mesh perforations exposing the battery and J9 cable underneath.',
  caution:'Connect J9 pin 1 to matrix DIN (not DOUT). Powered by switched +5 V from load switch U8 (J9 pin 3), enabled by Teensy GPIO36.',
  pads:[
   {number:'1',net:'Net-(J9-Pin_1)',label:'DIN · via R20 (220 Ω) → GPIO17',x:34.4,z:-59.5,height:3.6,size:[2,2],peers:[]},
   {number:'2',net:'GND',label:'Ground · J9 pin 2',x:35.5,z:-59.5,height:3.6,size:[2,2],peers:[]},
   {number:'3',net:'Net-(J9-Pin_3)',label:'+5 V switched · J9 pin 3 (U8)',x:36.6,z:-59.5,height:3.6,size:[2,2],peers:[]},
  ],
 });

 // Add EFASO LP503759 3.7 V 1500 mAh LiPo battery on the bottom plate below the LED matrix
 const battery=makeBattery(origin);
 batteryGroup.add(battery.root);
 register('BAT1', battery.root, battery.body);
 added.push({
  ref:'BAT1',
  title:'LiPo battery 3.7 V · 1500 mAh',
  value:'EFASO LP503759 · 3.7 V · 1500 mAh (5.55 Wh)',
  category:'Power',
  housing:true,
  footprint:'5.0 × 37.0 × 59.0 mm pouch · PCM · JST-PH 2-pin',
  x:battery.cx,
  z:battery.cz,
  height:battery.yTop,
  angle:0,
  side:'Housing',
  lcsc:'',
  datasheet:'',
  description:'Single-cell 3.7 V 1500 mAh (5.55 Wh) LiPo pouch battery (LP503759, 5.0 × 37.0 × 59.0 mm) with integrated PCM protection under amber Kapton tape. Sits on the 32_16_1 bottom plate inside the Moosgummi cutout beneath the right half of the perforated LED matrix and plugs into J16 (BQ24075 charger / power-path IC).',
  caution:'Verify polarity before plugging into J16: pin 1 = GND (black), pin 2 = VBAT (red). Reversed polarity will damage the BQ24075 charger IC.',
  pads:[
   {number:'1',net:'GND',label:'Negative (−) · black lead → J16 pin 1',x:162.5,z:16.5,height:0.3,size:[2,2],peers:[]},
   {number:'2',net:'VBAT',label:'Positive (+) · red lead → J16 pin 2',x:165.0,z:16.5,height:0.5,size:[2,2],peers:[]},
  ],
 });

 // Add 4x DuPPa FT-XZN-C-01 knurled aluminum encoder knobs with slightly transparent RGB diffuser rings
 if(encoderCenters.length){
  const {bumpMap:knurlBump, normalMap:knurlNormal, colorMap:knurlColor}=makeDiamondKnurlMaps();
  const grooveTex=makeConcentricGrooveTexture();
  const knobMaterials={
   anodized:new THREE.MeshPhysicalMaterial({
    color:0x14181f,metalness:.94,roughness:.16,envMapIntensity:1.85,
    clearcoat:.6,clearcoatRoughness:.22,
   }),
   knurled:new THREE.MeshPhysicalMaterial({
    color:0xffffff,
    map:knurlColor,
    metalness:.88,
    roughness:.28,
    envMapIntensity:1.65,
    clearcoat:.22,
    clearcoatRoughness:.52,
    bumpMap:knurlBump,
    bumpScale:.85,
    normalMap:knurlNormal,
    normalScale:new THREE.Vector2(1.05,1.05),
   }),
   spunTop:new THREE.MeshPhysicalMaterial({
    color:0x161a21,
    metalness:.92,
    roughness:.2,
    envMapIntensity:1.7,
    clearcoat:.4,
    clearcoatRoughness:.32,
    bumpMap:grooveTex,
    bumpScale:.4,
   }),
  };
  // Seat knob bottom 2.1 mm above COMMON_1; the underside recess clears the nut and bushing during push travel.
  const knobBottomY=topDeckOuterY+2.1;
  for(const [i,enc] of encoderCenters.entries()){
   const ref=`${enc.ref}.KNOB`;
   const knob=makeEncoderKnob(enc.color,knobMaterials);
   knob.name=ref;
   if(i===2)encoderPlaybackLights.push(knob.userData.updatePlaybackLight);
   knob.position.set(enc.x-origin.x, knobBottomY-origin.y, enc.z-origin.z);
   knobsGroup.add(knob);
   register(ref, knob);
   added.push({
    ref,
    title:`Encoder knob ${i+1}`,
    value:'DuPPa FT-XZN-C-01 · Ø 22.2 × 15 mm',
    category:'Encoders',
    housing:true,
    footprint:'Anodized aluminum · 6 mm D-shaft · RGB diffuser ring',
    x:enc.x,
    z:enc.z,
    height:knobBottomY+15.0,
    angle:0,
    side:'Housing',
    lcsc:'',
    datasheet:'',
    description:`Diamond-knurled black anodized aluminum knob with frosted 360° RGB diffuser ring for ${ENCODER_ROLES[i]||enc.ref}. Press-fits onto the illuminated shaft of ${enc.ref}.ROT1 above the COMMON_1 control deck.`,
    caution:'Diffuser illumination matches the shaft: encoders 1 and 4 share a color, encoder 2 is blue, and encoder 3 pulses red every two beats at 100 BPM, staying dim red between pulses.',
    pads:[],
   });
  }
 }

 // Register added parts in byRef and refresh shared electrical net peers so
 // TOUCH1..5 <-> J13, PJ3..5 <-> J27/J25/J26, MATRIX <-> J9, and BAT1 <-> J16 link bidirectionally.
 if(byRef){
  for(const part of added)byRef.set(part.ref, part);
  const wiredParts=[...byRef.values()].filter(p=>!p.ref.endsWith('.ROT1')&&!p.ref.endsWith('.KNOB'));
  const netMembers=new Map();
  for(const part of wiredParts)for(const pad of part.pads){
   if(!pad.net)continue;
   if(!netMembers.has(pad.net))netMembers.set(pad.net,[]);
   netMembers.get(pad.net).push({ref:part.ref,pin:pad.number});
  }
  for(const part of wiredParts)for(const pad of part.pads)if(pad.net)pad.peers=netMembers.get(pad.net);
 }

 group.updateMatrixWorld(true);
 endCapsGroup.updateMatrixWorld(true);
 touchGroup.updateMatrixWorld(true);
 knobsGroup.updateMatrixWorld(true);
 matrixGroup.updateMatrixWorld(true);
 foamGroup.updateMatrixWorld(true);
 batteryGroup.updateMatrixWorld(true);
 pjGroup.updateMatrixWorld(true);
 return {group, endCapsGroup, knobsGroup, touchGroup, matrixGroup, matrixCable:matrix.cable, foamGroup, batteryGroup, batteryCable:battery.cable, pjGroup, parts:added, material:plexiMaterial, updateMatrixLeds:matrix.updateLeds,updateEncoderLeds:now=>{for(const update of encoderPlaybackLights)update(now);}};
}
