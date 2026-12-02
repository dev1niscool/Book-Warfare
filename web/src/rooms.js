import { HostLobby, playerName } from './room-lobby.js';
import { bindPeerChannel, defaultIceConfig, manualSignaling, randomCode } from './room-webrtc.js';

const protocol = 1;
const maxWireLength = 160_000;
const invitePattern = /^bw-[a-z0-9]{16}$/;
const noop = () => {};
const delayClose = (channel) => setTimeout(() => channel.close(), 180);

export function roomCode(value) {
  const text = String(value || '').trim();
  if (invitePattern.test(text)) return text;
  try {
    const code = new URL(text).searchParams.get('room') || '';
    return invitePattern.test(code) ? code : '';
  } catch {
    return '';
  }
}

function cleanIntent(value) {
  if (!value || typeof value !== 'object') return null;
  const finite = (key) => (Number.isFinite(value[key]) ? value[key] : 0);
  const axis = (key) => Math.max(-1, Math.min(1, finite(key)));
  return {
    forward: axis('forward'),
    strafe: axis('strafe'),
    yaw: finite('yaw') % (2 * Math.PI),
    pitch: Math.max(-Math.PI / 2, Math.min(Math.PI / 2, finite('pitch'))),
    fire: value.fire === true,
    jump: value.jump === true,
    sprint: value.sprint === true,
  };
}

/**
 * Callbacks: onState(state), onStatus({message,inviteUrl,connected}),
 * onIntent(playerId,input) on the host, onSnapshot(snapshot) on guests,
 * onError(message) for admission failures, onClose(message) on host departure.
 * Pass role, name, mode ('duel' or 'team'), field index, and an invite URL or code.
 * state.players lists id, name, slot, team, ready and loaded for each human.
 * setReady(boolean) readies a seat; host setField(index) clears the roster’s readiness.
 * Every player loads state.field in phase 'loading' and calls ackLoaded(state.round).
 * Only 'playing' accepts inputs and snapshots. The host calls finish(result),
 * then rematch() to open its existing room for another round.
 * For manual signaling, send the host’s makeOffer() text to the guest, return
 * answerOffer(text) to the host and call acceptAnswer(text). All three are async.
 */
