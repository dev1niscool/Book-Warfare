import * as T from 'three';

const TAU = Math.PI * 2;
const clubs = [
  { cover: '#922f42', light: '#d65c61', shadow: '#561b35', ink: 0xc28bff, title: 'RIVER' },
  { cover: '#244e75', light: '#4aa5c4', shadow: '#17334f', ink: 0x68e5fa, title: 'QUAD' },
];
const gold = '#e6b765',
  pale = '#fff0ad',
  dark = '#251f35',
  ivory = '#f8e5b8';
const neutralUV = [1018, 636, 1, 1];
const clamp = (v, min, max) => Math.max(min, Math.min(max, v));
const wrap = (a) => Math.atan2(Math.sin(a), Math.cos(a));
const xyz = (x, y, z) => new T.Vector3(x, y, z);

function teamMark(c, x, y, size, team) {
  c.save();
  c.translate(x, y);
  c.scale(size, size);
  c.lineWidth = 0.085;
  c.lineCap = 'round';
  if (team === 0) {
    for (const row of [-0.15, 0.12]) {
      c.beginPath();
      c.moveTo(-0.5, row + 0.07);
      c.bezierCurveTo(-0.02, row - 0.42, 0.02, row + 0.37, 0.5, row - 0.06);
      c.stroke();
    }
  } else {
    for (const i of [-1, 1])
      for (const j of [-1, 1]) c.fillRect(i * 0.235 - 0.135, j * 0.235 - 0.135, 0.27, 0.27);
  }
  c.restore();
}

function bookTexture(team) {
  const canvas = document.createElement('canvas');
  canvas.width = 1024;
  canvas.height = 640;
  const c = canvas.getContext('2d'),
    club = clubs[team];
  c.fillStyle = 'white';
  c.fillRect(0, 0, 1024, 640);
  const cover = c.createLinearGradient(0, 0, 405, 540);
  cover.addColorStop(0, club.light);
  cover.addColorStop(0.18, club.cover);
  cover.addColorStop(1, club.shadow);
  c.fillStyle = cover;
  c.fillRect(0, 0, 400, 540);
  let seed = 6101 + team;
  const random = () => (seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0) / 4294967296;
  for (let i = 0; i < 12500; i++) {
    const x = random() * 400,
      y = random() * 540;
    c.fillStyle = random() > 0.48 ? 'rgba(255,244,207,.085)' : 'rgba(13,8,29,.13)';
    c.fillRect(x, y, random() * 2.5 + 0.5, random() * 1.4 + 0.6);
  }
  c.strokeStyle = '#e9bc77';
  c.fillStyle = '#f7d896';
  for (const inset of [17, 22, 35]) {
    c.lineWidth = inset === 22 ? 3 : 1.5;
    c.strokeRect(inset, inset, 400 - inset * 2, 540 - inset * 2);
  }
  for (const sx of [-1, 1])
    for (const sy of [-1, 1]) {
      c.save();
      c.translate(sx < 0 ? 36 : 364, sy < 0 ? 36 : 504);
      c.scale(-sx, -sy);
      c.beginPath();
      c.moveTo(2, 3);
      c.quadraticCurveTo(51, 5, 47, 28);
      c.quadraticCurveTo(24, 23, 24, 48);
      c.quadraticCurveTo(15, 33, 3, 48);
      c.stroke();
      c.beginPath();
      c.moveTo(8, 8);
      c.lineTo(23, 12);
      c.lineTo(12, 22);
      c.closePath();
      c.fill();
      c.restore();
    }
  c.textAlign = 'center';
  c.fillStyle = '#f7db99';
  c.strokeStyle = '#dfb476';
  c.font = '21px Georgia, serif';
  c.fillText('EX LIBRIS', 200, 102);
  c.font = 'bold 38px Georgia, serif';
  c.fillText(club.title, 200, 160);
  c.lineWidth = 2;
  for (const radius of [61, 72]) {
    c.beginPath();
    c.arc(200, 272, radius, 0, TAU);
    c.stroke();
  }
  for (let i = 0; i < 36; i++) {
    const a = (i * TAU) / 36,
      span = i % 3 === 0 ? 15 : 8;
    c.beginPath();
    c.moveTo(200 + 76 * Math.cos(a), 272 + 76 * Math.sin(a));
    c.lineTo(200 + (76 + span) * Math.cos(a), 272 + (76 + span) * Math.sin(a));
    c.stroke();
  }
  teamMark(c, 200, 273, 88, team);
  c.font = 'italic 21px Georgia, serif';
  c.fillText('Bibliotheca', 200, 423);
  c.font = '14px Georgia, serif';
  c.fillText('A.D.  MDCXXXVI', 200, 455);
  const page = c.createLinearGradient(420, 0, 816, 485);
  page.addColorStop(0, '#cdb483');
  page.addColorStop(0.13, '#f9e3ad');
  page.addColorStop(0.6, '#fff1c8');
  page.addColorStop(1, '#e7ce98');
  c.fillStyle = page;
  c.fillRect(420, 0, 396, 540);
  c.strokeStyle = '#b59258';
  c.lineWidth = 1;
  c.strokeRect(446, 27, 345, 485);
  c.fillStyle = club.cover;
  c.fillRect(445, 28, 346, 12);
  c.fillStyle = '#f6d998';
  c.fillRect(448, 32, 340, 2);
  c.fillStyle = club.cover;
  c.strokeStyle = club.cover;
  teamMark(c, 618, 141, 78, team);
  c.fillStyle = '#7d5c46';
  c.font = '15px Georgia, serif';
  c.fillText('F O L I O', 618, 69);
  for (const y of [86, 92, 436]) {
    c.beginPath();
    c.moveTo(479, y);
    c.lineTo(759, y);
    c.stroke();
  }
  c.fillStyle = '#4a3b3b';
  for (let row = 0; row < 6; row++) {
    let x = 475;
    const y = 317 + row * 16;
    while (x < 747) {
      const w = Math.min(16 + random() * 40, 747 - x);
      c.fillRect(x, y, w, 3.1);
      x += w + 6 + random() * 6;
    }
  }
  c.fillStyle = '#8b713f';
  c.font = 'italic 17px Georgia, serif';
  c.fillText(team === 0 ? 'flumen' : 'quadrivium', 618, 470);
  c.fillStyle = '#8c6847';
  c.font = '14px Georgia, serif';
  c.fillText('·  I  ·', 618, 498);
  const tex = new T.CanvasTexture(canvas);
  tex.colorSpace = T.SRGBColorSpace;
  tex.anisotropy = 4;
  return tex;
}

