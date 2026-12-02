import './input.css';

const MAX_PITCH = Math.PI * 0.48;
const MOUSE_SCALE = 0.0023;
const TOUCH_SCALE = 0.0047;
const KEYBOARD = new Set([
  'KeyW',
  'KeyA',
  'KeyS',
  'KeyD',
  'ArrowUp',
  'ArrowLeft',
  'ArrowDown',
  'ArrowRight',
  'ShiftLeft',
  'ShiftRight',
  'KeyR',
  'Space',
  'KeyF',
  'Tab',
  'Escape',
  'KeyM',
]);

export function createInput(canvas, { onPause, onScores, onActivity } = {}) {
  const doc = canvas.ownerDocument;
  const win = doc.defaultView;
  const listeners = new AbortController();
  const keys = new Set();
  const pointers = new Map();
  const layer = doc.createElement('div');
  layer.className = 'bw-touch-controls';
  layer.hidden = true;
  layer.setAttribute('aria-label', 'Touch controls');
  layer.innerHTML =
    '<div class="bw-stick" aria-hidden="true" hidden><div></div></div><div class="bw-touch-actions"><button type="button" data-action="sprint" aria-pressed="false">Sprint</button><button type="button" data-action="jump">Jump</button><button type="button" data-action="cast">Cast</button></div>';
  canvas.after(layer);
  canvas.classList.add('bw-input-canvas');
  const addedTabIndex = !canvas.hasAttribute('tabindex');
  if (addedTabIndex) canvas.tabIndex = -1;
  const stick = layer.querySelector('.bw-stick');
  const knob = stick.firstElementChild;
  const sprintButton = layer.querySelector('[data-action="sprint"]');
  const coarse = win.matchMedia('(pointer: coarse)');

  let enabled = false;
  let disposed = false;
  let locked = false;
  let requestingLock = false;
  let canvasAttemptedLock = false;
  let sawTouch = false;
  let sprintToggle = false;
  let scoreVisible = false;
  let queuedJump = false;
  let queuedFire = false;
  let stickId = null;
  let stickX = 0;
  let stickY = 0;
  let yaw = 0;
  let pitch = 0;
  let sensitivity = 1;

  function listen(target, event, callback) {
    target.addEventListener(event, callback, { signal: listeners.signal });
  }
  function setScores(visible) {
    if (visible === scoreVisible) return;
    scoreVisible = visible;
    onScores?.(visible);
  }
  function toggleSprint(value) {
    sprintToggle = value;
    sprintButton.setAttribute('aria-pressed', String(value));
  }
  function resetStick() {
    stickId = null;
    stickX = stickY = 0;
    stick.hidden = true;
    knob.style.transform = '';
  }
  function capture() {
    if (
      !enabled ||
      disposed ||
      coarse.matches ||
      doc.pointerLockElement === canvas ||
      requestingLock ||
      !canvas.requestPointerLock
    )
      return;
    requestingLock = true;
    function denied() {
      requestingLock = false;
    }
    try {
      const pending = canvas.requestPointerLock();
      pending?.catch(denied);
    } catch {
      denied();
    }
  }
  function enable() {
    if (disposed || enabled) return;
    enabled = true;
    canvasAttemptedLock = false;
    canvas.focus({ preventScroll: true });
    layer.hidden = !(sawTouch || coarse.matches);
  }
  function disable() {
    enabled = false;
    locked = false;
    requestingLock = false;
    keys.clear();
    queuedJump = queuedFire = false;
    toggleSprint(false);
    setScores(false);
    resetStick();
    for (const [id, p] of pointers) {
      win.clearTimeout(p.holdTimer);
      if (p.target.hasPointerCapture(id)) p.target.releasePointerCapture(id);
    }
    pointers.clear();
    layer.hidden = true;
    if (doc.pointerLockElement === canvas) doc.exitPointerLock();
  }
  function pause() {
    if (!enabled) return;
    disable();
    onPause?.();
  }
  function look(dx, dy, scale) {
    yaw += dx * scale * sensitivity;
    pitch = Math.max(-MAX_PITCH, Math.min(MAX_PITCH, pitch - dy * scale * sensitivity));
  }

  listen(doc, 'pointerlockchange', () => {
    requestingLock = false;
    if (doc.pointerLockElement === canvas) {
      if (!enabled) {
        doc.exitPointerLock();
        return;
      }
      locked = true;
      for (const p of pointers.values()) {
        if (p.type === 'mouse' && p.button === 0) {
          win.clearTimeout(p.holdTimer);
          p.firing = queuedFire = true;
        }
      }
    } else if (locked) {
      pause();
    }
  });
  listen(doc, 'pointerlockerror', () => {
    requestingLock = false;
  });
  listen(doc, 'mousemove', (e) => {
    if (enabled && locked) look(e.movementX, e.movementY, MOUSE_SCALE);
  });
  listen(doc, 'visibilitychange', () => {
    if (doc.hidden) pause();
  });
  listen(win, 'blur', pause);

  function keyDown(e) {
    if (!enabled || !KEYBOARD.has(e.code) || e.metaKey || e.altKey || e.ctrlKey) return;
    if (e.target.matches?.('input,textarea,select,[contenteditable="true"]')) return;
    e.preventDefault();
    if (e.repeat || keys.has(e.code)) return;
    keys.add(e.code);
    onActivity?.();
    switch (e.code) {
      case 'Space':
        queuedJump = true;
        break;
      case 'KeyF':
        queuedFire = true;
        break;
      case 'KeyR':
        toggleSprint(!sprintToggle);
        break;
      case 'Tab':
        setScores(true);
        break;
      case 'Escape':
      case 'KeyM':
        pause();
        break;
    }
  }
  listen(win, 'keydown', keyDown);
  listen(win, 'keyup', (e) => {
    if (!keys.delete(e.code)) return;
    e.preventDefault();
    if (e.code === 'Tab') setScores(false);
  });

  function updateStick(p, e) {
    const dx = e.clientX - p.startX;
    const dy = e.clientY - p.startY;
    const distance = Math.hypot(dx, dy);
    const radius = Math.max(1, stick.offsetWidth * 0.43);
    const fraction = Math.min(distance / radius, 1);
    const amount = Math.max(0, (fraction - 0.08) / 0.92);
    stickX = distance ? (dx / distance) * amount : 0;
    stickY = distance ? (-dy / distance) * amount : 0;
    const travel = Math.min(1, radius / (distance || 1));
    knob.style.transform = `translate(${dx * travel}px, ${dy * travel}px)`;
  }
  function pointerDown(e) {
    if (!enabled || (e.pointerType === 'mouse' && e.button !== 0 && e.button !== 2)) return;
    e.preventDefault();
    onActivity?.();
    const target = e.currentTarget;
    const bounds = canvas.getBoundingClientRect();
    const touch = e.pointerType !== 'mouse';
    if (touch) {
      sawTouch = true;
      layer.hidden = false;
    }
    const role =
      target === canvas
        ? touch && e.clientX < bounds.left + bounds.width / 2
          ? 'move'
          : 'aim'
        : target.dataset.action;
    if (role === 'move' && stickId !== null) return;
    const p = {
      role,
      target,
      type: e.pointerType,
      button: e.button,
      startX: e.clientX,
      startY: e.clientY,
      x: e.clientX,
      y: e.clientY,
      dragged: false,
      firing: false,
      holdTimer: 0,
    };
    pointers.set(e.pointerId, p);
    if (doc.pointerLockElement !== canvas) target.setPointerCapture(e.pointerId);
    if (role === 'move') {
      stickId = e.pointerId;
      const overlay = layer.getBoundingClientRect();
      stick.style.left = `${p.x - overlay.left}px`;
      stick.style.top = `${p.y - overlay.top}px`;
      stick.hidden = false;
    } else if (role === 'sprint') toggleSprint(!sprintToggle);
    else if (role === 'jump') queuedJump = true;
    else if (role === 'cast') p.firing = queuedFire = true;
    else if (!touch) {
      // A denied request during loading can succeed on the first canvas gesture.
      // After a denial on that gesture, keep drag control available until resume.
      if (!locked && !canvasAttemptedLock && !requestingLock) {
        canvasAttemptedLock = true;
        capture();
      }
      if (e.button === 0) {
        if (locked) p.firing = queuedFire = true;
        else
          p.holdTimer = win.setTimeout(() => {
            if (!p.dragged && pointers.get(e.pointerId) === p) p.firing = queuedFire = true;
          }, 240);
      }
    }
  }
  function pointerMove(e) {
    const p = pointers.get(e.pointerId);
    if (!p || !enabled) return;
    if (p.role === 'move') {
      updateStick(p, e);
      return;
    }
    if (Math.hypot(e.clientX - p.startX, e.clientY - p.startY) > 4) p.dragged = true;
    if ((p.role === 'aim' || p.role === 'cast') && !(p.type === 'mouse' && locked)) {
      look(e.clientX - p.x, e.clientY - p.y, p.type === 'mouse' ? MOUSE_SCALE : TOUCH_SCALE);
    }
    p.x = e.clientX;
    p.y = e.clientY;
  }
  function release(e) {
    const p = pointers.get(e.pointerId);
    if (!p) return;
    if (
      e.type === 'pointerup' &&
      p.role === 'aim' &&
      p.type === 'mouse' &&
      p.button === 0 &&
      !locked &&
      !p.dragged &&
      !p.firing
    )
      queuedFire = true;
    win.clearTimeout(p.holdTimer);
    if (stickId === e.pointerId) resetStick();
    pointers.delete(e.pointerId);
  }
  listen(canvas, 'pointerdown', pointerDown);
  for (const button of layer.querySelectorAll('button')) listen(button, 'pointerdown', pointerDown);
  listen(win, 'pointermove', pointerMove);
  listen(win, 'pointerup', release);
  listen(win, 'pointercancel', release);
  listen(doc, 'lostpointercapture', (e) => {
    if (doc.pointerLockElement !== canvas) release(e);
  });
  listen(canvas, 'contextmenu', (e) => {
    if (enabled) e.preventDefault();
  });

  return {
    enable,
    disable,
    capture,
    setSensitivity(value = 1) {
      if (Number.isFinite(value)) sensitivity = Math.min(5, Math.max(0.1, value));
    },
    setView(newYaw, newPitch) {
      if (Number.isFinite(newYaw)) yaw = newYaw;
      if (Number.isFinite(newPitch)) pitch = Math.max(-MAX_PITCH, Math.min(MAX_PITCH, newPitch));
    },
    read() {
      let forward =
        stickY +
        Number(keys.has('KeyW') || keys.has('ArrowUp')) -
        Number(keys.has('KeyS') || keys.has('ArrowDown'));
      let strafe =
        stickX +
        Number(keys.has('KeyD') || keys.has('ArrowRight')) -
        Number(keys.has('KeyA') || keys.has('ArrowLeft'));
      const length = Math.hypot(forward, strafe);
      if (length > 1) {
        forward /= length;
        strafe /= length;
      }
      let fire = queuedFire || keys.has('KeyF');
      for (const p of pointers.values()) if (p.firing) fire = true;
      const jump = queuedJump;
      queuedFire = queuedJump = false;
      return {
        forward,
        strafe,
        yaw,
        pitch,
        fire,
        jump,
        sprint: sprintToggle || keys.has('ShiftLeft') || keys.has('ShiftRight'),
      };
    },
    dispose() {
      disable();
      disposed = true;
      listeners.abort();
      canvas.classList.remove('bw-input-canvas');
      if (addedTabIndex) canvas.removeAttribute('tabindex');
      layer.remove();
    },
  };
}
