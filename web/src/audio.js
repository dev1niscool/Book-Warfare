// Short synthesized paper, quill and bookbinding sounds. Audio starts on the
// first user gesture and the master keeps the user's volume across rematches.
export function createAudio() {
  let ctx,
    master,
    noise,
    muted = false,
    volume = 0.7,
    disposed = false;
  let lastId = -1,
    lastTime = -1,
    lastFlutter = 0;
  const active = new Set();
  const clamp = (v, l, h) => Math.max(l, Math.min(h, v));
  function levels() {
    if (master) master.gain.setTargetAtTime(muted ? 0 : volume * 0.72, ctx.currentTime, 0.026);
  }
  async function enable() {
    if (disposed) return false;
    if (!ctx) {
      const C = globalThis.AudioContext || globalThis.webkitAudioContext;
      if (!C) return false;
      try {
        ctx = new C();
        master = ctx.createGain();
        master.gain.value = muted ? 0 : volume * 0.72;
        const limit = ctx.createDynamicsCompressor();
        limit.threshold.value = -15;
        limit.knee.value = 15;
        limit.ratio.value = 4;
        master.connect(limit);
        limit.connect(ctx.destination);
        noise = ctx.createBuffer(1, Math.floor(ctx.sampleRate * 0.42), ctx.sampleRate);
        const data = noise.getChannelData(0);
        let seed = 98051,
          last = 0;
        for (let i = 0; i < data.length; i++) {
          seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
          const white = seed / 2147483648 - 1;
          data[i] = white * 0.81 + last * 0.19;
          last = white;
        }
      } catch {
        return false;
      }
    }
    try {
      if (ctx.state !== 'running') await ctx.resume();
      return ctx.state === 'running';
    } catch {
      return false;
    }
  }
  function voice(source, when, duration, level, pan, rise, filter) {
    // Every voice owns its envelope and disconnects itself when it ends.
    if (active.size >= 80) return;
    const env = ctx.createGain(),
      amp = Math.max(0.0002, level);
    env.gain.setValueAtTime(0.0001, when);
    env.gain.exponentialRampToValueAtTime(amp, when + rise);
    env.gain.exponentialRampToValueAtTime(0.0001, when + duration);
    const out = ctx.createStereoPanner ? ctx.createStereoPanner() : ctx.createGain();
    if (out.pan) out.pan.value = pan;
    if (filter) {
      source.connect(filter);
      filter.connect(env);
    } else source.connect(env);
    env.connect(out);
    out.connect(master);
    active.add(source);
    source.onended = () => {
      active.delete(source);
      source.disconnect();
      if (filter) filter.disconnect();
      env.disconnect();
      out.disconnect();
    };
    source.start(when);
    source.stop(when + duration + 0.01);
  }
  function tone(offset, hz, end, dur, vol, pan, wave = 'sine', rise = 0.006) {
    const osc = ctx.createOscillator(),
      at = ctx.currentTime + offset;
    osc.type = wave;
    osc.frequency.setValueAtTime(hz, at);
    osc.frequency.exponentialRampToValueAtTime(end, at + dur);
    voice(osc, at, dur, vol, pan, rise);
  }
  function rustle(offset, frequency, to, dur, vol, pan, resonance = 0.7) {
    const src = ctx.createBufferSource(),
      filter = ctx.createBiquadFilter(),
      at = ctx.currentTime + offset;
    src.buffer = noise;
    src.loop = true;
    filter.type = 'bandpass';
    filter.Q.value = resonance;
    filter.frequency.setValueAtTime(frequency, at);
    filter.frequency.exponentialRampToValueAtTime(to, at + dur);
    voice(src, at, dur, vol, pan, 0.012, filter);
  }
  function play(event, v, pan, playerId, winner, playerTeam) {
    const t = (off, a, b, d, level, wave = 'sine') => tone(off, a, b, d, level * v, pan, wave);
    const n = (off, a, b, d, level) => rustle(off, a, b, d, level * v, pan);
    const team = event.team === 1 ? 1 : 0,
      shift = team ? 1.122 : 1;
    switch (event.type) {
      case 'cast':
        n(0, 2400, 5500, 0.082, 0.16);
        t(0.003, 720 * shift, 445 * shift, 0.094, 0.15);
        t(0.029, 1570 * shift, 1160 * shift, 0.094, 0.059);
        break;
      case 'wall':
        t(0, 340, 128, 0.105, 0.18);
        n(0.012, 1300, 420, 0.12, 0.1);
        break;
      case 'hit':
        n(0, 4600, 940, 0.14, 0.19);
        t(0.011, 790, 536, 0.13, 0.14, 'triangle');
        if (event.actorId === playerId) {
          t(0.025, 1250, 1235, 0.145, 0.13);
          t(0.053, 1570, 1550, 0.15, 0.075);
        }
        break;
      case 'kill':
        n(0, 3400, 540, 0.21, 0.24);
        n(0.083, 4700, 980, 0.17, 0.12);
        [392, 494, 659].forEach((f, i) => t(0.018 + i * 0.048, f, f * 0.994, 0.25, 0.14 - i * 0.017));
        break;
      case 'respawn':
        n(0, 850, 4050, 0.19, 0.14);
        [392, 587.33, 783.99].forEach((f, i) => {
          t(0.015 + i * 0.067, f * 0.97, f, 0.38, 0.12 - i * 0.017);
          t(0.023 + i * 0.067, f * 2.98, f * 2.96, 0.16, 0.025);
        });
        break;
      case 'streak':
        [587, 740, 880, 1174].forEach((f, i) => t(i * 0.061, f, f * 0.999, 0.3, 0.095));
        break;
      case 'end': {
        const phrase =
          winner === playerTeam ? [523.25, 659.25, 783.99, 1046.5] : [659.25, 587.33, 523.25, 392];
        phrase.forEach((f, i) => {
          t(i * 0.115, f, f * 0.996, 0.49, 0.16);
          t(i * 0.115, f * 2.002, f * 2.002, 0.25, 0.038);
        });
        break;
      }
    }
  }
  function update(s, localId) {
    if (!s) {
      lastId = -1;
      lastTime = -1;
      lastFlutter = 0;
      return;
    }
    const time = s.time ?? 0;
    if (lastTime >= 0 && time < lastTime - 0.15) {
      lastId = -1;
      lastFlutter = time;
    }
    const first = lastTime < 0;
    lastTime = time;
    const me = (s.actors || []).find((a) => a.id === localId),
      canHear = ctx?.state === 'running' && !muted && volume > 0 && !disposed;
    for (const e of s.events || []) {
      if (e.id <= lastId) continue;
      lastId = e.id;
      if (!canHear || !me || time - e.time > (first ? 0.3 : 1.05)) continue;
      const local = e.actorId === localId || e.targetId === localId || e.type === 'end';
      if (e.type === 'streak' && !local) continue;
      const dx = (e.x ?? me.x) - me.x,
        dz = (e.z ?? me.z) - me.z,
        d = Math.hypot(dx, dz);
      if (!local && d > 38) continue;
      const pan = local
        ? 0
        : clamp((dx * Math.cos(me.yaw || 0) + dz * Math.sin(me.yaw || 0)) / Math.max(4, d), -0.85, 0.85);
      const loudness = local ? (e.type === 'cast' ? 0.75 : 1) : 0.44 / (1 + d * 0.085);
      play(e, loudness, pan, localId, s.winner, me.team);
    }
    if (canHear && me?.alive && !s.ended) {
      const speed = Math.hypot(me.vx || 0, me.vz || 0);
      if (speed > 2.1 && time - lastFlutter > Math.max(0.37, 0.63 - speed * 0.026)) {
        lastFlutter = time;
        rustle(0, 2370, 1060, 0.1, 0.022, Math.sin(time * 7) * 0.13);
      }
    }
  }
  return {
    enable,
    update,
    setMuted(value) {
      muted = Boolean(value);
      levels();
    },
    setVolume(value) {
      const n = Number(value);
      if (Number.isFinite(n)) {
        volume = clamp(n, 0, 1);
        levels();
      }
    },
    dispose() {
      disposed = true;
      for (const voice of active) {
        try {
          voice.stop();
        } catch {}
      }
      active.clear();
      if (ctx) ctx.close().catch(() => {});
      ctx = master = noise = null;
    },
  };
}