// Bake the small modeled components into a few shared draws per book.
function factory() {
  const saved = [],
    mats = [],
    textures = [];
  const box = new T.BoxGeometry(),
    sphere = new T.SphereGeometry(1, 14, 9),
    rod = new T.CylinderGeometry(1, 1, 1, 12);
  const cone = new T.ConeGeometry(1, 1, 12),
    plane = new T.PlaneGeometry();
  saved.push(box, sphere, rod, cone, plane);
  const tmp = new T.Object3D(),
    pt = new T.Vector3(),
    nr = new T.Vector3(),
    normal = new T.Matrix3();
  const bookMats = clubs.map((_, i) => {
    const map = bookTexture(i);
    textures.push(map);
    const m = new T.MeshStandardMaterial({
      map,
      vertexColors: true,
      side: T.DoubleSide,
      roughness: 0.72,
      metalness: 0.1,
    });
    mats.push(m);
    return m;
  });
  function batch() {
    const position = [],
      normals = [],
      uvs = [],
      colors = [];
    function put(
      geom,
      tint,
      at = [0, 0, 0],
      size = [1, 1, 1],
      rotation = [0, 0, 0],
      uv = neutralUV,
      quat = null
    ) {
      const pos = geom.attributes.position,
        n = geom.attributes.normal,
        uvs0 = geom.attributes.uv,
        idx = geom.index;
      tmp.position.fromArray(at);
      tmp.scale.fromArray(size);
      if (quat) tmp.quaternion.copy(quat);
      else tmp.rotation.set(...rotation);
      tmp.updateMatrix();
      normal.getNormalMatrix(tmp.matrix);
      const color = new T.Color(tint);
      for (let j = 0; j < (idx?.count ?? pos.count); j++) {
        const i = idx ? idx.getX(j) : j;
        pt.fromBufferAttribute(pos, i).applyMatrix4(tmp.matrix);
        nr.fromBufferAttribute(n, i).applyMatrix3(normal).normalize();
        position.push(pt.x, pt.y, pt.z);
        normals.push(nr.x, nr.y, nr.z);
        colors.push(color.r, color.g, color.b);
        uvs.push(
          (uv[0] + uv[2] * (uvs0?.getX(i) ?? 0.5)) / 1024,
          1 - (uv[1] + uv[3] * (1 - (uvs0?.getY(i) ?? 0.5))) / 640
        );
      }
    }
    function bar(a, b, r, tint) {
      const start = xyz(...a),
        end = xyz(...b),
        axis = end.clone().sub(start);
      const q = new T.Quaternion().setFromUnitVectors(xyz(0, 1, 0), axis.clone().normalize());
      put(rod, tint, start.lerp(end, 0.5).toArray(), [r, axis.length(), r], [0, 0, 0], neutralUV, q);
    }
    function face(vertices, tint) {
      const geom = new T.BufferGeometry();
      geom.setAttribute('position', new T.Float32BufferAttribute(vertices.flat(), 3));
      geom.computeVertexNormals();
      put(geom, tint);
      geom.dispose();
    }
    function finish() {
      const geom = new T.BufferGeometry();
      for (const [key, arr, n] of [
        ['position', position, 3],
        ['normal', normals, 3],
        ['uv', uvs, 2],
        ['color', colors, 3],
      ]) {
        geom.setAttribute(key, new T.Float32BufferAttribute(arr, n));
      }
      geom.computeBoundingSphere();
      saved.push(geom);
      return geom;
    }
    return { put, bar, face, finish };
  }
  function leaf(team, sign) {
    const b = batch(),
      s = sign,
      x = s * 0.225,
      cl = clubs[team];
    b.put(box, cl.cover, [x, 0, -0.048], [0.461, 0.756, 0.054]);
    b.put(box, '#e5c58d', [x, 0, -0.007], [0.437, 0.711, 0.066]);
    b.put(plane, 'white', [x, 0, 0.028], [0.432, 0.703, 1], [0, 0, 0], [423, 3, 389, 532]);
    b.put(plane, 'white', [x, 0, -0.076], [0.449, 0.745, 1], [0, Math.PI, 0], [3, 3, 394, 534]);
    for (const zz of [-0.029, -0.016, -0.003, 0.01]) {
      b.put(box, '#b6986c', [s * 0.443, -0.001, zz], [0.002, 0.702, 0.002]);
    }
    for (const y of [-0.35, 0.35])
      b.put(box, gold, [s * 0.42, y, -0.079], [0.05, 0.034, 0.014], [0, 0, s * (y > 0 ? 0.32 : -0.32)]);
    b.put(sphere, '#fff9d8', [s * 0.16, 0.066, 0.05], [0.085, 0.109, 0.051], [0, 0, -s * 0.14]);
    b.put(sphere, dark, [s * 0.148, 0.058, 0.095], [0.043, 0.069, 0.02]);
    b.put(sphere, '#fcfcdb', [s * 0.148 - 0.011, 0.082, 0.114], [0.015, 0.019, 0.006]);
    b.bar([s * 0.088, 0.165, 0.065], [s * 0.222, 0.187, 0.061], 0.011, cl.shadow);
    // Gilt leather corners protect the fore edge and give each club a visible
    // binding color even from the page side.
    b.put(box, cl.cover, [s * 0.444, 0, 0.022], [0.015, 0.72, 0.024]);
    for (const sy of [-1, 1]) {
      const x = s * 0.443,
        y = sy * 0.353;
      b.face(
        [
          [x, y, 0.04],
          [x - s * 0.095, y, 0.04],
          [x, y - sy * 0.078, 0.04],
        ],
        cl.cover
      );
      b.bar([x - s * 0.091, y - sy * 0.004, 0.042], [x - s * 0.003, y - sy * 0.075, 0.042], 0.004, gold);
    }
    const r = s * 0.322;
    b.face(
      [
        [r - 0.023, -0.31, 0.012],
        [r + 0.023, -0.31, 0.012],
        [r + 0.041, -0.493, 0.007],
        [r - 0.023, -0.31, 0.012],
        [r + 0.041, -0.493, 0.007],
        [r + 0.011, -0.466, 0.009],
        [r - 0.023, -0.31, 0.012],
        [r + 0.011, -0.466, 0.009],
        [r - 0.018, -0.491, 0.01],
      ],
      cl.light
    );
    return b.finish();
  }
  function wing(team, sign) {
    const b = batch(),
      s = sign,
      cl = clubs[team];
    // Each overlapping flight feather folds about its rachis; cream vanes catch light from either side.
    for (let i = 0; i < 5; i++) {
      const u = i / 4,
        ox = s * (0.02 + 0.15 * u),
        oy = -0.085 + 0.2 * u,
        oz = -0.018 * i;
      const tx = ox + s * (0.3 + 0.17 * u),
        ty = oy + 0.115 + 0.28 * u,
        tz = oz - 0.07;
      const mx = ox + (tx - ox) * 0.53,
        my = oy + (ty - oy) * 0.51,
        w = 0.054 - 0.01 * u;
      const a = [ox, oy, oz],
        tip = [tx, ty, tz],
        ridge = [mx, my, oz + 0.015],
        top = [mx - s * w * 0.4, my + w, oz - 0.008],
        bottom = [mx + s * w * 0.35, my - w, oz - 0.013];
      b.face([a, bottom, ridge, ridge, bottom, tip], i % 2 ? cl.cover : cl.light);
      b.face([a, ridge, top, top, ridge, tip], i > 2 ? '#f7dea0' : cl.light);
      b.bar(a, tip, 0.0037, gold);
    }
    return b.finish();
  }
  function spine(team) {
    const b = batch(),
      cl = clubs[team];
    b.put(rod, cl.shadow, [0, 0, -0.018], [0.054, 0.751, 0.052]);
    for (const y of [-0.34, -0.265, 0.245, 0.335]) b.put(rod, gold, [0, y, -0.018], [0.057, 0.025, 0.056]);
    return b.finish();
  }
  const body = clubs.map((_, team) => ({
    spine: spine(team),
    leaves: [leaf(team, -1), leaf(team, 1)],
    wings: [wing(team, -1), wing(team, 1)],
  }));
  function quill(team) {
    const b = batch(),
      cl = clubs[team];
    // Folded vanes have cut barbs along both edges and a curved, continuous gold rachis.
    const axis = (t) => [0.017 + 0.107 * t * t, 0.019 + 0.297 * t, -0.007 - 0.038 * t * t];
    for (let i = 0; i < 26; i++) {
      const t = i / 26,
        u = (i + 1) / 26,
        a = axis(t),
        tip = axis(u);
      for (const s of [-1, 1]) {
        const edge = (v) => {
          const p = axis(v),
            w = Math.pow(Math.sin(Math.PI * Math.pow(v, 0.91)), 0.73) * (s < 0 ? 0.043 : 0.065);
          const cut = i % 7 === 2 || i % 9 === 4 ? 0.64 : 1;
          return [p[0] + s * w * cut, p[1] + w * 0.62, p[2] - 0.011 - w * 0.26];
        };
        const edgeA = edge(t),
          edgeB = edge(u);
        const sheen = s < 0 ? ['#f2d7a2', '#f8e6bd', '#f4dca9'] : [cl.light, cl.cover, cl.light];
        b.face([a, edgeA, tip, edgeA, edgeB, tip], sheen[i % 3]);
      }
      b.bar(a, tip, 0.0033 * (1 - t * 0.75), pale);
    }
    b.bar([-0.009, -0.079, 0.009], axis(0.1), 0.0065, gold);
    b.put(rod, cl.shadow, [0.002, -0.042, 0.004], [0.01, 0.049, 0.01], [0, 0, -0.15]);
    for (const y of [-0.065, -0.021]) b.put(rod, gold, [0.002, y, 0.004], [0.011, 0.006, 0.011]);
    const nib = [-0.019, -0.124, 0.012],
      l = [-0.018, -0.066, 0.007],
      r = [0.003, -0.066, 0.007],
      mid = [-0.007, -0.079, 0.018];
    b.face([nib, l, mid, nib, mid, r, l, r, mid], gold);
    b.bar([-0.013, -0.106, 0.015], [-0.006, -0.074, 0.019], 0.0009, dark);
    b.put(sphere, dark, [-0.007, -0.079, 0.019], [0.0025, 0.003, 0.001]);
    return b.finish();
  }
  function vial(team) {
    const b = batch(),
      cl = clubs[team];
    b.put(sphere, cl.shadow, [0, 0, 0], [0.047, 0.047, 0.038]);
    b.put(rod, cl.cover, [0, -0.009, 0], [0.044, 0.041, 0.035]);
    b.put(rod, '#292234', [0, -0.032, 0], [0.039, 0.012, 0.033]);
    b.put(rod, gold, [0, -0.031, 0], [0.043, 0.004, 0.035]);
    b.put(rod, gold, [0, 0.041, 0], [0.023, 0.012, 0.021]);
    b.put(rod, dark, [0, 0.0475, 0], [0.017, 0.003, 0.015]);
    b.put(plane, 'white', [0, -0.007, 0.0355], [0.042, 0.045, 1], [0, 0, 0], [112, 145, 177, 256]);
    return b.finish();
  }
  const quills = clubs.map((_, i) => quill(i)),
    vials = clubs.map((_, i) => vial(i));
  const halo = new T.TorusGeometry(0.61, 0.011, 6, 56),
    haloM = new T.MeshBasicMaterial({ color: 0xffda79, transparent: true, opacity: 0.68, depthWrite: false });
  const glyph = new T.OctahedronGeometry(1);
  const glyphMat = new T.MeshStandardMaterial({
    color: 0xffc666,
    emissive: 0x35200b,
    roughness: 0.35,
    metalness: 0.28,
  });
  saved.push(halo, glyph);
  mats.push(haloM, glyphMat);
  function book(team) {
    const root = new T.Group(),
      bodyGroup = new T.Group(),
      style = body[team],
      mat = bookMats[team];
    const add = (parent, g) => {
      const mesh = new T.Mesh(g, mat);
      parent.add(mesh);
      return mesh;
    };
    root.add(bodyGroup);
    add(bodyGroup, style.spine);
    const leaves = style.leaves.map((g) => add(bodyGroup, g));
    const wings = style.wings.map((g, i) => {
      const m = add(bodyGroup, g);
      m.position.set((i ? 1 : -1) * 0.39, 0.015, -0.06);
      return m;
    });
    const tabs = [];
    for (let i = 0; i < 3; i++) {
      const tab = new T.Mesh(glyph, glyphMat);
      bodyGroup.add(tab);
      tab.scale.set(0.024, 0.044, 0.019);
      tab.position.set((i - 1) * 0.095, 0.394, -0.02);
      tabs.push(tab);
    }
    const shield = new T.Group();
    for (let i = 0; i < 2; i++) {
      const r = new T.Mesh(halo, haloM);
      r.rotation.set(Math.PI / 2, i * 0.68, i * 0.85);
      shield.add(r);
    }
    bodyGroup.add(shield);
    return { root, bodyGroup, leaves, wings, tabs, shield, team, pace: 0, initialized: false };
  }
  function gear(team) {
    const g = new T.Group(),
      quillMesh = new T.Mesh(quills[team], bookMats[team]),
      inkwell = new T.Mesh(vials[team], bookMats[team]);
    inkwell.position.set(-0.017, -0.172, 0.009);
    g.add(quillMesh, inkwell);
    return g;
  }
  return {
    book,
    gear,
    dispose() {
      for (const asset of [...saved, ...mats, ...textures]) asset.dispose();
    },
  };
}

