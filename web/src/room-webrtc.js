// Keep the directory and manual path on the same published STUN and TURN
// services. TCP on each TURN endpoint also serves networks that restrict UDP.
export async function defaultIceConfig() {
  const { util } = await import('peerjs');
  const defaults = util.defaultConfig;
  const iceServers = defaults.iceServers.map((server) => {
    const urls = [server.urls].flat();
    const alternatives = urls
      .filter((url) => /^turn:/i.test(url))
      .map((url) =>
        url.includes('transport=')
          ? url.replace(/transport=[^&]+/i, 'transport=tcp')
          : url + (url.includes('?') ? '&' : '?') + 'transport=tcp'
      );
    return { ...server, urls: [...new Set([...urls, ...alternatives])] };
  });
  return { ...defaults, iceServers };
}
const format = 'BW1.';

function pack(room, ticket, description) {
  const json = JSON.stringify({ room, ticket, type: description.type, sdp: description.sdp });
  return (
    format +
    btoa(Array.from(new TextEncoder().encode(json), (b) => String.fromCharCode(b)).join(''))
      .replaceAll('+', '-')
      .replaceAll('/', '_')
      .replace(/=+$/, '')
  );
}

function unpack(text, type) {
  const clean = String(text || '').trim();
  if (!clean.startsWith(format) || clean.length > 120_000)
    throw new Error('Paste a Book Warfare ' + type + ' code.');
  try {
    const bytes = Uint8Array.from(
      atob(clean.slice(format.length).replaceAll('-', '+').replaceAll('_', '/')),
      (c) => c.charCodeAt(0)
    );
    const data = JSON.parse(new TextDecoder().decode(bytes));
    if (
      data.type !== type ||
      !/^bw-[a-z0-9]{16}$/.test(data.room) ||
      !/^[a-z0-9]{16}$/.test(data.ticket) ||
      typeof data.sdp !== 'string' ||
      !data.sdp.startsWith('v=0') ||
      !data.sdp.includes('m=application')
    )
      throw new Error();
    return data;
  } catch {
    throw new Error('That code is incomplete or is not a Book Warfare ' + type + '.');
  }
}

export function randomCode() {
  return Array.from(crypto.getRandomValues(new Uint8Array(8)), (n) => n.toString(16).padStart(2, '0')).join(
    ''
  );
}

async function localDescription(pc, description) {
  await pc.setLocalDescription(description);
  if (pc.iceGatheringState !== 'complete') {
    await new Promise((resolve) => {
      const done = () => {
        clearTimeout(timer);
        pc.removeEventListener('icegatheringstatechange', changed);
        pc.removeEventListener('connectionstatechange', changed);
        resolve();
      };
      const changed = () => {
        if (pc.iceGatheringState === 'complete' || pc.connectionState === 'closed') done();
      };
      const timer = setTimeout(done, 7000);
      pc.addEventListener('icegatheringstatechange', changed);
      pc.addEventListener('connectionstatechange', changed);
      changed();
    });
  }
  if (!pc.localDescription?.sdp.includes('a=candidate:') || pc.signalingState === 'closed') {
    throw new Error('No network route was found. Try another network or the invite link.');
  }
  return pc.localDescription;
}

export function bindPeerChannel(connection, attach) {
  const channel = {
    send: (text) => connection.send(text),
    buffered: () => connection.dataChannel?.bufferedAmount || 0,
    close: () => connection.close(),
  };
  const events = attach(channel);
  connection.on('data', events.message);
  connection.on('open', events.open);
  connection.on('close', events.close);
  connection.on('error', events.close);
  if (connection.open) events.open();
}

function bindRawChannel(pc, dataChannel, attach) {
  const events = attach({
    send: (text) => dataChannel.send(text),
    buffered: () => dataChannel.bufferedAmount,
    close: () => {
      dataChannel.close();
      pc.close();
    },
  });
  dataChannel.addEventListener('message', (event) => events.message(event.data));
  dataChannel.addEventListener('open', events.open);
  dataChannel.addEventListener('close', events.close);
  dataChannel.addEventListener('error', events.close);
  if (dataChannel.readyState === 'open') events.open();
}

// Manual signaling exchanges ICE candidates together with the session description.
// The offer and answer travel by whichever text-sharing service the players use.
export function manualSignaling({ room, host, attach, status, rtcConfig }) {
  let pending = null,
    guestPeer = null,
    closed = false;
  const peers = new Map();
  async function create() {
    const config = rtcConfig || (await defaultIceConfig());
    if (closed) throw new Error('This room has closed.');
    if (typeof RTCPeerConnection !== 'function')
      throw new Error('This browser does not support WebRTC rooms.');
    const pc = new RTCPeerConnection(config);
    let timeout = null;
    const recycle = () => {
      clearTimeout(timeout);
      if (pending?.pc === pc) pending = null;
      if (guestPeer === pc) guestPeer = null;
      peers.delete(pc);
    };
    pc.addEventListener('connectionstatechange', () => {
      if (pc.connectionState === 'connected') {
        clearTimeout(timeout);
        if (pending?.pc === pc) pending = null;
      } else if (['failed', 'closed'].includes(pc.connectionState)) {
        const failed = pc.connectionState === 'failed';
        recycle();
        if (failed) {
          pc.close();
          status('Direct connection failed. Try a shared network or a new invite.');
        }
      }
    });
    // Allow time to send codes through a separate app.
    timeout = setTimeout(() => {
      if (pc.connectionState !== 'connected') {
        recycle();
        pc.close();
        status('The connection code expired. Create a fresh offer.');
      }
    }, 5 * 60_000);
    const entry = {
      pc,
      cancel() {
        recycle();
        pc.close();
      },
    };
    peers.set(pc, entry);
    return entry;
  }

  return {
    async makeOffer() {
      if (!host) throw new Error('Only the host creates offers.');
      const entry = await create(),
        { pc } = entry;
      pending?.cancel();
      const ticket = randomCode();
      pending = { ...entry, ticket };
      bindRawChannel(pc, pc.createDataChannel('book-warfare'), attach);
      try {
        const desc = await localDescription(pc, await pc.createOffer());
        return pack(room, ticket, desc);
      } catch (error) {
        entry.cancel();
        throw error;
      }
    },
    async answerOffer(value) {
      if (host) throw new Error('The guest answers the host’s offer.');
      const offer = unpack(value, 'offer');
      if (guestPeer?.connectionState === 'connected') throw new Error('You are already connected.');
      const entry = await create(),
        { pc } = entry;
      if (guestPeer) peers.get(guestPeer)?.cancel();
      guestPeer = pc;
      pc.addEventListener('datachannel', (event) => bindRawChannel(pc, event.channel, attach), {
        once: true,
      });
      try {
        await pc.setRemoteDescription({ type: offer.type, sdp: offer.sdp });
        const desc = await localDescription(pc, await pc.createAnswer());
        return pack(offer.room, offer.ticket, desc);
      } catch (error) {
        entry.cancel();
        throw error;
      }
    },
    async acceptAnswer(value) {
      const answer = unpack(value, 'answer');
      if (!host || !pending || answer.room !== room || answer.ticket !== pending.ticket) {
        throw new Error('That answer does not match the current offer. Share a fresh offer.');
      }
      if (pending.pc.signalingState !== 'have-local-offer')
        throw new Error('This answer has already been applied.');
      await pending.pc.setRemoteDescription({ type: answer.type, sdp: answer.sdp });
    },
    close() {
      closed = true;
      for (const entry of peers.values()) entry.cancel();
      peers.clear();
    },
  };
}
