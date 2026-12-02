// Evaluate the first-party walkthrough's mesh builders with a local file-only loader.
// There is no browser, graphics driver, package installation, or network access.
import { readFileSync, writeFileSync, openSync, closeSync, writeSync, existsSync } from 'node:fs';
import { resolve, sep } from 'node:path';
import { pathToFileURL, fileURLToPath } from 'node:url';

const [rootArg, outArg, uvOutput] = process.argv.slice(2);
const uvFile = uvOutput ? openSync(uvOutput, 'w') : null;
const uvBatch = uvOutput ? Buffer.alloc(24 * 8192) : null;
const root = resolve(rootArg);
const moduleAt = (name) => import(pathToFileURL(resolve(root, name)).href);
const T = await moduleAt('vendor/three.module.min.js');
const source = JSON.parse(readFileSync(resolve(root, 'assets/world.json')));
const {windowLayout} = await moduleAt('src/window-layouts.js');
// Where a House builder opens a previously solid survey wall, restore collision
// on its authored posts, inset walls, glazing and decks. Build the segment list
// with the simulator's own wall-selection predicate and original survey vertices.
const replacementEdges = {leverett: [], quincy: []};
if (existsSync(resolve(root, 'src/river-east-audit.js'))) {
  const {replacesEastRiverWall} = await moduleAt('src/river-east-audit.js');
  const raw = readFileSync(resolve(root,'assets/structures.bin'));
  const xyz = new Float32Array(raw.buffer, raw.byteOffset, raw.byteLength / 4);
  const seen = new Set();
  for (const rec of source.meshes.filter(m=>['498-2','498-6','438-1'].includes(m.id))) {
    const edges = replacementEdges[rec.id === '438-1' ? 'quincy' : 'leverett'];
    for (let i=rec.start; i<rec.start+rec.count; i+=3) {
      const triangle = [0,1,2].map(j => xyz.subarray((i+j)*3,(i+j+1)*3));
      if (!replacesEastRiverWall(rec.id,triangle)) continue;
      const pairs = [[0,1],[0,2],[1,2]].map(([j,k])=>{
        const a=triangle[j], b=triangle[k], dx=b[0]-a[0], dz=b[2]-a[2];
        return {x:a[0],z:a[2],dx,dz,width:Math.hypot(dx,dz)};
      });
      const edge=pairs.sort((a,b)=>b.width-a.width)[0];
      if (edge.width < .1) continue;
      const key = [rec.id, edge.x+edge.dx/2, edge.z+edge.dz/2, edge.width].join('/');
      if (seen.has(key)) continue;
      seen.add(key);
      edges.push({...edge,tx:edge.dx/edge.width,tz:edge.dz/edge.width,top:Math.max(...triangle.map(p=>p[1]))});
    }
  }
}
function nearReplacement(edges, points) {
  const x=(points[0].x+points[1].x+points[2].x)/3, z=(points[0].z+points[1].z+points[2].z)/3;
  const y=(points[0].y+points[1].y+points[2].y)/3;
  return edges.some(e=>{
    const dx=x-e.x,dz=z-e.z,along=dx*e.tx+dz*e.tz;
    return y<=e.top+.25 && along>=-.2 && along<=e.width+.2 && Math.abs(dx*e.tz-dz*e.tx)<2;
  });
}
const apertureFile = openSync(outArg + '.panes', 'w');
let paneCount = 0;
const materials = [''];
const houseKeys = [''];
const names = new Map([['|', 0]]);
const totals = {};
const file = openSync(outArg, 'w');
const batch = Buffer.alloc(44 * 8192);
let cursor = 0;
function flush() {
  if (cursor) {
    writeSync(file, batch, 0, cursor);
    if (uvBatch) writeSync(uvFile, uvBatch, 0, cursor / 44 * 24);
  }
  cursor = 0;
}
function localFile(url) {
  const path = resolve(fileURLToPath(url));
  if (!path.startsWith(root + sep)) throw new Error('Asset outside source checkout');
  return path;
}
globalThis.fetch = async url => {
  try { return new Response(readFileSync(localFile(url)), {status: 200}); }
  catch { return new Response(null, {status: 404}); }
};
T.TextureLoader.prototype.load = function(url) {
  const texture = new T.Texture();
  texture.userData.source = localFile(url).slice(root.length + 1);
  return texture;
};
// The surveyed east wing has an open street-to-court passage. The base city
// shell supplies the carved exterior, while a non-blocking detail layer also
// supplies its physical piers, gates, floor and soffit. Identify those
// triangles from the source builder itself, independent of later facade edits.
const matherEntryFaces = new Set();
const faceKey = points => points.map(p => [p.x,p.y,p.z].map(v=>Math.round(v*1000)).join(',')).join('/');
if (existsSync(resolve(root,'src/mather-entry.js'))) {
  const {drawMatherEntry}=await moduleAt('src/mather-entry.js');
  const {createElevationBatch,elevationFrame}=await moduleAt('src/house-upgrades.js');
  const scene=new T.Scene();
  const batch=createElevationBatch(T,scene,pathToFileURL(resolve(root,'assets/river-east-fronts')+'/'));
  batch.setHouse('mather');
  drawMatherEntry(batch,elevationFrame); batch.finish();
  scene.traverse(mesh=>{
    if (!mesh.isMesh) return;
    const g=mesh.geometry, p=g.attributes.position, idx=g.index;
    const end=Math.min(idx ? idx.count : p.count,g.drawRange.start+g.drawRange.count);
    for(let i=g.drawRange.start;i+2<end;i+=3) {
      matherEntryFaces.add(faceKey([0,1,2].map(j=>new T.Vector3().fromBufferAttribute(p,idx ? idx.getX(i+j) : i+j))));
    }
  });
}
function materialId(file, houseKey) {
  const key = houseKey + '|' + file;
  if (!names.has(key)) {
    names.set(key, materials.length);
    materials.push(file);
    houseKeys.push(houseKey);
  }
  return names.get(key);
}
function writeFace(points, texture, rgb, flags, u, v, coords) {
  if (cursor === batch.length) flush();
  let offset = cursor;
  for (const pt of points) {
    for (const value of [pt.x, pt.z, pt.y]) { batch.writeFloatLE(value, offset); offset += 4; }
  }
  batch.writeUInt16LE(texture, cursor + 36);
  rgb.forEach((value, i) => batch[cursor + 38 + i] = value);
  batch[cursor + 41] = flags;
  batch[cursor + 42] = Math.floor((u - Math.floor(u)) * 256);
  batch[cursor + 43] = Math.floor((1 - v - Math.floor(1-v)) * 256);
  if (uvBatch) {
    const base = cursor/44*24;
    for (let j=0;j<3;j++) {
      uvBatch.writeFloatLE(coords?.[j]?.x ?? 0, base+j*8);
      // Unreal's V origin is the top edge of the texture.
      uvBatch.writeFloatLE(1-(coords?.[j]?.y ?? 0), base+j*8+4);
    }
  }
  cursor += 44;
}
// A single solid colour per original clock sector would erase the hands.
// Sample the existing photographed UVs in concentric bands on its actual plane.
function writeClockSector(points, uv, indices, texture, rgb) {
  const [centre, left, right] = points;
  const coords = indices.map(i => new T.Vector2(uv.getX(i), uv.getY(i)));
  function sample(t, radius) {
    const rim = left.clone().lerp(right,t);
    const rimUV = coords[1].clone().lerp(coords[2],t);
    return {p:centre.clone().lerp(rim,radius), uv:coords[0].clone().lerp(rimUV,radius)};
  }
  let emitted=0;
  function triangle(a,b,c) {
    writeFace([a.p,b.p,c.p],texture,rgb,2,(a.uv.x+b.uv.x+c.uv.x)/3,(a.uv.y+b.uv.y+c.uv.y)/3, [a.uv,b.uv,c.uv]);
    emitted++;
  }
  for (let half=0;half<2;half++) {
    let a=sample(half/2,0), b=a;
    for (let band=1;band<=16;band++) {
      const c=sample(half/2,band/16), d=sample((half+1)/2,band/16);
      triangle(a,c,d);
      if (band>1) triangle(a,d,b);
      a=c; b=d;
    }
  }
  return emitted;
}
// Register one full opening on the triangle that contains its centre. The adjacent
// triangle shares the same UV basis on these planar survey walls.
function apertures(v, uv, indices, layout) {
  const a = v[0], b = v[1], c = v[2];
  const mx = (a.x+b.x+c.x)/3, my = (a.z+b.z+c.z)/3;
  const inCampus = (mx > -465 && mx < 250 && my > -575 && my < 356) ||
    ((mx+605)**2 + (my+1190)**2 < 140**2) || ((mx+405)**2+(my+670)**2 < 150**2);
  if (!inCampus) return;
  const us = indices.map(i => uv.getX(i)), vs = indices.map(i => uv.getY(i));
  const du = us[1]-us[0], dv = vs[1]-vs[0], eu = us[2]-us[0], ev = vs[2]-vs[0];
  const det = du*ev-dv*eu;
  if (Math.abs(det) < 1e-7) return;
  const P = new T.Vector3().subVectors(b,a), Q = new T.Vector3().subVectors(c,a);
  const normal = new T.Vector3().crossVectors(P,Q).normalize();
  if (Math.abs(normal.y) > .09) return;
  const U = P.clone().multiplyScalar(ev/det).addScaledVector(Q,-dv/det);
  const V = Q.clone().multiplyScalar(du/det).addScaledVector(P,-eu/det);
  if (V.y <= .01 || Math.abs(U.y) > .2) return;
  const p = new T.Vector3();
  for (let u=Math.floor(Math.min(...us)); u < Math.ceil(Math.max(...us)); u++) {
    for (let v0=Math.floor(Math.min(...vs)); v0 < Math.ceil(Math.max(...vs)); v0++) {
      for (const [l, bot, r, top] of layout.windows) {
        const x = u+(l+r)*.5-us[0], y = v0+(bot+top)*.5-vs[0];
        const alpha=(x*ev-y*eu)/det, beta=(y*du-x*dv)/det;
        if (alpha < 0 || beta < 0 || alpha+beta > 1) continue;
        const w = U.length()*(r-l), h = V.length()*(top-bot);
        if(w<.4 || w>5.8 || h<.5 || h>5.7) continue;
        p.copy(a).addScaledVector(U,x).addScaledVector(V,y);
        if(p.y-h*.5 < .15) continue;
        const data=Buffer.alloc(36);
        [p.x,p.z,p.y, U.x/U.length(),U.z/U.length(),normal.x,normal.z,w,h]
          .forEach((value,i)=>data.writeFloatLE(value,4*i));
        writeSync(apertureFile,data);paneCount++;
      }
    }
  }
}
function exportScene(scene, layer, solid) {
  scene.updateMatrixWorld(true);
  let written = 0;
  const vect = [new T.Vector3(), new T.Vector3(), new T.Vector3()];
  const ab = new T.Vector3(), ac = new T.Vector3();
  const inst = new T.Matrix4(), model = new T.Matrix4();
  const color = new T.Color(), perInstance = new T.Color(), vertex = new T.Color();
  scene.traverseVisible(mesh => {
    if (!mesh.isMesh || mesh.material.visible === false || mesh.material.opacity === 0) return;
    const g = mesh.geometry, p = g.attributes.position, uv = g.attributes.uv, vc = g.attributes.color;
    if (!p || Array.isArray(mesh.material)) return;
    const idx = g.index, count = idx ? idx.count : p.count;
    const map=mesh.material.map;
    if (uvBatch && map?.matrixAutoUpdate) map.updateMatrix();
    const matFile = map?.userData.source ?? '';
    // A solid concrete return and a brick pier can have nearly the same value
    // in shade. Keep the authored House material name through palette reduction.
    const houseLayer = ['House architecture', 'Eastern river elevations', 'Western river elevations', 'Western house details'].includes(layer);
    const houseKey = houseLayer ? mesh.name.toLowerCase() : '';
    const texId = materialId(matFile, houseKey);
    const replaced = layer === 'House architecture' ? replacementEdges[houseKey.split('/')[0]] : null;
    const minimumArea2 = houseLayer ? .008 : layer === 'Yard fences and gates' ? .075 : .048;
    const matKey = matFile.replace(/^assets\/textures\//,'').replace(/^assets\//,'../').replace(/\.webp$/,'');
    const layout = layer === 'Campus architecture' && uv ? windowLayout(matKey) : null;
    const end = Math.min(count, g.drawRange.start + g.drawRange.count);
    inst.identity();
    perInstance.setRGB(1, 1, 1);
    for (let k = 0; k < (mesh.isInstancedMesh ? mesh.count : 1); k++) {
      if (mesh.isInstancedMesh) {
        mesh.getMatrixAt(k, inst);
        if (mesh.instanceColor) mesh.getColorAt(k, perInstance);
      }
      model.multiplyMatrices(mesh.matrixWorld, inst);
      for (let i = g.drawRange.start; i + 2 < end; i += 3) {
        let U = 0, V = 0, uMin = Infinity, vMin = Infinity, uMax = -Infinity, vMax = -Infinity;
        for (let j = 0; j < 3; j++) {
          const n = idx ? idx.getX(i + j) : i + j;
          vect[j].fromBufferAttribute(p, n).applyMatrix4(model);
          if (uv) {
            const u=uv.getX(n), v=uv.getY(n); U+=u; V+=v;
            if (houseLayer && matFile) { uMin=Math.min(uMin,u); uMax=Math.max(uMax,u); vMin=Math.min(vMin,v); vMax=Math.max(vMax,v); }
          }
          if (!j) {
            color.copy(mesh.material.color || vertex.setRGB(1,1,1)).multiply(perInstance);
            if (vc) color.multiply(vertex.fromBufferAttribute(vc, n));
          }
        }
        const area2 = ab.subVectors(vect[1], vect[0]).cross(ac.subVectors(vect[2], vect[0])).length();
        // Omit sub-centimetre ornaments and duplicate underside detail at sport viewing distances.
        const moorsCrest = mesh.name === 'pforzheimer/solid' && vect[0].y > 29 &&
          Math.hypot(vect[0].x + 632.9, vect[0].z + 1218.9) < .85;
        const eliotBezel = layer === 'Campus architecture' && mesh.name === '-2,0/solid' &&
          vect[0].y > 22.8 && vect[0].y < 26.5 &&
          Math.hypot(vect[0].x + 331.07, vect[0].z - 70.65) < 5.6;
        if (area2 < (moorsCrest || eliotBezel ? .001 : minimumArea2)) continue;
        if (layout && area2 > 3) apertures(vect, uv, [0,1,2].map(j => idx ? idx.getX(i+j) : i+j), layout);
        color.convertLinearToSRGB();
        const rgb = [color.r,color.g,color.b].map(v => Math.max(0,Math.min(255,Math.round(v*255))));
        if (matFile === 'assets/textures/eliot-clock-face.webp') {
          written += writeClockSector(vect, uv, [0,1,2].map(j=>idx ? idx.getX(i+j) : i+j), texId, rgb);
          continue;
        }
        const passage = houseKey.startsWith('mather/') && vect[0].y<6 && matherEntryFaces.has(faceKey(vect));
        const blocking = (solid && area2 >= .72) || (replaced && nearReplacement(replaced,vect)) || passage;
        // Small UV patches on a registered photo are particular lights, returns
        // or brick piers. Keep their local colours when the world face is large.
        const localPatch = houseLayer && matFile && uv && uMax-uMin < .65 && vMax-vMin < .8;
        const coords = uvBatch && matFile && uv ? [0,1,2].map(j => {
          const n = idx ? idx.getX(i+j) : i+j;
          const st=new T.Vector2(uv.getX(n),uv.getY(n)).applyMatrix3(map.matrix);
          if (!map.flipY) st.y=1-st.y;
          return st;
        }) : null;
        writeFace(vect, texId, rgb, (blocking ? 1 : 0) | (localPatch ? 2 : 0), U/3, V/3, coords);
        written++;
      }
    }
  });
  totals[layer] = written;
  process.stderr.write(layer + ': ' + written + ' triangles\n');
}
async function layer(name, module, member, solid = false) {
  const scene = new T.Scene();
  const builders = await moduleAt('src/' + module + '.js');
  await builders[member](T, scene, source);
  if (scene.userData.updateYardDetail) {
    // Author's distance mesh keeps the openings and removes coplanar fine trim.
    const distant = new T.PerspectiveCamera(); distant.position.y = 10000;
    scene.userData.updateYardDetail(distant, 720);
  }
  exportScene(scene, name, solid);
}
await layer('Campus architecture', 'buildings', 'addBuildings', true);
await layer('Yard monuments', 'yard-monuments', 'addYardMonuments');
await layer('House architecture', 'house-upgrades', 'addHouseUpgrades');
await layer('Western river elevations', 'river-west-fronts', 'addRiverWestFronts');
await layer('Eastern river elevations', 'river-east-fronts', 'addRiverEastFronts');
await layer('Western house details', 'house-west-refinements', 'addHouseWestRefinements');
// addRiverEastFronts already includes the east-house detailing pass.
await layer('Corridor landmarks', 'corridor-landmarks', 'addCorridorLandmarks');
await layer('Clubhouse exteriors', 'club-streets', 'addClubhouses');
await layer('Roof caps', 'architectural-roofs', 'addRoofCaps');
await layer('Roof equipment', 'roof-equipment', 'addRoofEquipment');
await layer('Pusey entrance', 'pusey', 'addPusey');
await layer('Yard fences and gates', 'yard-perimeter', 'addYardPerimeter');
await layer('Harvard Square', 'square-landmarks', 'addSquareLandmarks', true);
await layer('Measured roof forms', 'lidar-roof-forms', 'addLidarRoofForms');
flush();
closeSync(file);
if (uvFile !== null) closeSync(uvFile);
closeSync(apertureFile);
console.error(paneCount + " source-registered windows");
writeFileSync(outArg + '.json', JSON.stringify({materials, houseKeys, totals}));
