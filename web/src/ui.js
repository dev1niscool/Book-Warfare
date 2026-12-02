const byId = (id) => document.getElementById(id);
const all = (selector) => [...document.querySelectorAll(selector)];
const clamp = (n, min, max) => Math.max(min, Math.min(max, n));
function readSaved(key, fallback) {
  try {
    return JSON.parse(localStorage.getItem('book-warfare.' + key)) ?? fallback;
  } catch {
    return fallback;
  }
}
function save(key, value) {
  try {
    localStorage.setItem('book-warfare.' + key, JSON.stringify(value));
  } catch {}
}
function node(tag, text, cls) {
  const el = document.createElement(tag);
  if (text != null) el.textContent = String(text);
  if (cls) el.className = cls;
  return el;
}
function formatTime(seconds) {
  if (typeof seconds === 'string') return seconds;
  const s = Math.max(0, Math.ceil(Number(seconds) || 0));
  return Math.floor(s / 60) + ':' + String(s % 60).padStart(2, '0');
}
function standings(container, entries) {
  if (!entries?.length) {
    container.replaceChildren();
    return;
  }
  const table = node('table', null, 'standings-table'),
    head = table.createTHead().insertRow();
  for (const h of ['Book', 'Kills', 'Deaths']) head.append(node('th', h));
  const body = table.createTBody();
  const sorted = [...entries].sort(
    (a, b) => (b.kills || 0) - (a.kills || 0) || (a.deaths || 0) - (b.deaths || 0)
  );
  for (const row of sorted) {
    const tr = body.insertRow(),
      side = teamClass(row.team);
    tr.append(node('td', row.name || 'Book', side), node('td', row.kills ?? 0), node('td', row.deaths ?? 0));
  }
  container.replaceChildren(table);
}
function teamClass(team) {
  return team === 'quad' || team === 1 ? 'quad' : team === 'river' || team === 0 ? 'river' : '';
}
function settingValue(value, low, high, fallback) {
  const n = Number(value);
  return Number.isFinite(n) ? clamp(n, low, high) : fallback;
}
const screenIds = {
  home: 'home-screen',
  lobby: 'room-screen',
  game: 'game-screen',
  loading: 'loading-screen',
  result: 'result-screen',
};

