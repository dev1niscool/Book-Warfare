import * as THREE from 'three';
import { CampusReader, fetchCampusChunk } from './campus-codec.js';
import { decodeCampusCollision } from './campus-collision.js';
import { makeLandscape } from './campus-landscape.js';

function campusMaterial() {
  const material = new THREE.MeshLambertMaterial({ vertexColors: true, side: THREE.DoubleSide });
  material.onBeforeCompile = (shader) => {
    const vary = 'varying vec3 surveyPosition; varying vec3 surveyNormal; varying float surveySurface;';
    shader.vertexShader = shader.vertexShader
      .replace('#include <common>', '#include <common>\n' + vary + '\nattribute float surface;')
      .replace(
        '#include <begin_vertex>',
        `#include <begin_vertex>
      surveyPosition=(modelMatrix*vec4(position,1.)).xyz;
      surveyNormal=normal; surveySurface=surface;`
      );
    shader.fragmentShader = shader.fragmentShader
      .replace('#include <common>', '#include <common>\n' + vary)
      .replace(
        '#include <color_fragment>',
        `#include <color_fragment>
      float id=surveySurface;
      float toEye=distance(cameraPosition,surveyPosition);
      float close=1.-smoothstep(16.,60.,toEye);
      if(close>.001 && abs(surveyNormal.y)<.45 && ((id<5. || abs(id-19.)<.5) || (id>=5. && id<7.))){
        bool brick=(id<5. || id>18.);
        vec2 tangent=normalize(vec2(-surveyNormal.z,surveyNormal.x));
        float row=surveyPosition.y*(brick?11.0:2.8);
        float col=dot(surveyPosition.xz,tangent)*(brick?4.25:1.6)+.5*mod(floor(row),2.);
        vec2 uv=vec2(col,row);
        vec2 edge=min(fract(uv),1.-fract(uv));
        vec2 footprint=max(fwidth(uv),vec2(.008));
        vec2 clear=smoothstep(vec2(.026)-footprint,vec2(.04)+footprint,edge);
        float joint=(1.-clear.x*clear.y)*close*(1.-smoothstep(.32,.9,max(footprint.x,footprint.y)));
        float shade=fract(sin(dot(floor(uv),vec2(3.781,11.359)))*473.712);
        diffuseColor.rgb*=1.+close*(shade-.5)*.065;
        diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.52,.44,.37),joint*(brick?.32:.14));
      }
      // These four survey materials are poured concrete in sun and shade.
      // Long form-board impressions run across the wall without masonry joints.
      if(id>=31. && id<=34. && close>.001 && abs(surveyNormal.y)<.45){
        float board=surveyPosition.y*5.8;
        float aa=max(fwidth(board),.012);
        float groove=1.-smoothstep(0.,aa+.042,min(fract(board),1.-fract(board)));
        float fade=close*(1.-smoothstep(.22,.65,aa));
        diffuseColor.rgb*=1.-.06*groove*fade;
      }
      if((id>=11. && id<=13.) || (id>=39. && id<=41.)){
        float reflectivity=pow(1.-abs(dot(normalize(cameraPosition-surveyPosition),normalize(surveyNormal))),2.);
        diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.36,.56,.66),reflectivity*.27);
      }
      if(id>=20. && id<24.){
        float grassVariation=sin(surveyPosition.x*.49+sin(surveyPosition.z*.35))*cos(surveyPosition.z*.32);
        diffuseColor.rgb*=1.+(id<23.?.035:.045)*grassVariation;
      }`
      );
  };
  return material;
}
function readMesh(rd, palette, material) {
  const tx = rd.i32(),
    tz = rd.i32(),
    nv = rd.u32(),
    ni = rd.u32(),
    bits = rd.u32();
  if (nv === 0 || nv > 500000 || ni % 3 || ni > 2500000 || (bits !== 2 && bits !== 4))
    throw new Error('Invalid survey geometry.');
  const pos = rd.array(Int16Array, nv * 3),
    norm = rd.array(Int8Array, nv * 3),
    ids = rd.array(Uint8Array, nv);
  const indices = rd.array(bits === 2 ? Uint16Array : Uint32Array, ni),
    colors = new Uint8Array(nv * 3);
  for (let i = 0; i < nv; i++) {
    const at = ids[i] * 3;
    colors[i * 3] = palette[at];
    colors[i * 3 + 1] = palette[at + 1];
    colors[i * 3 + 2] = palette[at + 2];
  }
  const g = new THREE.BufferGeometry();
  g.setAttribute('position', new THREE.BufferAttribute(pos, 3));
  g.setAttribute('normal', new THREE.BufferAttribute(norm, 3, true));
  g.setAttribute('color', new THREE.BufferAttribute(colors, 3, true));
  g.setAttribute('surface', new THREE.BufferAttribute(ids, 1));
  g.setIndex(new THREE.BufferAttribute(indices, 1));
  g.computeBoundingSphere();
  const mesh = new THREE.Mesh(g, material);
  mesh.scale.setScalar(0.01);
  mesh.position.set(tx * 180 + 90, 0, tz * 180 + 90);
  mesh.matrixAutoUpdate = false;
  mesh.updateMatrix();
  return mesh;
}
function addDaylight(scene) {
  const root = new THREE.Group();
  scene.add(root);
  const oldBackground = scene.background,
    oldFog = scene.fog;
  scene.background = new THREE.Color(0xcddfe3);
  scene.fog = new THREE.FogExp2(0xd0dcdf, 0.00124);
  const skyGeometry = new THREE.SphereGeometry(1080, 28, 14);
  const skyMaterial = new THREE.ShaderMaterial({
    side: THREE.BackSide,
    depthWrite: false,
    fog: false,
    vertexShader:
      'varying vec3 skyDir; void main(){skyDir=position;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}',
    fragmentShader: `varying vec3 skyDir;
      void main(){vec3 d=normalize(skyDir);
      vec3 color=mix(vec3(.73,.82,.84),vec3(.21,.50,.75),smoothstep(.005,.76,d.y));
      float sun=max(0.,dot(d,normalize(vec3(-.6,.72,-.31))));
      color+=vec3(.22,.13,.075)*pow(sun,13.)+vec3(.85,.68,.43)*smoothstep(.99955,.99982,sun);
      gl_FragColor=vec4(color,1.);
      #include <tonemapping_fragment>
      #include <colorspace_fragment>
      }`,
  });
  const sky = new THREE.Mesh(skyGeometry, skyMaterial);
  sky.renderOrder = -10;
  sky.frustumCulled = false;
  root.add(sky);
  root.add(new THREE.HemisphereLight(0xe6f4ff, 0xb7a78a, 1.52));
  const sun = new THREE.DirectionalLight(0xffe5bd, 2.05);
  sun.position.set(-165, 200, -86);
  root.add(sun);
  const floorGeometry = new THREE.PlaneGeometry(1740, 2400),
    floorMaterial = new THREE.MeshLambertMaterial({ color: 0x939577 });
  const floor = new THREE.Mesh(floorGeometry, floorMaterial);
  floor.rotation.x = -Math.PI / 2;
  floor.position.set(-150, -0.018, -400);
  root.add(floor);
  return {
    update(x, z) {
      sky.position.set(x, 0, z);
    },
    dispose() {
      scene.remove(root);
      scene.background = oldBackground;
      scene.fog = oldFog;
      skyGeometry.dispose();
      skyMaterial.dispose();
      floorGeometry.dispose();
      floorMaterial.dispose();
    },
  };
}
function boxDistance(tile, x, z) {
  const [l, t, r, b] = tile.box;
  return Math.hypot(Math.max(l - x, 0, x - r), Math.max(t - z, 0, z - b));
}

