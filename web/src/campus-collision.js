import { CampusReader } from './campus-codec.js';

const STEP = 0.55,
  SLOPE = 0.45,
  EPS = 1e-7;
function segDist2(px, pz, ax, az, bx, bz) {
  const dx = bx - ax,
    dz = bz - az,
    len = dx * dx + dz * dz;
  const t = len ? Math.max(0, Math.min(1, ((px - ax) * dx + (pz - az) * dz) / len)) : 0;
  return (px - ax - t * dx) ** 2 + (pz - az - t * dz) ** 2;
}
function inProjected(x, z, a, b, c, points) {
  const e0 =
    (points[b] - points[a]) * (z - points[a + 2]) - (points[b + 2] - points[a + 2]) * (x - points[a]);
  const e1 =
    (points[c] - points[b]) * (z - points[b + 2]) - (points[c + 2] - points[b + 2]) * (x - points[b]);
  const e2 =
    (points[a] - points[c]) * (z - points[c + 2]) - (points[a + 2] - points[c + 2]) * (x - points[c]);
  return (e0 >= -EPS && e1 >= -EPS && e2 >= -EPS) || (e0 <= EPS && e1 <= EPS && e2 <= EPS);
}
function circleOnSlice(x, z, r, lo, hi, a, b, c, points, slice) {
  // Clip each triangle edge to the player's vertical band. Distances are measured
  // in plan, preserving walkable openings beneath arches and overhangs.
  let n = 0;
  function edge(i, j) {
    const y = points[i + 1],
      dy = points[j + 1] - y;
    if (y >= lo && y <= hi) {
      slice[n++] = points[i];
      slice[n++] = points[i + 2];
    }
    if (!dy) return;
    for (let side = 0; side < 2; side++) {
      const k = ((side ? hi : lo) - y) / dy;
      if (k > 0 && k < 1) {
        slice[n++] = points[i] + k * (points[j] - points[i]);
        slice[n++] = points[i + 2] + k * (points[j + 2] - points[i + 2]);
      }
    }
  }
  edge(a, b);
  edge(b, c);
  edge(c, a);
  if (!n) return false;
  // Pairwise chords also cover a degenerate, perfectly vertical wall.
  for (let i = 0; i < n; i += 2)
    for (let j = i; j < n; j += 2) {
      if (segDist2(x, z, slice[i], slice[i + 1], slice[j], slice[j + 1]) < r * r) return true;
    }
  if (!inProjected(x, z, a, b, c, points)) return false;
  const ux = points[b] - points[a],
    uz = points[b + 2] - points[a + 2],
    vx = points[c] - points[a],
    vz = points[c + 2] - points[a + 2];
  const det = ux * vz - uz * vx;
  if (Math.abs(det) < EPS) return false;
  const u = ((x - points[a]) * vz - (z - points[a + 2]) * vx) / det,
    v = (ux * (z - points[a + 2]) - uz * (x - points[a])) / det;
  const y = points[a + 1] + u * (points[b + 1] - points[a + 1]) + v * (points[c + 1] - points[a + 1]);
  return y >= lo && y <= hi;
}
function firstRoot(a, b, c, limit) {
  if (c <= 0) return 0;
  const d = b * b - a * c;
  if (a < EPS || b >= 0 || d < 0) return Infinity;
  const t = c / (-b + Math.sqrt(d));
  return t <= limit ? t : Infinity;
}