function inkEffects(parent) {
  const orb = new T.SphereGeometry(1, 10, 7),
    paper = new T.BoxGeometry(1, 1, 0.09);
  const circle = new T.TorusGeometry(1, 0.027, 6, 44);
  const pearl = new T.MeshStandardMaterial({
    color: 0xffffff,
    roughness: 0.32,
    metalness: 0.08,
    emissive: 0x191127,
  });
  const flat = new T.MeshBasicMaterial({ color: 0xffffff, side: T.DoubleSide });
  const tmp = new T.Object3D(),
    direction = new T.Vector3(),
    up = xyz(0, 1, 0);
  function set(geometry, mat, count) {
    const mesh = new T.InstancedMesh(geometry, mat, count);
    mesh.count = 0;
    mesh.frustumCulled = false;
    mesh.instanceMatrix.setUsage(T.DynamicDrawUsage);
    parent.add(mesh);
    return mesh;
  }
  const boltTrail = [
    [0, 0.096],
    [0.21, 0.08],
    [0.43, 0.057],
    [0.63, 0.033],
  ];
  const drops = set(orb, pearl, 300),
    sheets = set(paper, flat, 160),
    rings = set(circle, flat, 48),
    bolts = set(orb, flat, 320);
  let live = [];
  const tints = clubs.map((c) => new T.Color(c.ink)),
    cream = new T.Color('#ffdda0'),
    white = new T.Color('#fff6cc');
  function burst(event, small = false) {
    const group = event.type;
    if (!['cast', 'wall', 'hit', 'kill', 'respawn', 'streak'].includes(group) || !Number.isFinite(event.x))
      return;
    const count = { cast: 4, wall: 7, hit: 12, kill: 24, respawn: 22, streak: 12 }[group];
    const team = event.team === 1 ? 1 : 0;
    const ageSeed = event.id * 17 + 0.25;
    function noise(i, axis) {
      const a = Math.sin((i * 2.394 + ageSeed + axis) * 18.137) * 1367.347;
      return a - Math.floor(a);
    }
    for (let i = 0; i < count; i++) {
      const a = noise(i, 1) * TAU,
        r = (0.48 + noise(i, 2) * (group === 'kill' ? 2.6 : 1.25)) * (small ? 0.34 : 1),
        upSpeed = 0.6 + noise(i, 3) * 2.4;
      const sheet =
        (group === 'kill' && i % 2 === 0) ||
        (group === 'hit' && i % 4 === 0) ||
        (group === 'respawn' && i % 3 === 0);
      const ttl = (group === 'cast' ? 0.14 : group === 'kill' ? 0.66 : 0.39) + noise(i, 4) * 0.29;
      live.push({
        kind: sheet ? 'paper' : 'drop',
        x: event.x,
        y: event.y,
        z: event.z,
        vx: Math.cos(a) * r,
        vy: group === 'cast' ? upSpeed * 0.36 : upSpeed,
        vz: Math.sin(a) * r,
        life: 0,
        ttl,
        size: (sheet ? 0.105 : 0.04) * (1 + noise(i, 5) * 0.55) * (small ? 0.34 : 1),
        spin: a,
        turn: noise(i, 6) * 6 - 3,
        tint: sheet ? (i % 4 === 0 ? cream : white) : tints[team],
      });
    }
    if (group === 'kill' || group === 'respawn' || group === 'hit') {
      live.push({
        kind: 'ring',
        x: event.x,
        y: event.y,
        z: event.z,
        life: 0,
        ttl: 0.41,
        size: group === 'hit' ? 0.48 : 0.96,
        tint: group === 'respawn' ? cream : tints[team],
      });
    }
    if (live.length > 300) live.splice(0, live.length - 300);
  }
  function add(mesh, tint) {
    if (mesh.count >= mesh.instanceMatrix.array.length / 16) return;
    tmp.updateMatrix();
    mesh.setMatrixAt(mesh.count, tmp.matrix);
    mesh.setColorAt(mesh.count, tint);
    mesh.count++;
  }
  function draw(projectiles, dt, time, camera, localId) {
    drops.count = sheets.count = rings.count = bolts.count = 0;
    for (let i = live.length - 1; i >= 0; i--) {
      const p = live[i];
      p.life += dt;
      const k = p.life / p.ttl;
      if (k >= 1) {
        live[i] = live[live.length - 1];
        live.pop();
        continue;
      }
      if (p.kind === 'ring') {
        const radius = p.size * (0.21 + k * 0.94);
        tmp.position.set(p.x, p.y, p.z);
        tmp.quaternion.copy(camera.quaternion);
        tmp.scale.set(radius, radius, 1 - k * 0.9);
        add(rings, p.tint);
        continue;
      }
      p.x += p.vx * dt;
      p.z += p.vz * dt;
      p.y += p.vy * dt;
      p.vy -= dt * (p.kind === 'paper' ? 1.9 : 5.4);
      const scale = p.size * (1 - k * k);
      tmp.position.set(p.x, p.y, p.z);
      tmp.rotation.set(p.spin + p.life * 4, p.spin + p.turn * p.life, p.spin + p.life * 3);
      if (p.kind === 'paper') {
        tmp.scale.set(scale * 0.75, scale * 1.17, scale);
        add(sheets, p.tint);
      } else {
        tmp.scale.set(scale, scale * 0.83, scale);
        add(drops, p.tint);
      }
    }
    for (const p of projectiles) {
      const team = p.team === 1 ? 1 : 0;
      direction.set(p.vx, p.vy, p.vz).normalize();
      tmp.quaternion.setFromUnitVectors(up, direction);
      const pulse = 1 + 0.11 * Math.sin(time * 24 + p.id);
      for (let i = 0; i < boltTrail.length; i++) {
        const [tail, radius] = boltTrail[i],
          r = radius * pulse;
        tmp.position.set(p.x - direction.x * tail, p.y - direction.y * tail, p.z - direction.z * tail);
        if (p.ownerId === localId && tmp.position.distanceToSquared(camera.position) < 0.22) continue;
        tmp.scale.set(r, r * (i === 0 ? 1.36 : 1.75), r);
        add(bolts, i === 0 ? white : tints[team]);
      }
    }
    for (const m of [drops, sheets, rings, bolts]) {
      m.instanceMatrix.needsUpdate = true;
      if (m.instanceColor) m.instanceColor.needsUpdate = true;
    }
  }
  return {
    burst,
    draw,
    reset() {
      live = [];
    },
    dispose() {
      for (const m of [drops, sheets, rings, bolts]) m.dispose();
      for (const a of [orb, paper, circle, pearl, flat]) a.dispose();
    },
  };
}