/** Coordinates are local metres: X east, Y height, Z south. Collision is global;
 * ensureVenue waits for the selected court's detailed geometry before the clock starts. */
export async function loadCampus(scene, onProgress = () => {}) {
  const base = new URL('campus/', document.baseURI);
  const abort = new AbortController();
  const root = new THREE.Group();
  root.name = 'Cambridge survey';
  scene.add(root);
  const material = campusMaterial(),
    daylight = addDaylight(scene);
  const queue = [];
  let disposed = false,
    active = 0,
    landscape = null,
    tiles = [],
    focusX = Infinity,
    focusZ = Infinity;
  function dispose() {
    if (disposed) return;
    disposed = true;
    abort.abort();
    for (const task of queue.splice(0)) task.reject(new Error('Campus was closed.'));
    root.traverse((m) => {
      if (m.geometry) m.geometry.dispose();
    });
    scene.remove(root);
    material.dispose();
    landscape?.dispose();
    daylight.dispose();
  }
  try {
    const response = await fetch(new URL('campus.json', base), { signal: abort.signal });
    if (!response.ok) throw new Error('Could not load the campus catalogue.');
    const meta = await response.json();
    if (meta.version !== 2 || !meta.venues?.length) throw new Error('Unsupported campus catalogue.');
    const palette = new Uint8Array(meta.colors.length * 3);
    meta.colors.forEach(([r, g, b], i) => {
      const c = new THREE.Color(r / 255, g / 255, b / 255).convertSRGBToLinear();
      palette.set([Math.round(c.r * 255), Math.round(c.g * 255), Math.round(c.b * 255)], 3 * i);
    });
    const sizes = [meta.baseBytes, meta.collisionBytes, meta.furnitureBytes],
      loaded = [0, 0, 0],
      total = sizes.reduce((a, b) => a + b);
    onProgress(0.015);
    const blobs = await Promise.all(
      ['overview.bc', 'collision.bc', 'furniture.bc'].map((file, i) =>
        fetchCampusChunk(new URL(file, base), abort.signal, (count) => {
          loaded[i] = Math.min(sizes[i], count);
          onProgress(0.015 + (0.76 * loaded.reduce((a, b) => a + b)) / total);
        })
      )
    );
    const physics = decodeCampusCollision(blobs[1]);
    onProgress(0.81);
    const rd = new CampusReader(blobs[0], 'BWO2'),
      n = rd.u32();
    for (let i = 0; i < n; i++) {
      const mesh = readMesh(rd, palette, material);
      mesh.name = 'Survey overview';
      root.add(mesh);
      if ((i + 1) % 22 === 0) {
        onProgress(0.81 + (0.1 * (i + 1)) / n);
        await new Promise((r) => setTimeout(r, 0));
      }
    }
    rd.finish();
    landscape = makeLandscape(blobs[2], scene);
    onProgress(0.96);
    tiles = meta.tiles.filter((t) => t.file).map((t) => ({ ...t, mesh: null, task: null, retry: 0 }));
    async function run(job) {
      try {
        const data = await fetchCampusChunk(new URL(job.tile.file, base), abort.signal);
        if (disposed) throw new Error('Campus was closed.');
        const reader = new CampusReader(data, 'BWT2'),
          mesh = readMesh(reader, palette, material);
        reader.finish();
        mesh.name = 'Survey detail ' + job.tile.x + ',' + job.tile.z;
        root.add(mesh);
        job.tile.mesh = mesh;
        mesh.visible = boxDistance(job.tile, focusX, focusZ) < 183;
        job.resolve();
      } catch (error) {
        job.tile.retry = Date.now() + 6000;
        job.reject(error);
      } finally {
        job.tile.task = null;
        active--;
        pump();
      }
    }
    function pump() {
      queue.sort(
        (a, b) =>
          Number(b.required) - Number(a.required) ||
          boxDistance(a.tile, focusX, focusZ) - boxDistance(b.tile, focusX, focusZ)
      );
      while (!disposed && active < 3 && queue.length) {
        active++;
        void run(queue.shift());
      }
    }
    function request(tile, required = false) {
      if (tile.mesh) return Promise.resolve();
      if (tile.task) {
        if (required) {
          const job = queue.find((j) => j.tile === tile);
          if (job) job.required = true;
        }
        return tile.task;
      }
      if (!required && tile.retry > Date.now()) return Promise.resolve();
      const task = new Promise((resolve, reject) => queue.push({ tile, resolve, reject, required }));
      tile.task = task;
      pump();
      return task;
    }
    function update(x, z) {
      if (disposed || !Number.isFinite(x + z)) return;
      daylight.update(x, z);
      if (Math.hypot(x - focusX, z - focusZ) < 9) return;
      focusX = x;
      focusZ = z;
      landscape.update(x, z);
      for (let i = queue.length - 1; i >= 0; i--) {
        const job = queue[i];
        if (!job.required && boxDistance(job.tile, x, z) > 160) {
          queue.splice(i, 1);
          job.tile.task = null;
          job.resolve();
        }
      }
      const near = [];
      for (const t of tiles) {
        const d = boxDistance(t, x, z);
        if (t.mesh) {
          t.mesh.visible = d < 185;
          if (d > 335) {
            root.remove(t.mesh);
            t.mesh.geometry.dispose();
            t.mesh = null;
          }
        } else if (d < 115) near.push([d, t]);
      }
      near.sort((a, b) => a[0] - b[0]);
      for (const [, t] of near) request(t).catch(() => {}); // A later visit retries transient network failures.
    }
    async function ensureVenue(index) {
      const v = meta.venues[index];
      if (!v) throw new Error('Unknown campus court.');
      update(v.x, v.z);
      await Promise.all(tiles.filter((t) => boxDistance(t, v.x, v.z) < 76).map((t) => request(t, true)));
    }
    // Set visibility immediately; venue selection may arrive later from the host.
    landscape.update(meta.venues[0].x, meta.venues[0].z);
    onProgress(1);
    return {
      venues: meta.venues,
      update,
      ensureVenue,
      dispose,
      groundAt: physics.groundAt,
      traceSegment(x, y, z, ex, ey, ez, r = 0) {
        const shell = physics.traceSegment(x, y, z, ex, ey, ez, r),
          trunk = landscape.traceTrunks(x, y, z, ex, ey, ez, r);
        return shell === null ? trunk : trunk === null ? shell : Math.min(shell, trunk);
      },
      canMove(x, z, footY = 0, r = 0.28) {
        return physics.canMove(x, z, footY, r) && !landscape.blocked(x, z, footY, r);
      },
    };
  } catch (error) {
    dispose();
    throw error;
  }
}