export function decodeCampusCollision(bytes) {
  const rd = new CampusReader(bytes, 'BWC3');
  const nv = rd.u32(),
    nt = rd.u32(),
    nr = rd.u32(),
    cell = rd.u32() / 100,
    gx = rd.i32(),
    gz = rd.i32();
  rd.i32();
  const width = rd.u32(),
    height = rd.u32();
  if (nv > 2e6 || nt > 2e6 || nr > 9e6 || !width || !height || width * height > 1e6 || !cell)
    throw new Error('Invalid campus collision inventory.');
  const positions = rd.deltas(nv * 3, Int32Array),
    p = new Float32Array(nv * 3);
  for (let i = 0; i < nv; i++) {
    p[i * 3] = positions[i] / 100;
    p[i * 3 + 1] = positions[i + nv] / 100;
    p[i * 3 + 2] = positions[i + 2 * nv] / 100;
  }
  const idx = rd.deltas(nt * 3, Uint32Array),
    starts = rd.deltas(width * height + 1, Uint32Array);
  const refs = rd.deltas(nr, Uint32Array),
    kinds = rd.array(Uint8Array, nt);
  rd.finish();
  const normal = new Float32Array(nt * 3),
    limits = new Float32Array(nt * 2),
    seen = new Uint32Array(nt);
  const slices = new Float64Array(18);
  let epoch = 0;
  for (let i = 0; i < nt; i++) {
    const a = 3 * idx[3 * i],
      b = 3 * idx[3 * i + 1],
      c = 3 * idx[3 * i + 2];
    const x = p[b] - p[a],
      y = p[b + 1] - p[a + 1],
      z = p[b + 2] - p[a + 2],
      u = p[c] - p[a],
      v = p[c + 1] - p[a + 1],
      w = p[c + 2] - p[a + 2];
    const nx = y * w - z * v,
      ny = z * u - x * w,
      nz = x * v - y * u,
      mag = Math.sqrt(nx * nx + ny * ny + nz * nz) || 1;
    normal[3 * i] = nx / mag;
    normal[3 * i + 1] = ny / mag;
    normal[3 * i + 2] = nz / mag;
    limits[2 * i] = Math.min(p[a + 1], p[b + 1], p[c + 1]);
    limits[2 * i + 1] = Math.max(p[a + 1], p[b + 1], p[c + 1]);
  }
  function visit(x0, z0, x1, z1, fn) {
    epoch = (epoch + 1) >>> 0;
    if (!epoch) {
      seen.fill(0);
      epoch = 1;
    }
    const l = Math.max(0, Math.floor(x0 / cell) - gx),
      r = Math.min(width - 1, Math.floor(x1 / cell) - gx);
    const t = Math.max(0, Math.floor(z0 / cell) - gz),
      b = Math.min(height - 1, Math.floor(z1 / cell) - gz);
    for (let z = t; z <= b; z++)
      for (let x = l; x <= r; x++) {
        const g = z * width + x;
        for (let k = starts[g]; k < starts[g + 1]; k++) {
          const i = refs[k];
          if (seen[i] === epoch) continue;
          seen[i] = epoch;
          if (fn(i) === false) return false;
        }
      }
    return true;
  }
  function groundAt(x, z, nearY = 0) {
    let y = 0;
    const ceiling = nearY + STEP;
    visit(x, z, x, z, (i) => {
      const k = 3 * i,
        ny = normal[k + 1];
      if (kinds[i] === 2 || Math.abs(ny) < SLOPE || limits[2 * i] > ceiling || limits[2 * i + 1] < y) return;
      const a = idx[k] * 3,
        b = idx[k + 1] * 3,
        c = idx[k + 2] * 3;
      if (inProjected(x, z, a, b, c, p)) {
        const top = p[a + 1] - (normal[k] * (x - p[a]) + normal[k + 2] * (z - p[a + 2])) / ny;
        if (top <= ceiling + 0.006 && top > y) y = top;
      }
    });
    return y;
  }
  function canMove(x, z, footY = 0, radius = 0.28) {
    if (!Number.isFinite(x + z + footY + radius) || x < -926 || x > 590 || z < -1521 || z > 732) return false;
    const r = Math.max(0.04, radius),
      lo = footY + STEP + 0.015,
      hi = footY + 1.7;
    let water = false,
      paving = false;
    const open = visit(x - r, z - r, x + r, z + r, (i) => {
      const k = 3 * i,
        kind = kinds[i];
      if (kind === 1) return;
      const a = idx[k] * 3,
        b = idx[k + 1] * 3,
        c = idx[k + 2] * 3;
      if (kind) {
        if (inProjected(x, z, a, b, c, p)) {
          if (kind === 2) water = true;
          else paving = true;
        }
        return;
      }
      if (normal[k + 1] >= SLOPE || limits[2 * i + 1] < lo || limits[2 * i] > hi) return;
      if (circleOnSlice(x, z, r, lo, hi, a, b, c, p, slices)) return false;
    });
    return open && (!water || paving || footY > 1.2);
  }

  // Sweep an optional-radius sphere against both faces, the three finite edge
  // cylinders and the vertices. Returns normalized time along the segment.
  function traceSegment(x, y, z, ex, ey, ez, radius = 0) {
    const r = Math.max(0, radius),
      dx = ex - x,
      dy = ey - y,
      dz = ez - z,
      ds = dx * dx + dy * dy + dz * dz;
    let hit = Infinity;
    if (y < r - EPS) hit = 0;
    else if (ey < r && dy < 0) hit = (r - y) / dy;
    const low = Math.min(y, ey) - r,
      high = Math.max(y, ey) + r;
    visit(Math.min(x, ex) - r, Math.min(z, ez) - r, Math.max(x, ex) + r, Math.max(z, ez) + r, (i) => {
      if (limits[2 * i + 1] < low || limits[2 * i] > high || kinds[i] === 2) return;
      const k = 3 * i,
        a = 3 * idx[k],
        b = 3 * idx[k + 1],
        c = 3 * idx[k + 2],
        nx = normal[k],
        ny = normal[k + 1],
        nz = normal[k + 2];
      const dist = (x - p[a]) * nx + (y - p[a + 1]) * ny + (z - p[a + 2]) * nz,
        rate = dx * nx + dy * ny + dz * nz;
      if (Math.abs(dist) > r && Math.abs(dist + rate) > r && Math.sign(dist) === Math.sign(dist + rate))
        return;
      const sign = dist >= 0 ? 1 : -1;
      const t = Math.abs(dist) <= r ? 0 : (sign * r - dist) / rate;
      if (t >= 0 && t <= Math.min(1, hit)) {
        const gap = dist + t * rate;
        const qx = x + t * dx - gap * nx,
          qy = y + t * dy - gap * ny,
          qz = z + t * dz - gap * nz;
        function edgeSign(s, e) {
          const ux = p[e] - p[s],
            uy = p[e + 1] - p[s + 1],
            uz = p[e + 2] - p[s + 2];
          const vx = qx - p[s],
            vy = qy - p[s + 1],
            vz = qz - p[s + 2];
          return nx * (uy * vz - uz * vy) + ny * (uz * vx - ux * vz) + nz * (ux * vy - uy * vx);
        }
        if (edgeSign(a, b) >= -EPS && edgeSign(b, c) >= -EPS && edgeSign(c, a) >= -EPS) hit = t;
      }
      if (!r || hit === 0) return;
      function edge(s, e) {
        const ax = x - p[s],
          ay = y - p[s + 1],
          az = z - p[s + 2];
        const vx = p[e] - p[s],
          vy = p[e + 1] - p[s + 1],
          vz = p[e + 2] - p[s + 2],
          vv = vx * vx + vy * vy + vz * vz;
        const dd = ax * dx + ay * dy + az * dz,
          d2 = ax * ax + ay * ay + az * az - r * r;
        hit = Math.min(hit, firstRoot(ds, dd, d2, Math.min(1, hit)));
        if (vv < EPS) return;
        const s0 = (ax * vx + ay * vy + az * vz) / vv,
          sd = (dx * vx + dy * vy + dz * vz) / vv;
        const et = firstRoot(ds - sd * sd * vv, dd - s0 * sd * vv, d2 - s0 * s0 * vv, Math.min(1, hit));
        if (Number.isFinite(et) && s0 + et * sd >= 0 && s0 + et * sd <= 1) hit = Math.min(hit, et);
      }
      edge(a, b);
      edge(b, c);
      edge(c, a);
    });
    return Number.isFinite(hit) ? hit : null;
  }
  return { groundAt, canMove, traceSegment };
}
