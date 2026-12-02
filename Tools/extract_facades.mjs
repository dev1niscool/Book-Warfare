// Evaluate the first-party walkthrough's mesh builders with a local file-only loader.
// There is no browser, graphics driver, package installation, or network access.
import { readFileSync, writeFileSync, openSync, closeSync, writeSync } from 'node:fs';
import { resolve, sep } from 'node:path';
import { pathToFileURL, fileURLToPath } from 'node:url';

const [rootArg, outArg] = process.argv.slice(2);
const root = resolve(rootArg);
const moduleAt = (name) => import(pathToFileURL(resolve(root, name)).href);
const T = await moduleAt('vendor/three.module.min.js');
const source = JSON.parse(readFileSync(resolve(root, 'assets/world.json')));
const {windowLayout} = await moduleAt('src/window-layouts.js');
const apertureFile = openSync(outArg + '.panes', 'w');
let paneCount = 0;
const materials = [''];
const names = new Map([['', 0]]);
const totals = {};
const file = openSync(outArg, 'w');
const batch = Buffer.alloc(44 * 8192);
let cursor = 0;
function flush() {
  if (cursor) writeSync(file, batch, 0, cursor);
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
function materialId(name) {
  if (!names.has(name)) { names.set(name, materials.length); materials.push(name); }
  return names.get(name);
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
    const texId = materialId(mesh.material.map?.userData.source || '');
    const matFile = mesh.material.map?.userData.source ?? '';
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
        let U = 0, V = 0;
        for (let j = 0; j < 3; j++) {
          const n = idx ? idx.getX(i + j) : i + j;
          vect[j].fromBufferAttribute(p, n).applyMatrix4(model);
          if (uv) { U += uv.getX(n); V += uv.getY(n); }
          if (!j) {
            color.copy(mesh.material.color || vertex.setRGB(1,1,1)).multiply(perInstance);
            if (vc) color.multiply(vertex.fromBufferAttribute(vc, n));
          }
        }
        const area2 = ab.subVectors(vect[1], vect[0]).cross(ac.subVectors(vect[2], vect[0])).length();
        // Omit sub-centimetre ornaments and duplicate underside detail at sport viewing distances.
        if (area2 < (layer === 'Yard fences and gates' ? .075 : .048)) continue;
        if (layout && area2 > 3) apertures(vect, uv, [0,1,2].map(j => idx ? idx.getX(i+j) : i+j), layout);
        if (cursor === batch.length) flush();
        let off = cursor;
        for (const pt of vect) {
          for (const value of [pt.x, pt.z, pt.y]) { batch.writeFloatLE(value, off); off += 4; }
        }
        batch.writeUInt16LE(texId, cursor + 36);
        color.convertLinearToSRGB();
        [color.r,color.g,color.b].forEach((v,j) => batch[cursor + 38 + j] = Math.max(0,Math.min(255,Math.round(v*255))));
        batch[cursor + 41] = solid && area2 >= .72 ? 1 : 0;
        batch[cursor + 42] = Math.floor((U / 3 - Math.floor(U / 3)) * 256);
        batch[cursor + 43] = Math.floor((1 - V / 3 - Math.floor(1 - V / 3)) * 256);
        cursor += 44; written++;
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
closeSync(apertureFile);
console.error(paneCount + " source-registered windows");
writeFileSync(outArg + '.json', JSON.stringify({materials, totals}));
