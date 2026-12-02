import { createUI } from './ui.js';
import { createInput } from './input.js';
import { createAudio } from './audio.js';
import survey from '../../Content/Campus/Survey.json';

const fields = survey.venues.map((v) => v.name);
const invite = new URL(location.href).searchParams.get('room') || '';
const labels = ['River Rapscallions', 'Quad Crusaders'];
const honors = { 3: 'John Harvard Scholar', 5: 'Double Concentration', 8: 'Hoopes Prize' };
const neutral = () => ({ forward: 0, strafe: 0, yaw: 0, pitch: 0, fire: false, jump: false, sprint: false });

const ui = createUI(action, { fields, teamOnline: true, room: invite });
const input = createInput(ui.canvas, {
  onPause: () => {
    if (game && !paused) pause();
  },
  onScores: (visible) => setScores(visible),
});
const audio = createAudio();
function applySettings(settings) {
  input.setSensitivity(settings.sensitivity);
  audio.setMuted(!settings.sound);
  audio.setVolume(settings.volume);
}
applySettings(ui.settings);

let session = null,
  game = null,
  view = null,
  viewPromise = null;
let paused = false,
  scoresOpen = false,
  retryAction = null;
let lastInput = neutral(),
  lastTick = performance.now(),
  lastFrame = lastTick;
let lastSend = 0,
  lastHud = 0,
  frameHandle = 0;
const boundField = (n) => (Number.isInteger(Number(n)) && fields[Number(n)] ? Number(n) : 0);
const seatName = (raw) =>
  String(raw || 'Visiting Reader')
    .trim()
    .slice(0, 26) || 'Visiting Reader';

function closeMatch() {
  game = null;
  paused = scoresOpen = false;
  input.disable();
  lastInput = neutral();
  cancelAnimationFrame(frameHandle);
  frameHandle = 0;
  view?.reset();
  audio.update(null, null);
}
function closeSession() {
  const previous = session;
  session = null;
  closeMatch();
  if (!previous) return;
  clearInterval(previous.countdownTimer);
  clearTimeout(previous.rematchTimer);
  previous.room?.close();
}
function goHome(message = '') {
  closeSession();
  ui.home({ message });
}
function report(error, retry = null) {
  const message = error instanceof Error ? error.message : String(error || 'The session could not continue.');
  closeSession();
  retryAction = retry;
  ui.error(message);
}
function stateFor(data = {}, mode = 'duel', network = false, host = true) {
  const name = seatName(data.name);
  return {
    mode,
    network,
    host,
    name,
    field: boundField(data.field),
    room: null,
    state: null,
    phase: 'lobby',
    round: 0,
    token: 0,
    loadedRound: -1,
    players: [],
    ready: false,
    countdown: 0,
    message: '',
    inviteUrl: '',
    manualText: '',
    countdownTimer: null,
    rematchTimer: null,
    progress: 0,
  };
}
function showRoom(s) {
  if (session !== s || game || s.phase === 'loading' || s.phase === 'playing' || s.phase === 'results')
    return;
  const selfId = s.room?.selfId;
  const code = s.inviteUrl ? new URL(s.inviteUrl, location.href).searchParams.get('room') : '';
  const ready = s.network ? !!s.players.find((p) => p.id === selfId)?.ready : s.ready;
  const hint = s.countdown ? 'Opening the field in ' + s.countdown + '…' : s.message;
  ui.lobby({
    name: s.name,
    code,
    invite: s.inviteUrl,
    field: s.field,
    format: s.mode,
    players: s.players,
    selfReady: ready,
    host: s.host,
    message: hint,
    network: s.network,
    selfId,
    busy: s.network && !s.host && !selfId,
    manualOpen: s.manualOpen,
    manualText: s.manualText,
    countdown: s.countdown,
  });
}
function localRoster(s) {
  return s.mode === 'practice'
    ? [
        { id: 'host', name: s.name, team: 'river', ready: s.ready },
        { id: 'bot', name: 'Annenberg Tray', team: 'quad', ready: true, bot: true },
      ]
    : [{ id: 'host', name: s.name, team: 'river', ready: true }];
}
function openLocal(data, mode) {
  closeSession();
  const s = (session = stateFor(data, mode));
  s.players = localRoster(s);
  if (mode === 'team') {
    s.round = 1;
    prepare(s);
  } else showRoom(s);
}
function localReady(s, ready) {
  if (!['lobby', 'countdown'].includes(s.phase)) return;
  clearInterval(s.countdownTimer);
  s.ready = ready;
  s.players = localRoster(s);
  s.countdown = ready ? 3 : 0;
  s.phase = ready ? 'countdown' : 'lobby';
  showRoom(s);
  if (!ready) return;
  s.countdownTimer = setInterval(() => {
    if (session !== s) return;
    if (--s.countdown > 0) {
      showRoom(s);
      return;
    }
    clearInterval(s.countdownTimer);
    s.round++;
    prepare(s);
  }, 1000);
}