/** Render the static game shell. Room, match and network state are supplied by main. */
export function createUI(onAction, options = {}) {
  if (typeof onAction !== 'function') throw new TypeError('Book Warfare UI needs an action callback.');
  const saved = readSaved('settings', {}),
    config = {
      sensitivity: settingValue(saved.sensitivity, 0.35, 2, 1),
      volume: settingValue(saved.volume, 0, 1, 0.65),
      sound: saved.sound !== false,
    };
  const fields = options.fields?.length ? options.fields : ['Tercentenary Theatre'];
  const fieldName = (i) =>
    typeof fields[i] === 'string' ? fields[i] : fields[i]?.name || fields[i]?.label || String(i);
  const roomHost = (o) => o.host ?? o.role === 'host';
  const nameInput = byId('player-name'),
    format = byId('format'),
    field = byId('field'),
    code = byId('room-code');
  const ready = byId('ready'),
    dialog = byId('sheet');
  const name = () => nameInput.value.trim() || 'Player';
  let mode = 'solo',
    screen = 'home',
    currentPanel = '',
    room = {},
    noticeTimer,
    returnToPause = false;
  let scoreShown = false,
    lastPages = '',
    lastFeed = '',
    inviteValue = '',
    manualValue = '';
  const emit = (action, data = {}) => onAction(action, data);

  for (const el of [field, byId('room-field')]) {
    fields.forEach((_, i) => el.add(new Option(fieldName(i), String(i))));
  }
  nameInput.value = String(options.name || readSaved('name', 'Player')).slice(0, 24);
  byId('sensitivity').value = String(config.sensitivity);
  byId('volume').value = String(config.volume);
  byId('sound').checked = config.sound;
  function syncSettings() {
    byId('sensitivity-value').value = Number(config.sensitivity).toFixed(2).replace(/0$/, '') + '×';
    byId('volume-value').value = Math.round(config.volume * 100) + '%';
    byId('volume').disabled = !config.sound;
  }
  syncSettings();
  function note(id, msg) {
    const el = byId(id);
    el.hidden = !msg;
    if (msg && el.textContent !== String(msg)) el.textContent = String(msg);
  }
  function chooseMode(next) {
    mode = next;
    for (const tab of all('[data-mode]')) tab.setAttribute('aria-pressed', String(tab.dataset.mode === mode));
    const joining = mode === 'join',
      hosting = mode === 'host';
    byId('format-field').hidden = joining;
    byId('arena-field').hidden = joining;
    byId('code-field').hidden = !joining;
    byId('manual-join').hidden = !joining;
    format.options[1].disabled = hosting && options.teamOnline === false;
    if (format.selectedOptions[0].disabled) format.value = 'duel';
    byId('launch-label').textContent = joining ? 'Join room' : hosting ? 'Create room' : 'Play now';
    byId('format-note').textContent = joining
      ? 'Use the code or link shared by the host.'
      : hosting
        ? format.value === 'team'
          ? 'Host a team match with friends and fill open seats with bots.'
          : 'Share a room with a friend. Both books ready up to begin.'
        : format.value === 'team'
          ? 'Play 3v3 with five bots. First team to 25 eliminations.'
          : 'Play against one bot. First to 10 eliminations.';
    note('home-message', '');
  }
  all('[data-mode]').forEach((b) => b.addEventListener('click', () => chooseMode(b.dataset.mode)));
  format.addEventListener('change', () => chooseMode(mode));
  nameInput.addEventListener('change', () => save('name', name()));
  const setupData = () => ({
    name: name(),
    field: Number(field.value),
    format: format.value,
    code: code.value.trim(),
  });
  byId('setup-form').addEventListener('submit', (e) => {
    e.preventDefault();
    if (mode === 'join' && !code.value.trim()) {
      note('home-message', 'Paste a room code or link, or choose “Use a manual invitation”.');
      code.focus();
      return;
    }
    save('name', name());
    emit(mode === 'solo' ? (format.value === 'team' ? 'team' : 'practice') : mode, setupData());
  });
  byId('manual-join').addEventListener('click', () => {
    save('name', name());
    emit('join', { ...setupData(), manual: true, code: '' });
    if (screen === 'lobby') byId('manual').open = true;
  });
  function clearDialog() {
    if (dialog.open) dialog.close();
    currentPanel = '';
    returnToPause = false;
  }
  function showScreen(next) {
    if (screen !== next) clearDialog();
    screen = next;
    for (const [key, id] of Object.entries(screenIds)) byId(id).hidden = key !== next;
    if (next !== 'game') {
      scoreShown = false;
      byId('standings').hidden = true;
    }
    document.body.classList.toggle('in-match', next === 'game');
  }
  function pop(which) {
    if (which === 'guide' || which === 'settings') returnToPause = currentPanel === 'pause' || returnToPause;
    else returnToPause = false;
    currentPanel = which;
    for (const p of ['guide', 'settings', 'pause', 'error']) byId('panel-' + p).hidden = p !== which;
    dialog.setAttribute(
      'aria-label',
      { guide: 'How to play', settings: 'Settings', pause: 'Match menu', error: 'Unable to continue' }[which]
    );
    if (!dialog.open) dialog.showModal();
    byId('close-dialog').focus({ preventScroll: true });
  }
  function dismiss() {
    if (!dialog.open) return;
    if (returnToPause) {
      pop('pause');
      return;
    }
    if (currentPanel === 'pause') {
      clearDialog();
      emit('resume');
      return;
    }
    if (currentPanel === 'error') {
      clearDialog();
      emit('leave');
      return;
    }
    clearDialog();
  }
  dialog.addEventListener('cancel', (e) => {
    e.preventDefault();
    dismiss();
  });
  dialog.addEventListener('click', (e) => {
    if (e.target === dialog) {
      const rect = dialog.getBoundingClientRect();
      if (e.clientX < rect.left || e.clientX > rect.right || e.clientY < rect.top || e.clientY > rect.bottom)
        dismiss();
    }
  });
  byId('close-dialog').addEventListener('click', dismiss);
  all('[data-info]').forEach((b) => b.addEventListener('click', () => pop(b.dataset.info)));
  all('[data-action]').forEach((b) =>
    b.addEventListener('click', () => {
      const a = b.dataset.action;
      if (['resume', 'leave', 'retry', 'rematch'].includes(a)) clearDialog();
      emit(a);
    })
  );
  for (const k of ['sensitivity', 'volume', 'sound']) {
    const el = byId(k);
    el.addEventListener(k === 'sound' ? 'change' : 'input', () => {
      config[k] = k === 'sound' ? el.checked : Number(el.value);
      syncSettings();
      save('settings', config);
      emit('settings', { ...config });
    });
  }
  byId('hud-scores').addEventListener('click', () => emit('scores', { open: !scoreShown }));
  byId('close-scores').addEventListener('click', () => emit('scores', { open: false }));
  byId('room-field').addEventListener('change', (e) =>
    emit('field', { field: Number(e.currentTarget.value) })
  );
  ready.addEventListener('click', () => emit('ready', { ready: !room.selfReady }));
  byId('make-offer').addEventListener('click', () => emit('manual', { kind: 'offer', text: '' }));
  byId('manual-send').addEventListener('click', () => {
    const text = byId('manual-in').value.trim();
    if (!text) {
      byId('manual-in').focus();
      return;
    }
    emit('manual', { kind: roomHost(room) ? 'accept' : 'answer', text });
  });
  function notice(text) {
    note('copy-notice', text);
    clearTimeout(noticeTimer);
    noticeTimer = setTimeout(() => note('copy-notice', ''), 2300);
  }
  async function copy(value, label) {
    if (!value) return;
    try {
      await navigator.clipboard.writeText(value);
      notice(label + ' copied');
      return;
    } catch {
      const input = byId('invite-fallback');
      if (label === 'Manual text') {
        byId('manual-out').focus();
        byId('manual-out').select();
      } else {
        input.hidden = false;
        input.value = value;
        input.focus();
        input.select();
      }
      try {
        if (document.execCommand('copy')) {
          notice(label + ' copied');
          return;
        }
      } catch {}
      notice('Select and copy the highlighted text.');
    }
  }
  byId('copy-code').addEventListener('click', () => copy(room.code || '', 'Code'));
  byId('copy-link').addEventListener('click', () => copy(inviteValue, 'Link'));
  byId('copy-manual').addEventListener('click', () => copy(manualValue, 'Manual text'));

  function home(data = {}) {
    clearDialog();
    showScreen('home');
    room = {};
    byId('manual').open = false;
    byId('manual-in').value = '';
    byId('manual-out').value = '';
    manualValue = '';
    byId('invite-fallback').hidden = true;
    if (data.room) {
      chooseMode('join');
      code.value = data.room;
    }
    note('home-message', data.message);
  }
  function lobby(data = {}) {
    const entering = screen !== 'lobby';
    showScreen('lobby');
    room = { ...(entering ? {} : room), ...data };
    const host = roomHost(room),
      local = room.local === true || room.network === false;
    const team = (room.format || room.mode) === 'team',
      players = room.players || [];
    const my = players.find((p) => p.id === room.selfId);
    if (data.selfReady === undefined && my) room.selfReady = Boolean(my.ready);
    byId('room-format').textContent = local ? 'Practice room' : team ? 'Online team match' : 'Online duel';
    byId('room-status').textContent =
      room.message ||
      (room.phase === 'countdown'
        ? 'Match starts in ' + (room.countdown || 3) + '…'
        : 'Waiting for players to ready up.');
    byId('seat-count').textContent = players.length + ' / ' + (team ? 6 : 2);
    const seats = players.map((player, i) => {
      const side = teamClass(player.team) || (i % 2 ? 'quad' : 'river');
      const li = node('li', null, side + '-team');
      li.append(
        node('i', side === 'quad' ? '▪' : '≈'),
        node('span', player.name || 'Book'),
        node(
          'small',
          player.bot ? 'Bot' : player.ready ? 'Ready' : 'Preparing',
          player.ready ? 'ready-state' : ''
        )
      );
      return li;
    });
    for (let i = players.length; i < (team ? 6 : 2); i++) {
      const li = node('li', null, 'empty');
      li.append(node('i', '·'), node('span', team ? 'Open seat' : 'Waiting for opponent'));
      seats.push(li);
    }
    byId('roster').replaceChildren(...seats);
    const roomField = byId('room-field');
    if (room.field != null) {
      const index = Number(room.field);
      if (Number.isInteger(index) && index >= 0 && index < fields.length) roomField.value = String(index);
      else {
        const found = fields.findIndex((_, i) => fieldName(i) === room.field);
        if (found >= 0) roomField.value = String(found);
      }
    }
    roomField.disabled = !host || !!room.fieldLocked || !!room.busy;
    ready.disabled = !!room.busy;
    ready.firstChild.nodeValue = room.selfReady ? 'Cancel ready ' : 'Ready up ';
    ready.setAttribute('aria-pressed', String(!!room.selfReady));
    inviteValue = room.invite || room.inviteUrl || '';
    byId('invite-code').textContent = room.code || '—';
    byId('copy-code').disabled = !room.code;
    byId('copy-link').disabled = !inviteValue;
    byId('invite-card').hidden = local || !host;
    byId('manual').hidden = local;
    byId('make-offer').hidden = !host;
    byId('manual-help').textContent = host
      ? 'Create an invitation and send it to your friend. Paste their reply below to connect.'
      : 'Paste the host’s manual invitation below. Send your generated reply back to the host.';
    byId('manual-in-title').textContent = host ? 'Paste their reply' : 'Paste the invitation';
    byId('manual-send').textContent = host ? 'Connect reply' : 'Create reply';
    byId('manual-out-title').textContent = host ? 'Your invitation' : 'Your reply';
    if (room.manualOpen) byId('manual').open = true;
    if (data.manualText !== undefined) {
      manualValue = data.manualText || '';
      byId('manual-out').value = manualValue;
      if (manualValue) byId('manual').open = true;
    }
    byId('manual-output').hidden = !manualValue;
  }
  function hud(h = {}) {
    const set = (id, text) => {
      if (text != null && byId(id).textContent !== String(text)) byId(id).textContent = String(text);
    };
    set('river-score', h.river);
    set('quad-score', h.quad);
    set('river-label', h.riverLabel);
    set('quad-label', h.quadLabel);
    if (h.time != null) set('clock', formatTime(h.time));
    if (h.pages != null) {
      const current = Math.max(0, Math.floor(h.pages)),
        max = Math.max(1, Math.floor(h.maxPages || 3)),
        tag = current + '/' + max;
      if (tag !== lastPages) {
        lastPages = tag;
        const wrap = byId('pages');
        wrap.replaceChildren(
          ...Array.from({ length: max }, (_, i) => node('i', null, i < current ? 'full' : ''))
        );
        wrap.setAttribute('aria-label', current + ' of ' + max + ' pages');
      }
    }
    if (h.streak !== undefined) note('streak', h.streak > 1 ? h.streak + ' streak' : '');
    if (h.status !== undefined) note('combat-status', h.status);
    if (h.field !== undefined) {
      const n = Number(h.field);
      note('field-bug', Number.isInteger(n) && fields[n] !== undefined ? fieldName(n) : h.field);
    }
    if (h.feed !== undefined) {
      const feed = (Array.isArray(h.feed) ? h.feed : h.feed ? [h.feed] : [])
        .slice(-4)
        .map((item) => (typeof item === 'string' ? item : item.text || item.message || ''))
        .filter(Boolean);
      const key = feed.join('\n');
      if (lastFeed !== key) {
        lastFeed = key;
        byId('combat-feed').replaceChildren(...feed.map((x) => node('div', x)));
      }
    }
  }
  function game() {
    clearDialog();
    showScreen('game');
    lastPages = '';
    lastFeed = '';
    byId('combat-feed').replaceChildren();
    hud({
      river: 0,
      quad: 0,
      riverLabel: 'River',
      quadLabel: 'Quad',
      time: 180,
      pages: 3,
      status: '',
      streak: 0,
      field: '',
    });
  }
  function scores(entries) {
    scoreShown = Array.isArray(entries);
    byId('standings').hidden = !scoreShown;
    if (scoreShown) standings(byId('standings-content'), entries);
  }
  function loading(message, fraction) {
    showScreen('loading');
    byId('load-message').textContent = message || 'Loading the campus…';
    const p = byId('load-progress');
    if (Number.isFinite(fraction)) p.value = clamp(fraction, 0, 1);
    else p.removeAttribute('value');
  }
  function result(r = {}) {
    clearDialog();
    showScreen('result');
    byId('result-title').textContent = r.title || 'Round complete';
    note('result-message', r.subtitle);
    byId('result-river').textContent = r.river ?? 0;
    byId('result-quad').textContent = r.quad ?? 0;
    byId('result-river-label').textContent = r.riverLabel || 'River';
    byId('result-quad-label').textContent = r.quadLabel || 'Quad';
    standings(byId('result-standings'), r.players);
    byId('rematch').disabled = r.canRematch === false || r.host === false;
    byId('rematch').firstChild.nodeValue =
      (r.rematchLabel || (r.host === false ? 'Awaiting host' : 'Play again')) + ' ';
  }
  chooseMode(options.room ? 'join' : 'solo');
  home(options.room ? { room: options.room } : {});
  return {
    home,
    lobby,
    game,
    hud,
    loading,
    result,
    scores,
    pause: () => {
      scores(null);
      pop('pause');
    },
    error: (message) => {
      byId('error-message').textContent = String(message || 'The connection could not be completed.');
      pop('error');
    },
    get settings() {
      return { ...config };
    },
    get screen() {
      return screen;
    },
    get name() {
      return name();
    },
    canvas: byId('arena'),
  };
}