function impactHUD(camera) {
  const overlay = new T.Group();
  camera.add(overlay);
  const tickMat = new T.MeshBasicMaterial({
    color: 0xffda80,
    transparent: true,
    depthTest: false,
    depthWrite: false,
    toneMapped: false,
  });
  const tickGeom = new T.PlaneGeometry(1, 1),
    ticks = new T.Group();
  for (let i = 0; i < 4; i++) {
    const a = Math.PI / 4 + (i * Math.PI) / 2,
      m = new T.Mesh(tickGeom, tickMat);
    m.position.set(Math.cos(a) * 0.047, Math.sin(a) * 0.047, 0);
    m.rotation.z = a;
    m.scale.set(0.026, 0.004, 1);
    m.renderOrder = 1001;
    ticks.add(m);
  }
  overlay.add(ticks);
  ticks.position.z = -0.21;
  const canvas = document.createElement('canvas');
  canvas.width = canvas.height = 256;
  const c = canvas.getContext('2d');
  for (const side of [0, 1]) {
    const ox = side ? 249 : 2,
      oy = side ? 212 : 202;
    const grad = c.createRadialGradient(ox, oy, 0, ox, oy, 125);
    grad.addColorStop(0, 'rgba(102,48,156,.74)');
    grad.addColorStop(0.58, 'rgba(99,59,166,.25)');
    grad.addColorStop(1, 'rgba(102,48,156,0)');
    c.fillStyle = grad;
    c.fillRect(0, 0, 256, 256);
    for (let i = 0; i < 11; i++) {
      const x = side ? 256 - ((i * 39) % 49) : (i * 37) % 56,
        y = 138 + ((i * 23) % 107);
      c.fillStyle = 'rgba(123,74,175,.35)';
      c.beginPath();
      c.ellipse(x, y, 2 + (i % 7), 2 + (i % 5), -0.63, 0, TAU);
      c.fill();
    }
  }
  const stain = new T.CanvasTexture(canvas);
  stain.colorSpace = T.SRGBColorSpace;
  const inkMat = new T.MeshBasicMaterial({
    map: stain,
    transparent: true,
    depthWrite: false,
    depthTest: false,
    toneMapped: false,
  });
  const border = new T.Mesh(tickGeom, inkMat);
  border.position.z = -0.2;
  border.renderOrder = 1000;
  overlay.add(border);
  let hit = 0,
    hurt = 0,
    kill = false;
  function update(dt, visible) {
    hit = Math.max(0, hit - dt);
    hurt = Math.max(0, hurt - dt * 0.94);
    overlay.visible = visible;
    ticks.visible = hit > 0;
    border.visible = hurt > 0;
    const h = 2 * Math.tan(T.MathUtils.degToRad(camera.fov * 0.5));
    const factor = (kill ? 1.1 : 1) * (0.42 + (0.04 * hit) / 0.25) * h * 0.21;
    ticks.scale.setScalar(factor);
    tickMat.opacity = clamp(hit * 5.5, 0, 1);
    border.scale.set(h * 0.2 * camera.aspect, h * 0.2, 1);
    inkMat.opacity = Math.min(0.95, hurt);
  }
  return {
    update,
    mark(type, wasLocal) {
      if (wasLocal) {
        hurt = type === 'kill' ? 1 : 0.69;
        return;
      }
      kill = type === 'kill';
      hit = kill ? 0.37 : 0.23;
      tickMat.color.setHex(kill ? 0xffc65e : 0xffeccc);
    },
    reset() {
      hit = hurt = 0;
    },
    dispose() {
      overlay.removeFromParent();
      tickGeom.dispose();
      tickMat.dispose();
      inkMat.dispose();
      stain.dispose();
    },
  };
}

