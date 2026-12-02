import * as THREE from 'three';
import { mergeGeometries } from 'three/addons/utils/BufferGeometryUtils.js';
import { CampusReader } from './campus-codec.js';

const tau = Math.PI * 2;
const chroma = (rgb) => new THREE.Color(rgb);
function painted(geometry, color) {
  const c = chroma(color),
    count = geometry.getAttribute('position').count,
    colors = new Float32Array(count * 3);
  for (let i = 0; i < count; i++) c.toArray(colors, 3 * i);
  geometry.setAttribute('color', new THREE.BufferAttribute(colors, 3));
  return geometry;
}
function rod(a, b, r1, r2, rgb, segments = 7) {
  const begin = new THREE.Vector3(...a),
    end = new THREE.Vector3(...b),
    delta = end.clone().sub(begin),
    mid = begin.addScaledVector(delta, 0.5);
  const g = new THREE.CylinderGeometry(r2, r1, delta.length(), segments, 1);
  g.applyQuaternion(new THREE.Quaternion().setFromUnitVectors(new THREE.Vector3(0, 1, 0), delta.normalize()));
  g.translate(mid.x, mid.y, mid.z);
  return painted(g.toNonIndexed(), rgb);
}
function egg(x, y, z, w, h, d, rgb) {
  const g = new THREE.SphereGeometry(1, 9, 6)
    .toNonIndexed()
    .scale(w / 2, h / 2, d / 2)
    .translate(x, y, z);
  return painted(g, rgb);
}
function packed(parts) {
  for (const p of parts) p.deleteAttribute('uv');
  const g = mergeGeometries(parts);
  parts.forEach((p) => p.dispose());
  return g;
}
function tree(kind, detailed) {
  const greens = [0x678155, 0x78905a, 0x5d8058, 0x859653, 0x50776a];
  const base = chroma(greens[kind]),
    parts = [];
  if (kind === 4) {
    for (let i = 0; i < (detailed ? 4 : 2); i++) {
      const step = detailed ? 0.12 : 0.24;
      parts.push(
        rod(
          [0, 0.26 + step * i, 0],
          [0, Math.min(1.02, 0.66 + step * i), 0],
          1 - 0.19 * i,
          0,
          greens[kind],
          detailed ? 11 : 7
        )
      );
    }
    return packed(parts);
  }
  const lobes = detailed
    ? [
        [0, 0.77, 0, 0.61, 0.24, 0.65],
        [-0.4, 0.63, 0.19, 0.6, 0.22, 0.65],
        [0.39, 0.67, 0.15, 0.58, 0.22, 0.6],
        [0.17, 0.61, -0.43, 0.68, 0.23, 0.56],
        [-0.23, 0.6, -0.38, 0.58, 0.18, 0.53],
        [0.07, 0.49, 0.31, 0.55, 0.19, 0.56],
        [0.1, 0.85, -0.13, 0.44, 0.15, 0.42],
      ]
    : [[0, 0.66, 0, 0.96, 0.35, 0.92]];
  for (const [n, [x, y, z, w, h, d]] of lobes.entries()) {
    const g = new THREE.IcosahedronGeometry(1, 1);
    const p = g.attributes.position,
      norm = g.attributes.normal;
    const colors = new Float32Array(p.count * 3);
    for (let i = 0; i < p.count; i++) {
      const ax = p.getX(i),
        ay = p.getY(i),
        az = p.getZ(i),
        r = 1 + 0.075 * Math.sin(8 * ax + 5 * ay + n) * Math.cos(7 * az - 3 * ay);
      const lift = 0.73 + (0.22 * (ay + 1)) / 2 + 0.12 * Math.cos(9 * ax + 4 * az + n) + n * 0.008;
      // Normalize after nonuniform world instance scaling through Three's normal matrix.
      p.setXYZ(i, x + ax * w * r, y + ay * h * r, z + az * d * r);
      norm.setXYZ(i, ax / w, ay / h, az / d);
      colors[i * 3] = base.r * lift;
      colors[i * 3 + 1] = base.g * lift;
      colors[i * 3 + 2] = base.b * lift;
    }
    g.setAttribute('color', new THREE.BufferAttribute(colors, 3));
    parts.push(g);
  }
  return packed(parts);
}
function lamp(kind, heads) {
  const iron = 0x454d46,
    silver = 0x9a9fa2,
    opal = 0xe6dbbb,
    parts = [];
  const shaft = (a, b, r, c = iron) => parts.push(rod(a, b, r, r, c, 8));
  const oval = (x, y, z, w, h, d, c) => parts.push(egg(x, y, z, w, h, d, c));
  const height = kind === 0 ? 7.29 : kind === 1 ? 3.48 : 6.91,
    metal = kind === 0 ? silver : iron;
  shaft([0, 0, 0], [0, height, 0], kind === 0 ? 0.081 : 0.069, metal);
  shaft([0, 0, 0], [0, 0.41, 0], 0.15, metal);
  if (kind === 1) {
    shaft([0, 0.4, 0], [0, 0.63, 0], 0.109);
    for (let i = 0; i < heads; i++) {
      const x = heads === 1 ? 0 : i ? -0.49 : 0.49;
      if (x) shaft([0, 3.16, 0], [x, 3.45, 0], 0.047);
      oval(x, 3.57, 0, 0.28, 0.19, 0.27, iron);
      oval(x, 3.87, 0, 0.39, 0.53, 0.39, opal);
      oval(x, 4.11, 0, 0.26, 0.1, 0.26, iron);
      shaft([x, 4.13, 0], [x, 4.24, 0], 0.025);
    }
  } else if (kind === 0) {
    for (let i = 0; i < heads; i++) {
      const dir = i ? -1 : 1;
      shaft([0, 7.15, 0], [dir * 1.16, 7.97, 0], 0.04, silver);
      shaft([dir * 1.16, 7.97, 0], [dir * 2.05, 8.02, 0], 0.035, silver);
      oval(dir * 2.05, 8.02, 0, 0.89, 0.2, 0.37, silver);
      oval(dir * 2.05, 7.94, 0, 0.62, 0.13, 0.29, opal);
    }
  } else {
    shaft([0, 6.62, 0], [1.63, 6.62, 0], 0.04);
    shaft([0, 6.11, 0], [0.7, 6.62, 0], 0.022);
    shaft([1.63, 6.62, 0], [1.63, 6.27, 0], 0.04);
    oval(1.63, 6.22, 0, 0.47, 0.25, 0.47, iron);
    oval(1.63, 6.06, 0, 0.37, 0.34, 0.37, opal);
  }
  return packed(parts);
}
export function makeLandscape(bytes, scene) {
  const rd = new CampusReader(bytes, 'BWF2');
  const treeCount = rd.u32(),
    lampCount = rd.u32();
  const data = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  const groups = new Map(),
    trunkGrid = new Map();
  function add(x, z, record) {
    const k = Math.floor(x / 120) + ',' + Math.floor(z / 120);
    if (!groups.has(k)) groups.set(k, []);
    groups.get(k).push(record);
  }
  function trunk(x, z, r, h) {
    const k = Math.floor(x / 6) + ',' + Math.floor(z / 6);
    if (!trunkGrid.has(k)) trunkGrid.set(k, []);
    trunkGrid.get(k).push([x, z, r, h]);
  }
  for (let i = 0; i < treeCount; i++) {
    const a = rd.at;
    rd.at += 16;
    const x = data.getInt32(a, true) / 100,
      z = data.getInt32(a + 4, true) / 100,
      h = data.getUint16(a + 8, true) / 100;
    const r = data.getUint16(a + 10, true) / 100,
      t = data.getUint16(a + 12, true) / 100,
      k = data.getUint8(a + 14),
      seed = data.getUint8(a + 15);
    add(x, z, { x, z, h, r, t, k, yaw: (seed / 256) * tau });
    trunk(x, z, Math.min(0.57, Math.max(0.04, t * 0.8)), h * 0.57);
  }
  for (let i = 0; i < lampCount; i++) {
    const a = rd.at;
    rd.at += 12;
    const x = data.getInt32(a, true) / 100,
      z = data.getInt32(a + 4, true) / 100,
      yaw = (-data.getInt16(a + 8, true) * Math.PI) / 180;
    const k = data.getUint8(a + 10),
      heads = data.getUint8(a + 11);
    add(x, z, { x, z, k, heads, yaw });
    trunk(x, z, 0.075, k === 1 ? 3.5 : 6.7);
  }
  rd.finish();
  const mat = new THREE.MeshLambertMaterial({ vertexColors: true });
  const stemGeom = painted(new THREE.CylinderGeometry(1, 1.13, 1, 7), 0x6b5844);
  const templates = [stemGeom],
    farTemplate = [],
    nearTemplate = [],
    lampMap = new Map(),
    trees = [];
  for (let k = 0; k < 5; k++) {
    nearTemplate[k] = templates.push(tree(k, true)) - 1;
    farTemplate[k] = templates.push(tree(k, false)) - 1;
  }
  const group = new THREE.Group();
  group.name = 'Cambridge tree inventory and street lights';
  scene.add(group);
  const shadeCanvas = document.createElement('canvas');
  shadeCanvas.width = shadeCanvas.height = 48;
  const ctx = shadeCanvas.getContext('2d');
  const grad = ctx.createRadialGradient(24, 24, 1, 24, 24, 24);
  grad.addColorStop(0, 'rgba(52,54,45,.40)');
  grad.addColorStop(0.5, 'rgba(52,54,45,.25)');
  grad.addColorStop(1, 'rgba(52,54,45,0)');
  ctx.fillStyle = grad;
  ctx.fillRect(0, 0, 48, 48);
  const shadeTex = new THREE.CanvasTexture(shadeCanvas);
  shadeTex.colorSpace = THREE.SRGBColorSpace;
  const shadeMat = new THREE.MeshBasicMaterial({ map: shadeTex, transparent: true, depthWrite: false });
  const shadeGeom = new THREE.PlaneGeometry(1, 1).rotateX(-Math.PI / 2);
  const obj = new THREE.Object3D();
  function mesh(key, transforms, layer, parent) {
    const shade = key === -1,
      m = new THREE.InstancedMesh(
        shade ? shadeGeom : templates[key],
        shade ? shadeMat : mat,
        transforms.length
      );
    for (let i = 0; i < transforms.length; i++) {
      const [x, y, z, sx, sy, sz, angle] = transforms[i];
      obj.position.set(x, y, z);
      obj.scale.set(sx, sy, sz);
      obj.rotation.set(0, angle, 0);
      obj.updateMatrix();
      m.setMatrixAt(i, obj.matrix);
    }
    m.computeBoundingSphere();
    m.renderOrder = shade ? 1 : 0;
    parent.add(m);
    layer.push(m);
  }
  for (const [key, records] of groups) {
    const [tx, tz] = key.split(',').map(Number),
      layers = { near: [], far: [], both: [], x: tx * 120 + 60, z: tz * 120 + 60 };
    trees.push(layers);
    const bins = new Map();
    const put = (key, tr) => {
      if (!bins.has(key)) bins.set(key, []);
      bins.get(key).push(tr);
    };
    for (const v of records) {
      if (v.heads) {
        const k = v.k + ':' + v.heads;
        if (!lampMap.has(k)) lampMap.set(k, templates.push(lamp(v.k, v.heads)) - 1);
        put(lampMap.get(k), [v.x, 0, v.z, 1, 1, 1, v.yaw]);
      } else {
        put(0, [v.x, v.h * 0.285, v.z, v.t, v.h * 0.57, v.t, v.yaw]);
        const crown = [v.x, 0, v.z, v.r, v.h, v.r, v.yaw];
        put(nearTemplate[v.k], crown);
        put(farTemplate[v.k], crown);
        put(-1, [v.x + 0.18 * v.r, 0.175, v.z + 0.14 * v.r, 1.85 * v.r, 1, 1.6 * v.r, v.yaw]);
      }
    }
    for (const [key, batch] of bins)
      mesh(
        key,
        batch,
        nearTemplate.includes(key) || key === -1
          ? layers.near
          : farTemplate.includes(key)
            ? layers.far
            : layers.both,
        group
      );
  }
  function nearTrunks(x, z, r, fn) {
    for (let i = Math.floor((x - r - 0.65) / 6); i <= Math.floor((x + r + 0.65) / 6); i++)
      for (let j = Math.floor((z - r - 0.65) / 6); j <= Math.floor((z + r + 0.65) / 6); j++)
        for (const t of trunkGrid.get(i + ',' + j) || []) if (fn(t)) return true;
    return false;
  }
  // Ink passes through the leafy crowns, while the solid trunk or lamp shaft
  // stops it. Intersect the finite vertical shaft with the swept horizontal disc.
  function traceTrunks(x, y, z, ex, ey, ez, r = 0) {
    const dx = ex - x,
      dy = ey - y,
      dz = ez - z,
      span = dx * dx + dz * dz,
      pad = r + 0.65;
    const minI = Math.floor((Math.min(x, ex) - pad) / 6),
      maxI = Math.floor((Math.max(x, ex) + pad) / 6);
    const minJ = Math.floor((Math.min(z, ez) - pad) / 6),
      maxJ = Math.floor((Math.max(z, ez) + pad) / 6);
    let hit = Infinity;
    for (let i = minI; i <= maxI; i++)
      for (let j = minJ; j <= maxJ; j++) {
        const trunks = trunkGrid.get(i + ',' + j);
        if (!trunks) continue;
        for (const [cx, cz, shaftRadius, height] of trunks) {
          let low = 0,
            high = Math.min(hit, 1);
          if (dy) {
            const bottom = (-r - y) / dy,
              top = (height + r - y) / dy;
            low = Math.max(low, Math.min(bottom, top));
            high = Math.min(high, Math.max(bottom, top));
          } else if (y < -r || y > height + r) continue;
          if (low > high) continue;
          const ox = x - cx,
            oz = z - cz,
            radius = r + shaftRadius,
            dist = ox * ox + oz * oz - radius * radius;
          if (span) {
            const dot = ox * dx + oz * dz,
              disc = dot * dot - span * dist;
            if (disc < 0) continue;
            const root = Math.sqrt(disc);
            low = Math.max(low, (-dot - root) / span);
            high = Math.min(high, (-dot + root) / span);
          } else if (dist > 0) continue;
          if (low <= high) hit = low;
        }
      }
    return Number.isFinite(hit) ? hit : null;
  }
  return {
    traceTrunks,
    update(x, z) {
      for (const tile of trees) {
        const d = Math.hypot(x - tile.x, z - tile.z);
        for (const m of tile.near) m.visible = d < 135;
        for (const m of tile.far) m.visible = d >= 135 && d < 530;
        for (const m of tile.both) m.visible = d < 410;
      }
    },
    blocked(x, z, foot, r) {
      return nearTrunks(x, z, r, (t) => foot < t[3] && Math.hypot(x - t[0], z - t[1]) < r + t[2]);
    },
    dispose() {
      scene.remove(group);
      group.traverse((m) => {
        if (m.isInstancedMesh) m.dispose();
      });
      templates.forEach((g) => g.dispose());
      shadeGeom.dispose();
      shadeTex.dispose();
      shadeMat.dispose();
      mat.dispose();
    },
  };
}
