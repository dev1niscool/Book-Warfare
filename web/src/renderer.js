import * as THREE from 'three';
import { loadCampus } from './campus.js';
import { createMascots } from './mascots.js';

export async function createView(canvas, onProgress, onContextLost) {
  let renderer;
  try {
    renderer = new THREE.WebGLRenderer({ canvas, antialias: true, powerPreference: 'high-performance' });
  } catch {
    throw new Error(
      'This browser could not open WebGL 2. Enable graphics acceleration or open the game in a current browser.'
    );
  }
  renderer.outputColorSpace = THREE.SRGBColorSpace;
  renderer.toneMapping = THREE.ACESFilmicToneMapping;
  renderer.toneMappingExposure = 1.12;
  const scene = new THREE.Scene();
  const camera = new THREE.PerspectiveCamera(73, 1, 0.04, 1400);
  camera.rotation.order = 'YXZ';
  scene.add(camera);
  let campus, mascots;
  try {
    campus = await loadCampus(scene, onProgress);
    mascots = createMascots(scene, camera);
  } catch (error) {
    campus?.dispose?.();
    renderer.dispose();
    throw error;
  }
  let elapsed = 0,
    frames = 0;
  let ratio = Math.min(window.devicePixelRatio || 1, matchMedia('(pointer: coarse)').matches ? 1.2 : 1.45);
  let lastWidth = 0,
    lastHeight = 0;
  let cameraAnchor = null;
  const oldPositions = new Map();
  function resize() {
    const width = Math.max(1, canvas.clientWidth || innerWidth);
    const height = Math.max(1, canvas.clientHeight || innerHeight);
    if (width === lastWidth && height === lastHeight) return;
    lastWidth = width;
    lastHeight = height;
    renderer.setPixelRatio(ratio);
    renderer.setSize(width, height, false);
    camera.aspect = width / height;
    camera.updateProjectionMatrix();
  }
  function draw(snapshot, localId, dt, controls, remote) {
    if (!snapshot || document.hidden) return;
    resize();
    const self = snapshot.actors.find((actor) => actor.id === localId);
    if (!self) return;
    // A peer receives poses less frequently than it draws frames. Interpolate motion,
    // but snap to a new edition on respawn and always use local mouse aim immediately.
    const mix = 1 - Math.exp(-dt * 20);
    const actors = remote
      ? snapshot.actors.map((actor) => {
          let previous = oldPositions.get(actor.id);
          if (
            !previous ||
            previous.alive !== actor.alive ||
            Math.hypot(previous.x - actor.x, previous.z - actor.z) > 3
          ) {
            previous = { x: actor.x, y: actor.y, z: actor.z, alive: actor.alive };
            oldPositions.set(actor.id, previous);
          } else {
            previous.x += (actor.x - previous.x) * mix;
            previous.y += (actor.y - previous.y) * mix;
            previous.z += (actor.z - previous.z) * mix;
          }
          return { ...actor, ...previous };
        })
      : snapshot.actors;
    cameraAnchor = remote ? actors.find((actor) => actor.id === localId) : self;
    camera.position.set(cameraAnchor.x, cameraAnchor.y + (self.alive ? 1.56 : 1.08), cameraAnchor.z);
    camera.rotation.set(controls?.pitch ?? self.pitch, -(controls?.yaw ?? self.yaw), 0, 'YXZ');
    campus.update?.(cameraAnchor.x, cameraAnchor.z);
    mascots.update(remote ? { ...snapshot, actors } : snapshot, localId, dt, controls);
    renderer.render(scene, camera);
    elapsed += dt;
    frames++;
    if (elapsed > 2) {
      const fps = frames / elapsed;
      const previousRatio = ratio;
      if (fps < 36) ratio = Math.max(0.62, ratio - 0.15);
      else if (fps > 57) ratio = Math.min(Math.min(devicePixelRatio || 1, 1.45), ratio + 0.08);
      if (previousRatio !== ratio) lastWidth = 0;
      elapsed = 0;
      frames = 0;
    }
  }
  function lost(event) {
    event.preventDefault();
    onContextLost();
  }
  canvas.addEventListener('webglcontextlost', lost);
  function reset() {
    cameraAnchor = null;
    oldPositions.clear();
    mascots.update(null, '', 0);
  }
  return {
    campus,
    draw,
    reset,
    dispose() {
      canvas.removeEventListener('webglcontextlost', lost);
      mascots.dispose();
      campus.dispose?.();
      renderer.dispose();
    },
  };
}