export function createMascots(scene, camera) {
  const kit = factory(),
    world = new T.Group(),
    view = new T.Group();
  world.name = 'Flying library books and ink';
  view.name = 'First-person writing desk';
  scene.add(world);
  camera.add(view);
  const quills = [kit.gear(0), kit.gear(1)];
  for (const q of quills) view.add(q);
  const fx = inkEffects(world),
    hud = impactHUD(camera),
    books = new Map();
  const inkNib = new T.Vector3();
  let previous = -1,
    lastEvent = -1,
    clock = 0,
    recoil = 0,
    bob = 0,
    lastYaw,
    lean = 0;
  function reset() {
    for (const v of books.values()) world.remove(v.root);
    books.clear();
    fx.reset();
    hud.reset();
    lastEvent = -1;
    recoil = 0;
    lastYaw = undefined;
    lean = 0;
  }
  function update(s, localId, delta = 1 / 60, input = {}) {
    const dt = clamp(Number(delta) || 0, 0, 0.1);
    if (!s) {
      world.visible = view.visible = false;
      hud.update(dt, false);
      if (previous !== -1) {
        reset();
        previous = -1;
      }
      return;
    }
    const t = s.time ?? 0;
    if (previous >= 0 && t < previous - 0.15) reset();
    const first = previous < 0;
    previous = t;
    clock += dt;
    world.visible = true;
    const actors = s.actors || [],
      player = actors.find((a) => a.id === localId);
    const present = new Set();
    for (const a of actors) {
      if (a.id === localId) continue;
      present.add(a.id);
      let v = books.get(a.id);
      if (!v || v.team !== a.team) {
        if (v) world.remove(v.root);
        v = kit.book(a.team === 1 ? 1 : 0);
        world.add(v.root);
        books.set(a.id, v);
        v.root.name = a.name || 'Library book';
        v.phase = Array.from(String(a.id)).reduce((sum, ch) => sum + ch.charCodeAt(0) * 0.13, 0);
      }
      if (!a.alive) {
        v.root.visible = false;
        v.initialized = false;
        continue;
      }
      v.root.visible = true;
      const groundY = a.y + 1.29;
      const dist = Math.hypot(v.root.position.x - a.x, v.root.position.z - a.z, v.root.position.y - groundY);
      const blend = v.initialized && dist < 3.5 ? 1 - Math.exp(-dt * 23) : 1;
      v.root.position.x += (a.x - v.root.position.x) * blend;
      v.root.position.y += (groundY - v.root.position.y) * blend;
      v.root.position.z += (a.z - v.root.position.z) * blend;
      const desired = Math.PI - (a.yaw || 0);
      v.root.rotation.y += wrap(desired - v.root.rotation.y) * blend;
      v.initialized = true;
      const pace = Math.hypot(a.vx || 0, a.vz || 0),
        sway = clock * (4.5 + Math.min(3, pace * 0.36)) + v.phase;
      v.bodyGroup.position.y = 0.039 * Math.sin(sway) + 0.012 * Math.sin(sway * 1.9);
      v.bodyGroup.rotation.z = 0.045 * Math.sin(sway * 0.55);
      v.bodyGroup.rotation.x =
        -0.035 + 0.065 * Math.sin(sway * 0.64) + clamp((a.pitch || 0) * 0.28, -0.23, 0.23);
      for (let i = 0; i < 2; i++) {
        const sign = i ? 1 : -1;
        v.leaves[i].rotation.y = sign * (-0.2 + 0.065 * Math.sin(sway - 0.32));
        v.wings[i].rotation.z = sign * (0.065 + 0.3 * Math.sin(sway + 0.27));
        v.wings[i].rotation.y = sign * (0.08 + 0.18 * Math.cos(sway));
      }
      v.tabs.forEach((tab, i) => {
        tab.visible = i < a.pages;
        tab.rotation.y = clock * 2 + i;
      });
      v.shield.visible = Boolean(a.protected || a.protection > 0);
      v.shield.rotation.y = clock * 0.95;
      v.shield.rotation.z = 0.12 * Math.sin(clock * 2);
    }
    for (const [id, v] of books)
      if (!present.has(id)) {
        world.remove(v.root);
        books.delete(id);
      }
    for (const e of s.events || []) {
      if (e.id <= lastEvent) continue;
      lastEvent = e.id;
      if (t - e.time > (first ? 0.3 : 1.25)) continue;
      if (e.type === 'cast' && e.actorId === localId && player) {
        recoil = 1;
        const plume = quills[player.team === 1 ? 1 : 0].children[0];
        inkNib.set(-0.019, -0.124, 0.012);
        plume.localToWorld(inkNib);
        fx.burst({ ...e, x: inkNib.x, y: inkNib.y, z: inkNib.z }, true);
      } else fx.burst(e);
      if ((e.type === 'hit' || e.type === 'kill') && (e.actorId === localId || e.targetId === localId))
        hud.mark(e.type, e.targetId === localId);
    }
    fx.draw(s.projectiles || [], dt, clock, camera, localId);
    view.visible = Boolean(player?.alive && !s.ended);
    hud.update(dt, Boolean(player && !s.ended));
    if (!view.visible) return;
    const team = player.team === 1 ? 1 : 0;
    quills[0].visible = team === 0;
    quills[1].visible = team === 1;
    const pace = clamp(Math.hypot(player.vx || 0, player.vz || 0) / 6, 0, 1.3),
      yaw = input?.yaw ?? player.yaw ?? 0;
    if (lastYaw !== undefined)
      lean = T.MathUtils.damp(lean, clamp(wrap(yaw - lastYaw) * 2, -0.14, 0.14), 9, dt);
    lastYaw = yaw;
    bob += dt * (2 + pace * 7.7);
    recoil = T.MathUtils.damp(recoil, 0, 13, dt);
    const fovRatio = Math.tan(T.MathUtils.degToRad(camera.fov * 0.5)) / Math.tan(T.MathUtils.degToRad(36));
    const side = Math.min(camera.aspect, 1.95) * 0.191;
    const size = Math.min(1, Math.max(0.46, camera.aspect / 0.97));
    view.scale.setScalar(fovRatio * size);
    view.position.set(
      (side + lean * 0.07) * fovRatio,
      (-0.177 - (1 - size) * 0.036 + Math.sin(bob * 2) * 0.008 * pace + 0.019 * recoil) * fovRatio,
      -0.59 + 0.06 * recoil
    );
    view.rotation.set(
      -0.05 + recoil * 0.19,
      -0.2 + lean,
      -0.3 + Math.sin(bob) * 0.034 * pace - recoil * 0.11
    );
    quills[team].children[1].position.y = -0.172 + Math.sin(clock * 2.9) * 0.003;
  }
  return {
    update,
    dispose() {
      reset();
      view.removeFromParent();
      world.removeFromParent();
      fx.dispose();
      kit.dispose();
      hud.dispose();
    },
  };
}