async function ensureWorld() {
  if (!viewPromise) {
    viewPromise = import('./renderer.js')
      .then(({ createView }) =>
        createView(
          ui.canvas,
          (fraction) => {
            if (session?.phase === 'loading')
              ui.loading('Loading the Harvard survey…', Math.min(0.8, Number(fraction) * 0.8 || 0));
          },
          () => {
            view?.dispose();
            view = viewPromise = null;
            report('Your browser lost its graphics connection. Return to the menu to reload the field.');
          }
        )
      )
      .then((result) => (view = result))
      .catch((error) => {
        viewPromise = null;
        throw error;
      });
  }
  return viewPromise;
}
async function prepare(s) {
  const round = s.round;
  if (session !== s || s.loadedRound === round) return;
  s.loadedRound = round;
  s.phase = 'loading';
  const token = ++s.token;
  closeMatch();
  ui.loading('Opening ' + fields[s.field] + '…', 0.02);
  try {
    const world = await ensureWorld();
    if (session !== s || s.token !== token) return;
    ui.loading('Loading ' + fields[s.field] + '…', 0.82);
    await world.campus.ensureVenue?.(s.field);
    if (session !== s || s.token !== token) return;
    s.matchFactory = (await import('./match.js')).createMatch;
    if (session !== s || s.token !== token) return;
    if (s.network) {
      ui.loading('Field loaded. Waiting for the other readers…', 1);
      s.room.ackLoaded(round);
    } else startMatch(s);
  } catch (error) {
    if (session === s && s.token === token)
      report(error, s.network ? null : () => openLocal({ name: s.name, field: s.field }, s.mode));
  }
}
function startMatch(s) {
  if (session !== s || game) return;
  if (!view || !s.matchFactory) {
    report('The field was not ready. Reopen the room to try again.');
    return;
  }
  s.phase = 'playing';
  const selfId = s.network ? s.room.selfId : 'host';
  const players = s.players
    .filter((p) => !p.bot)
    .map((p) => ({ id: p.id, name: p.name, team: p.team === 'quad' || p.team === 1 ? 1 : 0 }));
  const authority = s.host
    ? s.matchFactory({ campus: view.campus, venueIndex: s.field, mode: s.mode, players })
    : null;
  game = {
    selfId,
    authority,
    inputs: Object.create(null),
    snap: authority?.snapshot() || s.pendingSnapshot || null,
    observed: 0,
    previousAlive: null,
    feed: [],
    lastEvent: 0,
    finishSent: false,
  };
  s.pendingSnapshot = null;
  paused = scoresOpen = false;
  lastInput = neutral();
  lastTick = lastFrame = performance.now();
  lastSend = lastHud = 0;
  ui.game();
  const self = game.snap?.actors.find((a) => a.id === selfId);
  if (self) {
    input.setView(self.yaw, self.pitch);
    game.previousAlive = self.alive;
  }
  input.enable();
  input.capture();
  frameHandle = requestAnimationFrame(drawFrame);
}
function acceptState(s, state) {
  if (session !== s) return;
  const before = s.phase;
  s.state = state;
  s.round = state.round;
  s.field = boundField(state.field);
  s.mode = state.mode;
  s.players = state.players;
  s.countdown = state.countdown;
  if (state.notice) s.message = state.notice;
  if (state.phase === 'loading') {
    prepare(s);
    return;
  }
  if (state.phase === 'playing') {
    startMatch(s);
    return;
  }
  s.phase = state.phase;
  if (state.phase === 'results') {
    if (before !== 'results') showResult(s, state.result);
    return;
  }
  if (before === 'playing' || before === 'loading' || before === 'results') {
    s.token++;
    s.loadedRound = -1;
    s.pendingSnapshot = null;
    clearTimeout(s.rematchTimer);
    closeMatch();
  }
  showRoom(s);
}
async function openNetwork(data, host) {
  closeSession();
  const s = (session = stateFor(data, data.format === 'team' ? 'team' : 'duel', true, host));
  s.manualOpen = !!data.manual;
  s.message = host ? 'Opening a private room…' : 'Connecting to the host…';
  showRoom(s);
  try {
    const { createRoom } = await import('./rooms.js');
    if (session !== s) return;
    s.room = createRoom({
      role: host ? 'host' : 'guest',
      name: s.name,
      mode: s.mode,
      field: s.field,
      invite: data.code || '',
      onState: (state) => queueMicrotask(() => acceptState(s, state)),
      onStatus: (status) => {
        if (session !== s) return;
        s.inviteUrl = status.inviteUrl || '';
        s.message = status.message || '';
        showRoom(s);
      },
      onError: (message) => {
        if (session === s) {
          s.message = String(message);
          showRoom(s);
        }
      },
      onClose: (message) => {
        if (session === s) goHome(message || 'The host closed the room.');
      },
      onSnapshot: (snap) => {
        if (session !== s || s.host || !snap || !Array.isArray(snap.actors)) return;
        if (game && !game.authority) game.snap = snap;
        else s.pendingSnapshot = snap;
      },
      onIntent: (id, intent) => {
        if (session === s && game?.authority) game.inputs[id] = intent;
      },
    });
    if (s.room.state) acceptState(s, s.room.state);
  } catch (error) {
    if (session === s) report(error, () => openNetwork(data, host));
  }
}
function setScores(visible) {
  if (!game || paused || !game.snap) return;
  scoresOpen = !!visible;
  ui.scores(scoresOpen ? game.snap.results : null);
}
function pause() {
  if (!game || paused) return;
  paused = true;
  scoresOpen = false;
  if (session?.network && !session.host) {
    session.room.sendIntent({ ...neutral(), yaw: lastInput.yaw, pitch: lastInput.pitch });
  }
  input.disable();
  ui.scores(null);
  ui.pause();
}
function resume() {
  if (!game || !paused) return;
  paused = false;
  ui.game();
  input.enable();
  input.capture();
  audio.enable();
  lastTick = performance.now();
}
function showResult(s, snap) {
  if (!snap) return;
  closeMatch();
  s.phase = 'results';
  const won = Number(snap.winner);
  const winner = snap.results?.find((p) => p.team === won);
  const title =
    won < 0
      ? 'Joint honours'
      : s.mode === 'team'
        ? labels[won] + ' win'
        : (winner?.name || labels[won]) + ' wins';
  ui.result({
    title,
    subtitle: fields[s.field],
    river: snap.score[0],
    quad: snap.score[1],
    players: snap.results,
    ...scoreLabels(s.mode, snap.results),
    host: s.host,
    mode: s.mode,
  });
  if (s.host)
    s.rematchTimer = setTimeout(() => {
      if (session === s && s.phase === 'results') rematch(s);
    }, 10000);
}
function rematch(s) {
  if (s.phase !== 'results') return;
  clearTimeout(s.rematchTimer);
  if (s.network) {
    if (s.host) s.room.rematch();
    return;
  }
  if (s.mode === 'team') {
    s.field = (s.field + 1) % fields.length;
    s.round++;
    prepare(s);
  } else {
    s.phase = 'lobby';
    s.ready = false;
    s.players = localRoster(s);
    s.countdown = 0;
    s.message = 'Ready for a rematch?';
    showRoom(s);
  }
}
function tick() {
  const now = performance.now();
  const dt = Math.max(0, (now - lastTick) / 1000);
  lastTick = now;
  const g = game,
    s = session;
  if (!g || !s || (paused && !s.network)) return;
  const controls = paused ? { ...neutral(), yaw: lastInput.yaw, pitch: lastInput.pitch } : input.read();
  lastInput = controls;
  if (s.host) {
    g.inputs[g.selfId] = controls;
    g.authority.update(dt, g.inputs);
    g.snap = g.authority.snapshot();
    // Jump and a quick cast tap are consumed only by the corresponding input frame.
    for (const id of Object.keys(g.inputs))
      if (id !== g.selfId && g.inputs[id]?.jump) g.inputs[id] = { ...g.inputs[id], jump: false };
  } else if (now - lastSend >= 35 || controls.jump || controls.fire !== g.lastFire) {
    s.room.sendIntent(controls);
    lastSend = now;
    g.lastFire = controls.fire;
  }
  if (!g.snap) return;
  if (s.host && s.network && (now - lastSend >= 65 || g.snap.ended)) {
    s.room.sendSnapshot(g.snap);
    lastSend = now;
  }
  if (g.snap.ended && s.host && !g.finishSent) {
    g.finishSent = true;
    if (s.network) {
      const { winner, results, score } = g.snap;
      s.room.finish({ winner, results, score });
    } else showResult(s, g.snap);
  }
}
function scoreLabels(mode, actors) {
  if (mode === 'team') return { riverLabel: 'River', quadLabel: 'Quad' };
  return {
    riverLabel: actors.find((a) => a.team === 0)?.name || 'River',
    quadLabel: actors.find((a) => a.team === 1)?.name || 'Quad',
  };
}
function drawFrame(now) {
  const g = game,
    s = session;
  if (!g || !s) return;
  frameHandle = requestAnimationFrame(drawFrame);
  const dt = Math.min(0.25, Math.max(0.001, (now - lastFrame) / 1000));
  lastFrame = now;
  const snap = g.snap;
  if (!snap) return;
  const self = snap.actors.find((a) => a.id === g.selfId);
  if (!self) return;
  if (g.previousAlive === null || (!g.previousAlive && self.alive)) {
    input.setView(self.yaw, self.pitch);
    lastInput = { ...lastInput, yaw: self.yaw, pitch: self.pitch };
  }
  g.previousAlive = self.alive;
  if (!paused || s.network) view.draw(snap, g.selfId, dt, lastInput, !s.host);
  audio.update(snap, g.selfId);
  for (const event of snap.events || []) {
    if (event.id <= g.lastEvent) continue;
    g.lastEvent = event.id;
    if (event.type === 'kill') {
      const name = (id) => snap.actors.find((a) => a.id === id)?.name || 'Book';
      g.feed.push({ time: snap.time, text: name(event.actorId) + ' inked ' + name(event.targetId) });
    }
  }
  if (paused || now - lastHud < 95) return;
  lastHud = now;
  g.feed = g.feed.filter((e) => snap.time - e.time < 4.5).slice(-3);
  ui.hud({
    ...scoreLabels(s.mode, snap.actors),
    river: snap.score[0],
    quad: snap.score[1],
    time: Math.ceil(snap.remaining),
    pages: self.pages,
    maxPages: 3,
    streak: self.streak,
    feed: g.feed.map((e) => e.text),
    field: fields[s.field],
    mode: s.mode,
    target: snap.target,
    team: self.team,
    kills: self.kills,
    deaths: self.deaths,
    status: !self.alive
      ? 'Rebinding in ' + Math.ceil(self.respawnIn) + '…'
      : self.protected
        ? 'New edition · Protected'
        : honors[self.streak] || '',
  });
  if (scoresOpen) ui.scores(snap.results);
}
async function manual(s, data) {
  if (!s?.room) return;
  try {
    const r = s.room;
    if (data.kind === 'offer') s.manualText = await r.makeOffer();
    else if (data.kind === 'answer') s.manualText = await r.answerOffer(data.text.trim());
    else {
      await r.acceptAnswer(data.text.trim());
      s.manualText = '';
    }
  } catch (error) {
    s.message = error.message || String(error);
  }
  showRoom(s);
}
function action(verb, data = {}) {
  const s = session;
  if (['practice', 'team', 'host', 'join', 'ready', 'resume'].includes(verb)) audio.enable();
  switch (verb) {
    case 'practice':
    case 'team':
      openLocal(data, verb);
      break;
    case 'host':
    case 'join':
      openNetwork(data, verb === 'host');
      break;
    case 'ready':
      if (s?.network) s.room?.setReady(data.ready);
      else if (s) localReady(s, data.ready);
      break;
    case 'field':
      if (!s?.host) break;
      if (s.network) s.room?.setField(boundField(data.field));
      else {
        s.field = boundField(data.field);
        localReady(s, false);
      }
      break;
    case 'leave':
      goHome();
      break;
    case 'rematch':
      if (s) rematch(s);
      break;
    case 'retry':
      if (retryAction) retryAction();
      else goHome();
      break;
    case 'pause':
      pause();
      break;
    case 'resume':
      resume();
      break;
    case 'scores':
      setScores(data.open ?? !scoresOpen);
      break;
    case 'settings':
      applySettings({ ...ui.settings, ...data });
      break;
    case 'manual':
      if (s) manual(s, data);
      break;
  }
}

setInterval(tick, 1000 / 55);
document.addEventListener('visibilitychange', () => {
  if (document.hidden && game) pause();
});
window.addEventListener('pagehide', () => session?.room?.close());
ui.home({ room: invite });