export function createRoom(options = {}) {
  const {
    role = 'host',
    mode = 'duel',
    name = 'Book',
    field = 0,
    invite = '',
    onState = noop,
    onStatus = noop,
    onIntent = noop,
    onSnapshot = noop,
    onError = noop,
    onClose = noop,
    autoSignal = true,
    signalOptions = {},
    rtcConfig,
  } = options;
  const host = role === 'host';
  const lobby = host ? new HostLobby(name, mode, field) : null;
  const code = host ? 'bw-' + randomCode() : roomCode(invite);
  let state = lobby ? structuredClone(lobby.state) : null;
  let status = { message: '', inviteUrl: '', connected: false };
  let selfId = host ? 'host' : null,
    server = null,
    peer = null,
    closed = false;
  let clock = null,
    reconnect = null,
    directoryTimeout = null;
  const channels = new Set(),
    byPlayer = new Map();

  function report(message, changes = {}) {
    if (closed) return;
    status = { ...status, message, ...changes };
    onStatus({ ...status });
  }

  function transmit(link, packet, transient = false) {
    if (!link?.open || !channels.has(link)) return false;
    if (transient && link.wire.buffered() > 96_000) return false;
    try {
      const text = JSON.stringify(packet);
      if (text.length > maxWireLength) return false;
      link.wire.send(text);
      return true;
    } catch {
      disconnect(link);
      return false;
    }
  }

  function publish() {
    if (!host || closed) return;
    state = structuredClone(lobby.state);
    // Send before invoking game code. A loading callback may acknowledge
    // immediately when the same field is already cached.
    for (const link of byPlayer.values()) transmit(link, { t: 'state', state });
    onState(state);
  }

  function disconnect(link) {
    if (!channels.delete(link)) return;
    clearTimeout(link.timeout);
    link.wire.close();
    if (closed) return;
    if (host && byPlayer.get(link.player) === link) {
      byPlayer.delete(link.player);
      if (lobby.depart(link.player)) publish();
      report(lobby.state.notice, { connected: !!status.inviteUrl || byPlayer.size > 0 });
    } else if (!host && server === link) {
      server = null;
      if (selfId) {
        close();
        onClose('The host left the room.');
      } else if (!link.refused) {
        report('Could not reach the host. Retry the invite or use a connection code.', { connected: false });
      }
    }
  }

  function admit(link, packet) {
    let reason;
    if (packet.t !== 'hello' || packet.v !== protocol)
      reason = 'Room versions differ. Reload the game and try again.';
    else {
      try {
        link.player = lobby.admit(packet.name);
      } catch (error) {
        reason = error.message;
      }
    }
    if (reason) {
      link.refused = true;
      transmit(link, { t: 'reject', reason });
      delayClose(link.wire);
      return;
    }
    clearTimeout(link.timeout);
    byPlayer.set(link.player, link);
    transmit(link, { t: 'welcome', id: link.player, v: protocol });
    publish();
    report('Connected to ' + (byPlayer.size + 1) + ' players.', { connected: true });
  }

  function receive(link, raw) {
    if (closed || !link.open || link.refused || typeof raw !== 'string' || raw.length > maxWireLength) return;
    let packet;
    try {
      packet = JSON.parse(raw);
    } catch {
      return;
    }
    if (!packet || typeof packet !== 'object') return;
    if (host) {
      if (!link.player) {
        admit(link, packet);
        return;
      }
      if (packet.t === 'leave') {
        disconnect(link);
        return;
      }
      if (
        packet.t === 'ready' &&
        packet.revision === state.revision &&
        lobby.ready(link.player, packet.value, performance.now())
      )
        publish();
      if (packet.t === 'loaded' && lobby.loaded(link.player, packet.round)) publish();
      if (packet.t === 'input' && state.phase === 'playing' && packet.round === state.round) {
        const input = cleanIntent(packet.input);
        if (input) onIntent(link.player, input);
      }
      return;
    }
    if (link !== server) return;
    if (packet.t === 'reject') {
      link.refused = true;
      const message = String(packet.reason || 'Could not join this room.').slice(0, 180);
      disconnect(link);
      report(message, { connected: false });
      onError(message);
    } else if (packet.t === 'welcome' && packet.v === protocol && !selfId && /^p\d+$/.test(packet.id)) {
      clearTimeout(link.timeout);
      selfId = packet.id;
      report('Joined the room.', { connected: true });
    } else if (packet.t === 'state' && selfId && Array.isArray(packet.state?.players)) {
      state = packet.state;
      onState(state);
    } else if (packet.t === 'snapshot' && state?.phase === 'playing' && packet.round === state.round) {
      onSnapshot(packet.snapshot);
    } else if (packet.t === 'closed' && selfId) {
      close();
      onClose('The host closed the room.');
    }
  }

  function attach(wire) {
    const link = { wire, open: false, player: null, refused: false, timeout: null };
    channels.add(link);
    function open() {
      if (closed || !channels.has(link)) {
        wire.close();
        return;
      }
      if (link.open) return;
      link.open = true;
      if (!host) {
        if (server && server !== link) {
          disconnect(link);
          return;
        }
        server = link;
        transmit(link, { t: 'hello', v: protocol, name: playerName(name) });
      }
      link.timeout = setTimeout(() => disconnect(link), 12_000);
    }
    return { open, message: (raw) => receive(link, raw), close: () => disconnect(link) };
  }

  const manual = manualSignaling({
    host,
    room: code,
    attach,
    rtcConfig,
    status: (message) => report(message),
  });

  async function startDirectory() {
    if (!autoSignal || (!host && !code)) {
      report(
        host
          ? 'Manual room ready. Create an offer for your friend.'
          : 'Paste the host’s offer to create a connection answer.'
      );
      if (!host && invite && !code) onError('Enter the complete invite link or room code.');
      return;
    }
    report(host ? 'Opening invite link…' : 'Contacting the host…');
    directoryTimeout = setTimeout(() => {
      if (!selfId || (host && !status.inviteUrl))
        report('Invite service is taking longer than usual. Connection codes are available.');
    }, 8500);
    try {
      const { Peer } = await import('peerjs');
      const config = signalOptions.config || rtcConfig || (await defaultIceConfig());
      if (closed) return;
      peer = new Peer(host ? code : undefined, { debug: 0, ...signalOptions, config });
      peer.on('open', () => {
        if (closed) return;
        clearTimeout(directoryTimeout);
        if (host) {
          const url = new URL(location.href);
          url.search = '';
          url.hash = '';
          url.searchParams.set('room', code);
          report('Invite link ready.', { inviteUrl: url.href, connected: true });
        } else if (!server) {
          report('Connecting to the host…');
          const connection = peer.connect(code, {
            reliable: true,
            serialization: 'raw',
            label: 'book-warfare',
          });
          bindPeerChannel(connection, attach);
          directoryTimeout = setTimeout(() => {
            if (!selfId) report('The host has not answered. Try the manual connection codes.');
          }, 15_000);
        }
      });
      peer.on('connection', (connection) => {
        if (host && !closed && channels.size < 12) bindPeerChannel(connection, attach);
        else connection.close();
      });
      peer.on('disconnected', () => {
        if (closed) return;
        report(
          host
            ? 'Invite service disconnected. Existing connections stay open.'
            : 'Invite service disconnected.',
          { inviteUrl: '', connected: host ? byPlayer.size > 0 : !!selfId }
        );
        clearTimeout(reconnect);
        reconnect = setTimeout(() => {
          if (!closed && peer && !peer.destroyed && peer.disconnected) peer.reconnect();
        }, 2500);
      });
      peer.on('error', (error) => {
        if (closed || (!host && selfId)) return;
        clearTimeout(directoryTimeout);
        if (error.type === 'peer-unavailable') {
          report('Room is offline or the invite has expired. Check the link or use manual codes.');
        } else {
          report('Invite service unavailable. Use manual connection codes.', {
            inviteUrl: '',
            connected: host && byPlayer.size > 0,
          });
        }
      });
    } catch {
      report('Invite service unavailable. Use manual connection codes.');
    }
  }

  function close() {
    if (closed) return;
    if (host) {
      for (const link of byPlayer.values()) transmit(link, { t: 'closed' });
    } else if (server) transmit(server, { t: 'leave' });
    closed = true;
    clearInterval(clock);
    clearTimeout(reconnect);
    clearTimeout(directoryTimeout);
    for (const link of [...channels]) disconnect(link);
    peer?.destroy();
    manual.close();
    status = { message: 'Room closed.', inviteUrl: '', connected: false };
  }

  queueMicrotask(() => {
    if (closed) return;
    if (host) {
      publish();
      clock = setInterval(() => {
        if (lobby.tick(performance.now())) publish();
      }, 100);
    }
    void startDirectory();
  });

  return {
    get role() {
      return role;
    },
    get selfId() {
      return selfId;
    },
    get state() {
      return state;
    },
    get status() {
      return { ...status };
    },
    setReady(value) {
      if (closed) return;
      if (!host) transmit(server, { t: 'ready', value, revision: state?.revision });
      else if (lobby.ready('host', value, performance.now())) publish();
    },
    setField(value) {
      if (!closed && host && lobby.setField(value)) publish();
    },
    ackLoaded(round) {
      if (closed) return;
      if (!host) transmit(server, { t: 'loaded', round });
      else if (lobby.loaded('host', round)) publish();
    },
    sendIntent(value) {
      if (closed || state?.phase !== 'playing') return;
      const input = cleanIntent(value);
      if (!input) return;
      if (host) onIntent('host', input);
      else transmit(server, { t: 'input', round: state.round, input }, true);
    },
    sendSnapshot(snapshot) {
      if (closed || !host || state.phase !== 'playing') return;
      for (const link of byPlayer.values())
        transmit(link, { t: 'snapshot', round: state.round, snapshot }, true);
    },
    finish(result) {
      if (!closed && host && lobby.finish(result)) publish();
    },
    rematch() {
      if (!closed && host && state.phase === 'results' && lobby.reset()) publish();
    },
    makeOffer: manual.makeOffer,
    answerOffer: manual.answerOffer,
    acceptAnswer: manual.acceptAnswer,
    close,
  };
}
