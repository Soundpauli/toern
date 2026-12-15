import * as THREE from 'three';
import { makeEncoderKnob, makeLedMatrix, makeJstPlug, makeHousingMaterials, makeTouchStudGeometry } from './housing-assembly.js?v=pj392a-clearance-20261215-final';

// Two formed parts: top/end shell and base/side tray. Inner width matches the 160 mm PCB.
export function addMinimalHousing({scene,origin,encoderCenters,byRef,objects,boxes,pickMeshes,logo,pcbOffsetMm=0}){
 const thickness=1.5,bendRadius=1.5,outerRadius=thickness+bendRadius,bottom=-5.8,top=11.2,x0=29.48,x1=192.48,z0=-63.5,z1=97.5;
 const group=new THREE.Group(),knobsGroup=new THREE.Group();group.name='Cut and bent aluminium housing';knobsGroup.name='Minimal encoder knobs';scene.add(group,knobsGroup);
 const material=new THREE.MeshStandardMaterial({color:0x20252c,metalness:.75,roughness:.58});
 const edge=new THREE.MeshStandardMaterial({color:0x262c34,metalness:.72,roughness:.54});
 const parts=[],openings=[];
 const touchGroup=new THREE.Group();touchGroup.name='Five capacitive touch buttons';scene.add(touchGroup);
 const touchSpecs=encoderCenters.map((c,i)=>({ref:`TOUCH${[1,2,4,5][i]}`,x:c.x,y:top,z:35,face:'top'}));
 touchSpecs.push({ref:'TOUCH3',x:184,y:top-8.7,z:z0,face:'rear'});
 const logoScale=logo?7.5/logo.height:0,logoX=x0+12,logoY=-.55;
 function path(points){const p=new THREE.Path();p.moveTo(...points[0]);for(const q of points.slice(1))p.lineTo(...q);p.closePath();return p;}
 const logoRegions=logo?logo.regions.map(r=>({outer:r.outer.map(([x,y])=>[logoX+x*logoScale,logoY+y*logoScale]),holes:r.holes.map(h=>h.map(([x,y])=>[logoX+x*logoScale,logoY+y*logoScale]))})):[];

 const warftX=-175,warftY=top-8.7-(logo?.warft?.height||0)/2;
 const warftRegions=logo?.warft?logo.warft.regions.map(r=>({outer:r.outer.map(([x,y])=>[warftX+x,warftY+y]),holes:r.holes.map(h=>h.map(([x,y])=>[warftX+x,warftY+y]))})):[];
 const ports=['J1','J3','J4','J5','J6','J7','J8','J17','J33'];
 const portBounds=ports.flatMap(ref=>{const n=objects.get(ref);if(!n)return [];const box=new THREE.Box3().setFromObject(n);box.translate(origin);return [{ref,box}];});
 function register(ref,node,title,description,category='Housing'){
  node.name=ref;node.updateWorldMatrix(true,true);objects.set(ref,node);boxes.set(ref,new THREE.Box3().setFromObject(node));
  node.traverse(mesh=>{if(mesh.isMesh){mesh.userData.ref=ref;mesh.castShadow=true;mesh.receiveShadow=true;pickMeshes.push(mesh);}});
  const centre=boxes.get(ref).getCenter(new THREE.Vector3()).add(origin);
  const part={ref,title,value:category==='Housing'?'1.5 mm black anodized aluminium · cut and bent concept':'Ø22.2 × 15 mm encoder knob',category,housing:true,description,caution:'Model only; no Fusion file or manufacturing PCB changes.',footprint:'Mechanical concept',x:centre.x,z:centre.z,height:centre.y,angle:0,side:'Housing',pads:[],lcsc:'',datasheet:''};
  parts.push(part);byRef.set(ref,part);
 }
 if(logo?.micro){
  const microX=logoX+logo.width*logoScale+2.5;
  logoRegions.push(...logo.micro.regions.map(r=>({outer:r.outer.map(([x,y])=>[microX+x,logoY+y]),holes:r.holes.map(h=>h.map(([x,y])=>[microX+x,logoY+y]))})));
 }
 function plate(id,title,o,u,v,lo,hi,side){
  const shape=new THREE.Shape(),relief=(side==='left'||side==='right')?1.5:0;
  const outline=[[lo[0],lo[1]],[hi[0],lo[1]],[hi[0],hi[1]-relief],[hi[0]-relief,hi[1]],[lo[0]+relief,hi[1]],[lo[0],hi[1]-relief]];
  shape.moveTo(...outline[0]);for(const p of outline.slice(1))shape.lineTo(...p);shape.closePath();
  const normal=new THREE.Vector3().crossVectors(new THREE.Vector3(...u),new THREE.Vector3(...v));
  const basis=new THREE.Matrix4().makeBasis(new THREE.Vector3(...u),new THREE.Vector3(...v),normal);basis.setPosition(new THREE.Vector3(...o).sub(origin));
  const cuts=[];
  if(side){
   for(const {ref,box} of portBounds){
    const near=side==='left'?box.min.x<x0+thickness+.6:side==='right'?box.max.x>x1-thickness-.6:side==='back'?box.max.z>z1-thickness-.6:box.min.z<z0+thickness+.6;
    if(!near)continue;
    const horizontal=side==='left'?[box.min.z,box.max.z]:side==='right'?[-box.max.z,-box.min.z]:side==='back'?[box.min.x,box.max.x]:[-box.max.x,-box.min.x];
    const a=[Math.max(lo[0]+.5,horizontal[0]-.6),Math.max(lo[1]+.5,box.min.y-.5)],b=[Math.min(hi[0]-.5,horizontal[1]+.6),Math.min(hi[1]-.5,box.max.y+.5)];
    if(a[0]>=b[0]||a[1]>=b[1])continue;
    // Merge overlapping access windows before adding holes.
    let cut={a,b,refs:[ref]};
    for(let i=cuts.length-1;i>=0;i--){const c=cuts[i];if(c.a[0]<=cut.b[0]&&c.b[0]>=cut.a[0]&&c.a[1]<=cut.b[1]&&c.b[1]>=cut.a[1]){cut={a:[Math.min(c.a[0],cut.a[0]),Math.min(c.a[1],cut.a[1])],b:[Math.max(c.b[0],cut.b[0]),Math.max(c.b[1],cut.b[1])],refs:[...c.refs,...cut.refs]};cuts.splice(i,1);}}
    cuts.push(cut);
   }
   for(const cut of cuts){const h=new THREE.Path();h.moveTo(...cut.a);h.lineTo(cut.a[0],cut.b[1]);h.lineTo(...cut.b);h.lineTo(cut.b[0],cut.a[1]);h.closePath();shape.holes.push(h);openings.push({panel:id,refs:cut.refs,bounds:[cut.a,cut.b]});}
   if(side==='front'){const hole=new THREE.Path();hole.absarc(-184,top-8.7,3.1,0,Math.PI*2,true);shape.holes.push(hole);}
  }else if(id==='BOX.MIN.TOP'){
   for(const t of touchSpecs.filter(t=>t.face==='top')){const hole=new THREE.Path();hole.absarc(t.x,-t.z,3.1,0,Math.PI*2,true);shape.holes.push(hole);}

   const window=new THREE.Path();window.moveTo(30.8,-23.2);window.lineTo(30.8,57.6);window.lineTo(191.2,57.6);window.lineTo(191.2,-23.2);window.closePath();shape.holes.push(window);

   for(const c of encoderCenters){const hole=new THREE.Path();hole.absarc(c.x,-c.z,4.65,0,Math.PI*2,true);shape.holes.push(hole);}
  }
  const holder=new THREE.Group();group.add(holder);
  function solid(profile,depth,start=0,mat=[material,edge]){const geo=new THREE.ExtrudeGeometry(profile,{depth,bevelEnabled:false,curveSegments:32});geo.translate(0,0,start);geo.applyMatrix4(basis);const mesh=new THREE.Mesh(geo,mat);holder.add(mesh);return mesh;}
  const engravingRegions=side==='back'?logoRegions:side==='front'?warftRegions:[];
  if(engravingRegions.length){
   const depth=.15;solid(shape,thickness-depth);
   const face=shape.clone();
   for(const r of engravingRegions){face.holes.push(path(r.outer));for(const hole of r.holes)solid(new THREE.Shape(path(hole).getPoints()),depth,thickness-depth);}
   solid(face,depth,thickness-depth);
   const dark=new THREE.MeshStandardMaterial({color:0xaeb6bf,roughness:.72,metalness:.45});
   for(const r of engravingRegions){const glyph=new THREE.Shape(path(r.outer).getPoints());glyph.holes=r.holes.map(path);solid(glyph,.002,thickness-depth+.001,dark);}
  }else solid(shape,thickness);
  register(id,holder,title,'1.5 mm aluminium sheet: part of a top/side U-shell or base/end tray, with 1.5 mm inside bend radii. Openings and corner reliefs are mechanical references.'+(side==='back'?' Native TŒRN logo with smaller micro lettering engraved 0.15 mm deep at the left of the front fascia.':side==='front'?' Native warft_labs name and logo engraved beside Touch 3.':''));

 }

 plate('BOX.MIN.BOTTOM','Base tray — bottom',[0,bottom,0],[1,0,0],[0,0,-1],[x0+outerRadius,-z1],[x1-outerRadius,-z0]);
 plate('BOX.MIN.TOP','Top shell — control and matrix deck',[0,top-thickness,0],[1,0,0],[0,0,-1],[x0,-z1+outerRadius],[x1,-z0-outerRadius]);
 plate('BOX.MIN.LEFT','Base tray — left fold',[x0+thickness,0,0],[0,0,1],[0,1,0],[z0+thickness,bottom+outerRadius],[z1-thickness,top-thickness],'left');
 plate('BOX.MIN.RIGHT','Base tray — right fold',[x1-thickness,0,0],[0,0,-1],[0,1,0],[-z1+thickness,bottom+outerRadius],[-z0-thickness,top-thickness],'right');
 plate('BOX.MIN.FRONT','Top shell — rear fold',[0,0,z0+thickness],[-1,0,0],[0,1,0],[-x1,bottom+thickness],[-x0,top-outerRadius],'front');
 plate('BOX.MIN.BACK','Top shell — front fascia',[0,0,z1-thickness],[1,0,0],[0,1,0],[x0,bottom+thickness],[x1,top-outerRadius],'back');
 function bend(id,cx,cy,start,end,axis,trim=0){
  const shape=new THREE.Shape();shape.absarc(cx,cy,outerRadius,start,end,false);shape.absarc(cx,cy,bendRadius,end,start,true);shape.closePath();
  const depth=axis==='z'?z1-z0-2*trim:x1-x0-2*trim;
  const geometry=new THREE.ExtrudeGeometry(shape,{depth,bevelEnabled:false,curveSegments:24});
  if(axis==='z')geometry.translate(-origin.x,-origin.y,z0+trim-origin.z);
  else{const transform=new THREE.Matrix4().makeBasis(new THREE.Vector3(0,0,1),new THREE.Vector3(0,1,0),new THREE.Vector3(-1,0,0));transform.setPosition(x1-trim-origin.x,-origin.y,-origin.z);geometry.applyMatrix4(transform);}
  const mesh=new THREE.Mesh(geometry,material);group.add(mesh);register(id,mesh,'90° aluminium bend','Continuous sheet-metal bend: 1.5 mm material and 1.5 mm inside radius.');
 }
 bend('BOX.MIN.BEND.LEFT',x0+outerRadius,bottom+outerRadius,Math.PI,Math.PI*1.5,'z',thickness);
 bend('BOX.MIN.BEND.RIGHT',x1-outerRadius,bottom+outerRadius,Math.PI*1.5,Math.PI*2,'z',thickness);
 bend('BOX.MIN.BEND.FRONT',z0+outerRadius,top-outerRadius,Math.PI/2,Math.PI,'x');
 bend('BOX.MIN.BEND.BACK',z1-outerRadius,top-outerRadius,0,Math.PI/2,'x');
 const matrixGroup=new THREE.Group();matrixGroup.name='32 × 16 LED matrix';scene.add(matrixGroup);
 const matrix=makeLedMatrix(origin);matrix.cable.removeFromParent();matrix.body.position.z+=6;matrixGroup.add(matrix.root);matrix.root.updateWorldMatrix(true,true);
 const ledBefore=new THREE.Box3().setFromObject(matrix.body),coverThickness=3.2,matrixLedTop=top-coverThickness-.4;
 matrix.body.position.y+=matrixLedTop-(ledBefore.max.y+origin.y);matrix.body.updateWorldMatrix(true,true);
 const matrixBox=new THREE.Box3().setFromObject(matrix.body),matrixBoardBottom=matrixBox.min.y+origin.y;
 register('MATRIX',matrix.body,'32×16 LED matrix','512 WS2812B-2020 LEDs on a 159.2 × 79.6 mm flexible PCB, directly below the display window.');byRef.get('MATRIX').value='512 × WS2812B-2020 · 32 × 16';byRef.get('MATRIX').footprint='159.2 × 79.6 mm FPC';
 const cable=new THREE.Group();cable.userData.assemblyHarness=true;matrixGroup.add(cable);cable.add(makeJstPlug(3,new THREE.Vector3(80.4-origin.x,5.1+pcbOffsetMm-origin.y,30-origin.z),0,'J9'));
 for(const [i,color] of [0xe5be28,0x15181c,0xcf3034].entries()){
  const off=(i-1)*1.1,points=[[80.4+off,6.8+pcbOffsetMm,30],[87+off,6.5+pcbOffsetMm,22],[90+off,5.5+pcbOffsetMm,10],[45+off,5.5,-44],[35.5+off,matrixBoardBottom-.7,-53.5]].map(p=>new THREE.Vector3(...p).sub(origin));
  const wire=new THREE.Mesh(new THREE.TubeGeometry(new THREE.CatmullRomCurve3(points),64,.42,8,false),new THREE.MeshStandardMaterial({color,roughness:.7}));Object.assign(wire.userData,{assemblyWire:true,attachmentRef:'MATRIX',attachmentEnd:'end',connectorRef:'J9',connectorPin:i+1,ref:'MATRIX'});wire.castShadow=true;wire.receiveShadow=true;cable.add(wire);
 }
 const {matrixCoverMaterial,matrixLightUniforms,plexiCutEdgeMaterial}=makeHousingMaterials({matrixCenter:new THREE.Vector2(111-origin.x,-17.2-origin.z),coverTop:top-origin.y,emitterY:matrixLedTop-origin.y});
 matrixLightUniforms.matrixRadiance.value=matrix.lightTexture;
 // Desktop extruded panels use millimetre UVs. BoxGeometry uses 0..1 UVs;
 // restore physical scale so the fine satin grain does not become cloudy blobs.
 const coverGeometry=new THREE.BoxGeometry(160.4,coverThickness,80.8);
 const coverUv=coverGeometry.attributes.uv,coverNormal=coverGeometry.attributes.normal;
 for(let i=0;i<coverUv.count;i++)if(Math.abs(coverNormal.getY(i))>.5)coverUv.setXY(i,coverUv.getX(i)*160.4,coverUv.getY(i)*80.8);
 coverUv.needsUpdate=true;
 const lens=new THREE.Mesh(coverGeometry,[plexiCutEdgeMaterial,plexiCutEdgeMaterial,matrixCoverMaterial,plexiCutEdgeMaterial,plexiCutEdgeMaterial,plexiCutEdgeMaterial]);
 lens.position.set(111-origin.x,top-coverThickness/2-origin.y,-17.2-origin.z);
 lens.onBeforeRender=()=>{matrixLightUniforms.matrixLightEnabled.value=matrixGroup.visible&&matrix.body.visible?1:0;};
 group.add(lens);register('BOX.MIN.WINDOW',lens,'Smoked LED matrix cover','Flush 3.2 mm satin black-and-white LED acrylic cover. The opaque diffuser conceals the raw matrix PCB and transmits LED light, with 0.4 mm clearance below the cover.');byRef.get('BOX.MIN.WINDOW').value='3.2 mm PLEXIGLAS LED Black & White II 9H04 SC';
 // Small folded support tabs hold the FPC near the window without tall standoffs.
 for(const x of [32.2,189.8])for(const z of [-55.5,21.1]){
  const tab=new THREE.Group();const ledge=new THREE.Mesh(new THREE.BoxGeometry(4,thickness,4),edge);ledge.position.set(x-origin.x,matrixBoardBottom-thickness/2-origin.y,z-origin.z);tab.add(ledge);
  const h=top-thickness-matrixBoardBottom;const web=new THREE.Mesh(new THREE.BoxGeometry(thickness,h,4),edge);web.position.set(x+(x<111?-2:2)-origin.x,matrixBoardBottom+h/2-origin.y,z-origin.z);tab.add(web);group.add(tab);
 }
 const studMaterial=new THREE.MeshStandardMaterial({color:0x181b20,metalness:.25,roughness:.55});
 const insulatorMaterial=new THREE.MeshStandardMaterial({color:0x353b43,metalness:0,roughness:.85});
 for(const t of touchSpecs){
  const button=new THREE.Group();button.position.set(t.x-origin.x,t.y-origin.y,t.z-origin.z);if(t.face==='rear')button.rotation.x=-Math.PI/2;
  const collar=new THREE.Mesh(new THREE.CylinderGeometry(5.4,5.4,.35,48),insulatorMaterial);collar.position.y=.12;button.add(collar);
  const sleeve=new THREE.Mesh(new THREE.CylinderGeometry(3,3,thickness+.2,32),insulatorMaterial);sleeve.position.y=-thickness/2;button.add(sleeve);
  button.add(new THREE.Mesh(makeTouchStudGeometry(thickness),studMaterial));touchGroup.add(button);
  register(t.ref,button,`Touch ${t.ref.slice(5)}`,(t.face==='rear'?'Record touch button at the upper-right rear edge.':'Capacitive touch button directly above its encoder on the top deck.')+' Insulated collar separates the metal stud from the aluminium panel.');byRef.get(t.ref).value='Ø9.5 mm capacitive touch stud';
 }
 const knobMaterials={anodized:new THREE.MeshStandardMaterial({color:0x14181f,metalness:.7,roughness:.4}),knurled:new THREE.MeshStandardMaterial({color:0x181d23,metalness:.65,roughness:.48}),spunTop:new THREE.MeshStandardMaterial({color:0x171c22,metalness:.7,roughness:.4})};
 const updates=[];
 for(const c of encoderCenters){const knob=makeEncoderKnob(c.color,knobMaterials);knob.position.set(c.x-origin.x,top+2.1-origin.y,c.z-origin.z);knobsGroup.add(knob);updates.push(knob.userData.updatePlaybackLight);register(`${c.ref}.KNOB`,knob,`Encoder knob ${c.ref.slice(3)}`,'15 mm knob seated 2.1 mm above the rectangular top panel.','Encoders');}
 const feetHeight=2,feetDiameter=12;
 const rubber=new THREE.MeshStandardMaterial({color:0x111515,roughness:.94,metalness:0});
 const footProfile=[[0,-2],[5.6,-2],[6,-1.7],[6,-.3],[5.7,0],[0,0]].map(([r,y])=>new THREE.Vector2(r,y));
 let footIndex=0;
 for(const x of [x0+12,x1-12])for(const z of [z0+12,z1-12]){
  const foot=new THREE.Mesh(new THREE.LatheGeometry(footProfile,48),rubber);foot.position.set(x-origin.x,bottom-origin.y,z-origin.z);group.add(foot);
  const ref=`BOX.MIN.FOOT${++footIndex}`;register(ref,foot,`Rubber foot ${footIndex}`,'Flat round rubber foot, Ø12 × 2 mm, with a lightly chamfered edge. Seated against the underside of the aluminium base, 12 mm from each adjacent case edge.');byRef.get(ref).value='Ø12 × 2 mm rubber foot';
 }
 group.updateMatrixWorld(true);knobsGroup.updateMatrixWorld(true);
 const bounds=new THREE.Box3().setFromObject(group),full=bounds.clone().union(new THREE.Box3().setFromObject(knobsGroup));
 return {group,knobsGroup,matrixGroup,touchGroup,updateMatrixLeds:matrix.updateLeds,parts,updateLeds:now=>{for(const update of updates)update?.(now);},report:{insideWidthMm:x1-x0-2*thickness,insideDepthMm:z1-z0-2*thickness,boundsMm:{min:[x0,bottom,z0],max:[x1,top,z1]},widthMm:x1-x0,depthMm:z1-z0,shellHeightMm:top-bottom,panelThicknessMm:thickness,material:'black anodized aluminium',feet:{count:4,diameterMm:feetDiameter,heightMm:feetHeight,caseWithFeetHeightMm:top-bottom+feetHeight},insideBendRadiusMm:bendRadius,formedParts:2,pcbOffsetMm,knobBushingClearanceMm:top+2.1+2.05-(Math.max(...encoderCenters.map(c=>c.topY))+pcbOffsetMm+14.81),rearBranding:{text:'warft_labs',logo:true,panel:'rear beside Touch 3',heightMm:logo?.warft?.height||0,engravingDepthMm:.15},touches:touchSpecs,logo:{panel:'front fascia',leftInsetMm:12,heightMm:7.5,depthMm:.15,microHeightMm:3,microText:'micro'},matrix:{pcbGapMm:2.44,movedTowardPcbMm:6,columns:32,rows:16,widthMm:159.2,depthMm:79.6,ledTopMm:matrixLedTop,windowTopMm:top,coverThicknessMm:coverThickness,airGapMm:.4},insideHeightMm:top-bottom-2*thickness,topPanelUndersideMm:top-thickness,bottomPanelInsideMm:bottom+thickness,overallWithKnobsMm:full.max.y-full.min.y,openings}};
}

export function addCaseDimensions({scene,origin,bounds,frontPlane=false}){
 const group=new THREE.Group();group.name='Housing dimensions';scene.add(group);
 const [x0,y0,z0]=bounds.min,[x1,y1,z1]=bounds.max;
 const material=new THREE.LineBasicMaterial({color:0x9de8ef,depthTest:true,depthWrite:false,transparent:true,opacity:.9});
 const points=[],planeY=frontPlane?y1:y0;
 const mm=value=>`${Number(value.toFixed(2))} mm`;
 const point=p=>new THREE.Vector3(...p).sub(origin);
 const segment=(a,b)=>points.push(point(a),point(b));
 function label(text,position){
  const canvas=document.createElement('canvas');canvas.width=384;canvas.height=96;
  const ctx=canvas.getContext('2d');ctx.fillStyle='rgba(12,21,30,0.94)';ctx.fillRect(0,0,384,96);ctx.strokeStyle='#9de8ef';ctx.lineWidth=3;ctx.strokeRect(2,2,380,92);
  ctx.fillStyle='#e6fcff';ctx.font='600 54px sans-serif';ctx.textAlign='center';ctx.textBaseline='middle';ctx.fillText(text,192,50);
  const texture=new THREE.CanvasTexture(canvas);texture.colorSpace=THREE.SRGBColorSpace;
  const sprite=new THREE.Sprite(new THREE.SpriteMaterial({map:texture,depthTest:true,depthWrite:false,transparent:true}));sprite.scale.set(20,5,1);sprite.position.copy(point(position));sprite.userData.dimension=text;group.add(sprite);
 }
 // Width and depth run beside the bottom edges; height spans the sheet envelope.
 const front=z1+15,left=x0-15,right=x1+15;
 for(const x of [x0,x1])segment([x,planeY,z1],[x,planeY,front+4]);
 segment([x0,planeY,front],[x1,planeY,front]);
 for(const [x,sign] of [[x0,1],[x1,-1]])for(const off of [-1.4,1.4])segment([x,planeY,front],[x+sign*3.4,planeY,front+off]);
 label(mm(x1-x0),[(x0+x1)/2,planeY,front+4]);
 for(const z of [z0,z1])segment([x0,planeY,z],[left-4,planeY,z]);
 segment([left,planeY,z0],[left,planeY,z1]);
 for(const [z,sign] of [[z0,1],[z1,-1]])for(const off of [-1.4,1.4])segment([left,planeY,z],[left+off,planeY,z+sign*3.4]);
 label(mm(z1-z0),[left-3,planeY,(z0+z1)/2]);
 for(const y of [y0,y1])segment([x1,y,z1],[right+4,y,z1]);
 segment([right,y0,z1],[right,y1,z1]);
 for(const [y,sign] of [[y0,1],[y1,-1]])for(const off of [-1.4,1.4])segment([right,y,z1],[right+off,y+sign*3.4,z1]);
 label(mm(y1-y0),[right+7,(y0+y1)/2,z1]);
 const lines=new THREE.LineSegments(new THREE.BufferGeometry().setFromPoints(points),material);group.add(lines);
 group.userData.caseSizeMm=[x1-x0,z1-z0,y1-y0];return group;
}
