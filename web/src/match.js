// The host owns positions, page turns, and the clock. The network supplies only controls.
const ROUND_SECONDS = 180;
const WARD_SECONDS = 1.5;
const RESPAWN_SECONDS = 3;
const CAST_INTERVAL = 0.38;
const BOLT_SPEED = 18.5;
const BOLT_LIFE = 2.4;
const BOLT_RADIUS = 0.11;
const BOOK_RADIUS = 0.46;
const FOOT_RADIUS = 0.34;
const EYE_HEIGHT = 1.56;
const BINDING_HEIGHT = 1.29;
const MAX_STEP_UP = 0.55;
const TAU = 2 * Math.PI;
const EPS = 1e-8;
const BOT_NAMES = [
  'Annenberg Tray',
  'Quad Shuttle',
  'HOLLIS Hold',
  'Lamont Reserve',
  'Widener Folio',
  'Hollis Footnote',
];

const clamp = (n, low, high) => Math.max(low, Math.min(high, n));
const finite = (n, fallback = 0) => (Number.isFinite(n) ? n : fallback);
const wrapAngle = (a) => Math.atan2(Math.sin(a), Math.cos(a));
const turnToward = (a, b, step) => wrapAngle(a + clamp(wrapAngle(b - a), -step, step));
const distance = (a, b) => Math.hypot(a.x - b.x, a.z - b.z);
const requestedTeam = (v) => (v === 0 || v === 'river' ? 0 : v === 1 || v === 'quad' ? 1 : -1);

function roster(mode, players) {
  const limit = mode === 'team' ? 6 : 2;
  if (
    !Array.isArray(players) ||
    players.length > limit ||
    (mode === 'practice' && players.length !== 1) ||
    (mode === 'duel' && players.length !== 2)
  ) {
    throw new RangeError('This playlist needs a valid number of players.');
  }
  const counts = [0, 0];
  const ids = new Set();
  const result = [];
  function add(id, name, requested, bot) {
    if (!id || ids.has(id)) throw new TypeError('Contestants need unique IDs.');
    const preferred = requestedTeam(requested);
    const team = preferred >= 0 && counts[preferred] < limit / 2 ? preferred : Number(counts[0] > counts[1]);
    const lane = counts[team]++;
    ids.add(id);
    result.push({ id, name, team, lane, bot });
  }
  for (const p of players) {
    if (!p || (typeof p.id !== 'string' && typeof p.id !== 'number'))
      throw new TypeError('Missing contestant ID.');
    add(String(p.id), String(p.name || 'Visiting Folio').slice(0, 32), p.team, false);
  }
  for (let i = 0; result.length < limit; i++) {
    const id = 'bot-' + (i + 1);
    if (!ids.has(id)) add(id, BOT_NAMES[i % BOT_NAMES.length], -1, true);
  }
  return result;
}

// The renderer draws an animated book around this compact binding. Sweep relative to its
// motion in this same tick so an ink drop and a moving book cannot pass between samples.
function bookIntersection(bolt, dx, dy, dz, book, tickFraction) {
  const px = bolt.x - book.oldX,
    py = bolt.y - book.oldY - BINDING_HEIGHT,
    pz = bolt.z - book.oldZ;
  const vx = dx - (book.x - book.oldX) * tickFraction;
  const vy = dy - (book.y - book.oldY) * tickFraction;
  const vz = dz - (book.z - book.oldZ) * tickFraction;
  const c = px * px + py * py + pz * pz - (BOOK_RADIUS + BOLT_RADIUS) ** 2;
  if (c <= 0) return 0;
  const a = vx * vx + vy * vy + vz * vz;
  const b = px * vx + py * vy + pz * vz;
  if (a < EPS || b >= 0) return Infinity;
  const disc = b * b - a * c;
  if (disc < 0) return Infinity;
  const entry = (-b - Math.sqrt(disc)) / a;
  return entry >= 0 && entry <= 1 ? entry : Infinity;
}

export function createMatch({
  campus,
  venueIndex = 0,
  mode = 'practice',
  players = [{ id: 'host', name: 'Visiting Folio' }],
}) {
  if (!['duel', 'practice', 'team'].includes(mode)) throw new RangeError('Unknown playlist.');
  venueIndex = Number(venueIndex);
  const venue = Number.isInteger(venueIndex) && campus?.venues?.[venueIndex];
  if (!venue || !Number.isFinite(venue.x) || !Number.isFinite(venue.z))
    throw new RangeError('Unknown campus field.');
  const fieldY = finite(venue.y);
  const radius = Math.max(2, finite(venue.radius, 10));
  const target = mode === 'team' ? 25 : 10;
  const actors = roster(mode, players).map((a, i) => ({
    ...a,
    index: i,
    x: venue.x,
    y: fieldY,
    z: venue.z,
    vx: 0,
    vy: 0,
    vz: 0,
    yaw: 0,
    pitch: 0,
    oldX: venue.x,
    oldY: fieldY,
    oldZ: venue.z,
    grounded: false,
    jumpHeld: false,
    alive: false,
    pages: 3,
    wardUntil: 0,
    returnAt: 0,
    nextCast: 0,
    lives: 0,
    kills: 0,
    deaths: 0,
    assists: 0,
    streak: 0,
    contributors: new Map(),
    brain: {
      phase: i * 1.62,
      turn: i % 2 ? 1 : -1,
      target: null,
      thinkAt: i * 0.041,
      fireAt: 0.5 + i * 0.14,
      hopAt: 5 + i * 1.21,
      stuck: 0,
    },
  }));
  const score = [0, 0];
  let time = 0,
    ended = false,
    winner = null,
    nextBolt = 0,
    nextEvent = 0;
  let projectiles = [];
  const events = [];

  function floorAt(x, z, nearY) {
    return finite(campus.groundAt(x, z, nearY), fieldY);
  }
  function openAt(x, z, y) {
    return campus.canMove(x, z, y, FOOT_RADIUS);
  }
  function worldHit(x, y, z, dx, dy, dz, r) {
    const t = campus.traceSegment(x, y, z, x + dx, y + dy, z + dz, r);
    return Number.isFinite(t) && t >= 0 && t <= 1 ? t : Infinity;
  }
  function event(type, a, other, x, y, z) {
    events.push({
      id: ++nextEvent,
      type,
      time,
      x,
      y,
      z,
      actorId: a?.id ?? null,
      targetId: other?.id ?? null,
      team: a?.team ?? -1,
      streak: a?.streak || 0,
    });
    if (events.length > 24) events.shift();
  }
  function finish() {
    if (ended) return;
    ended = true;
    winner = score[0] === score[1] ? -1 : Number(score[1] > score[0]);
    projectiles.length = 0;
    event('end', null, null, venue.x, fieldY, venue.z);
  }
  function spawn(a, initial) {
    // Each house starts on its side of the surveyed clearing. Rotate subsequent entries
    // and reject occupied footprints, including those already chosen in this same tick.
    const laneAngle = mode === 'team' ? (a.lane - 1) * 0.55 : 0;
    const base = a.team * Math.PI + laneAngle + Math.sin(a.lives * 2.4) * 0.45;
    let x = venue.x,
      y = floorAt(x, venue.z, fieldY),
      z = venue.z;
    for (let i = 0; i < 18; i++) {
      const angle = base + (i ? Math.ceil(i / 2) * (i % 2 ? 0.32 : -0.32) : 0);
      const r = radius * (i < 11 ? 0.66 : 0.4);
      const sx = venue.x + r * Math.sin(angle),
        sz = venue.z + r * Math.cos(angle);
      const sy = floorAt(sx, sz, fieldY);
      if (
        !openAt(sx, sz, sy) ||
        actors.some((b) => b !== a && b.alive && Math.hypot(sx - b.x, sz - b.z) < 1.4)
      )
        continue;
      x = sx;
      y = sy;
      z = sz;
      break;
    }
    Object.assign(a, {
      x,
      y,
      z,
      oldX: x,
      oldY: y,
      oldZ: z,
      vx: 0,
      vy: 0,
      vz: 0,
      yaw: Math.atan2(venue.x - x, z - venue.z),
      pitch: 0,
      alive: true,
      grounded: true,
      jumpHeld: false,
      pages: 3,
      wardUntil: time + WARD_SECONDS,
      returnAt: 0,
      nextCast: time + WARD_SECONDS,
    });
    a.contributors.clear();
    a.lives++;
    a.brain.target = null;
    a.brain.thinkAt = time;
    if (!initial) event('respawn', a, null, x, y + BINDING_HEIGHT, z);
  }
  for (const a of actors) spawn(a, true);

  function botControls(a, dt) {
    const brain = a.brain;
    if (time >= brain.thinkAt) {
      let closest = null,
        best = Infinity;
      for (const opponent of actors) {
        if (!opponent.alive || opponent.team === a.team || opponent.wardUntil > time) continue;
        const dist = distance(a, opponent);
        if (dist >= best) continue;
        const blocked =
          worldHit(
            a.x,
            a.y + EYE_HEIGHT,
            a.z,
            opponent.x - a.x,
            opponent.y + BINDING_HEIGHT - a.y - EYE_HEIGHT,
            opponent.z - a.z,
            0
          ) !== Infinity;
        if (!blocked) {
          closest = opponent;
          best = dist;
        }
      }
      brain.target = closest;
      brain.thinkAt = time + 0.26 + a.index * 0.017;
    }
    const rival = brain.target?.alive ? brain.target : null;
    // Orbit an outdoor clearing in staggered lanes, following a rival who wanders away.
    const follow = rival && distance(rival, venue) > radius * 1.4;
    const cx = follow ? rival.x : venue.x,
      cz = follow ? rival.z : venue.z;
    brain.phase += brain.turn * dt * (0.39 + 0.04 * (a.index % 3));
    const lane = radius * (0.41 + 0.087 * (a.index % 4));
    const gx = cx + lane * Math.sin(brain.phase),
      gz = cz + lane * Math.cos(brain.phase);
    const length = Math.hypot(gx - a.x, gz - a.z);
    const scale = length > EPS ? Math.min(0.72, length * 0.4) / length : 0;
    const mx = (gx - a.x) * scale,
      mz = (gz - a.z) * scale;
    let desiredYaw = length > 0.1 ? Math.atan2(mx, -mz) : a.yaw,
      desiredPitch = 0;
    let cast = false;
    if (rival) {
      const dist = distance(a, rival);
      const lead = Math.min(0.9, dist / BOLT_SPEED) * (0.8 + 0.09 * (a.index % 3));
      const aimX = rival.x + rival.vx * lead - a.x;
      const aimZ = rival.z + rival.vz * lead - a.z;
      const aimY = rival.y + BINDING_HEIGHT + rival.vy * lead * 0.4 - a.y - EYE_HEIGHT;
      desiredYaw = Math.atan2(aimX, -aimZ) + 0.024 * Math.sin(time * 2.4 + a.index * 1.9);
      desiredPitch = Math.atan2(aimY, Math.hypot(aimX, aimZ));
      cast =
        dist < BOLT_SPEED * BOLT_LIFE &&
        time >= brain.fireAt &&
        time >= a.wardUntil &&
        Math.abs(wrapAngle(desiredYaw - a.yaw)) < 0.13 &&
        Math.abs(desiredPitch - a.pitch) < 0.13;
      if (cast) brain.fireAt = time + 0.69 + 0.17 * (1 + Math.sin(time + a.index * 2));
    }
    const yaw = turnToward(a.yaw, desiredYaw, dt * 3.8);
    const pitch = a.pitch + clamp(desiredPitch - a.pitch, -dt * 3, dt * 3);
    const jump = time >= brain.hopAt && a.grounded;
    if (jump) brain.hopAt = time + 6.3 + (a.index % 4) * 0.63;
    return {
      yaw,
      pitch,
      forward: mx * Math.sin(yaw) - mz * Math.cos(yaw),
      strafe: mx * Math.cos(yaw) + mz * Math.sin(yaw),
      jump,
      fire: cast,
    };
  }

  function walk(a, dx, dz) {
    function move(x, z) {
      const surface = floorAt(x, z, a.y);
      if (surface - a.y > MAX_STEP_UP + EPS || !openAt(x, z, Math.max(a.y, surface))) return false;
      a.x = x;
      a.z = z;
      if (a.grounded && surface >= a.y - 0.18) a.y = surface;
      else if (surface < a.y - 0.18) a.grounded = false;
      return true;
    }
    // Try the actual diagonal first. Slide along the unobstructed axis at corners.
    if (!move(a.x + dx, a.z + dz)) {
      if (dx !== 0) move(a.x + dx, a.z);
      if (dz !== 0) move(a.x, a.z + dz);
    }
  }
  function steer(a, input, dt) {
    a.yaw = wrapAngle(finite(input.yaw, a.yaw));
    a.pitch = clamp(finite(input.pitch, a.pitch), -1.48, 1.48);
    let f = clamp(finite(input.forward), -1, 1),
      r = clamp(finite(input.strafe), -1, 1);
    const length = Math.max(1, Math.hypot(f, r));
    f /= length;
    r /= length;
    const speed = input.sprint === true ? 9.65 : 6.25;
    const dx = (f * Math.sin(a.yaw) + r * Math.cos(a.yaw)) * speed * dt;
    const dz = (-f * Math.cos(a.yaw) + r * Math.sin(a.yaw)) * speed * dt;
    if (dx || dz) walk(a, dx, dz);
    if (input.jump === true && !a.jumpHeld && a.grounded) {
      a.vy = 5;
      a.grounded = false;
    }
    a.jumpHeld = input.jump === true;
    if (!a.grounded) {
      const dy = a.vy * dt - 4.9 * dt * dt;
      a.vy -= 9.8 * dt;
      const ceiling = dy > 0 ? worldHit(a.x, a.y + 1.72, a.z, 0, dy, 0, 0.07) : Infinity;
      if (ceiling !== Infinity) {
        a.y += dy * Math.max(0, ceiling - 0.015);
        a.vy = 0;
      } else a.y += dy;
      const floor = floorAt(a.x, a.z, Math.max(a.oldY, a.y));
      if (a.vy <= 0 && a.y <= floor) {
        a.y = floor;
        a.vy = 0;
        a.grounded = true;
      }
    } else a.vy = 0;
    a.vx = (a.x - a.oldX) / dt;
    a.vz = (a.z - a.oldZ) / dt;
    if (a.bot) {
      a.brain.stuck = (dx || dz) && Math.abs(a.vx) + Math.abs(a.vz) < 0.09 ? a.brain.stuck + dt : 0;
      if (a.brain.stuck > 0.55) {
        a.brain.phase += 0.85;
        a.brain.turn *= -1;
        a.brain.hopAt = time;
        a.brain.stuck = 0;
      }
    }
  }
  function cast(a) {
    if (a.wardUntil > time + EPS || a.nextCast > time + EPS) return;
    const c = Math.cos(a.pitch);
    projectiles.push({
      id: ++nextBolt,
      owner: a,
      team: a.team,
      x: a.x,
      y: a.y + EYE_HEIGHT,
      z: a.z,
      vx: Math.sin(a.yaw) * c * BOLT_SPEED,
      vy: Math.sin(a.pitch) * BOLT_SPEED,
      vz: -Math.cos(a.yaw) * c * BOLT_SPEED,
      born: time,
      expires: time + BOLT_LIFE,
    });
    a.nextCast = time + CAST_INTERVAL;
    event('cast', a, null, a.x, a.y + EYE_HEIGHT, a.z);
  }
  function turnPage(bolt, book) {
    const caster = bolt.owner;
    book.pages--;
    if (book.pages > 0) {
      book.contributors.set(caster, time);
      event('hit', caster, book, bolt.x, bolt.y, bolt.z);
      return;
    }
    book.alive = false;
    book.deaths++;
    book.streak = 0;
    book.vx = book.vy = book.vz = 0;
    book.returnAt = time + RESPAWN_SECONDS;
    caster.kills++;
    if (caster.alive) caster.streak++;
    for (const [author, at] of book.contributors) {
      if (author !== caster && time - at <= 8) author.assists++;
    }
    book.contributors.clear();
    score[caster.team]++;
    event('kill', caster, book, bolt.x, bolt.y, bolt.z);
    if (caster.alive && [3, 5, 8].includes(caster.streak))
      event('streak', caster, book, bolt.x, bolt.y, bolt.z);
    if (score[caster.team] >= target) finish();
  }
  function fly(dt) {
    // Keep earlier casts first when two impacts occur in the same simulation tick.
    const flying = [];
    for (const bolt of projectiles) {
      const step = Math.min(time, bolt.expires) - Math.max(time - dt, bolt.born);
      if (step <= EPS) {
        if (bolt.expires > time) flying.push(bolt);
        continue;
      }
      const dx = bolt.vx * step,
        dy = bolt.vy * step,
        dz = bolt.vz * step;
      let t = worldHit(bolt.x, bolt.y, bolt.z, dx, dy, dz, BOLT_RADIUS);
      let book = null;
      for (const other of actors) {
        if (!other.alive || other.team === bolt.team || other.wardUntil > time + EPS) continue;
        const entry = bookIntersection(bolt, dx, dy, dz, other, step / dt);
        if (entry < t) {
          t = entry;
          book = other;
        }
      }
      const travel = Math.min(1, t);
      bolt.x += dx * travel;
      bolt.y += dy * travel;
      bolt.z += dz * travel;
      if (book) turnPage(bolt, book);
      else if (t <= 1) event('wall', bolt.owner, null, bolt.x, bolt.y, bolt.z);
      else if (bolt.expires > time + EPS) flying.push(bolt);
      if (ended) return;
    }
    projectiles = flying;
  }

  function tick(dt, inputs) {
    time += dt;
    for (const a of actors) {
      if (!a.alive && time + EPS >= a.returnAt) spawn(a, false);
      a.oldX = a.x;
      a.oldY = a.y;
      a.oldZ = a.z;
    }
    for (const a of actors) {
      if (!a.alive) continue;
      const input = a.bot
        ? botControls(a, dt)
        : inputs && Object.hasOwn(inputs, a.id) && inputs[a.id] && typeof inputs[a.id] === 'object'
          ? inputs[a.id]
          : {};
      steer(a, input, dt);
      if (input.fire === true) cast(a);
    }
    fly(dt);
  }
  function update(delta, inputs = {}) {
    if (ended || !Number.isFinite(delta) || delta <= 0) return;
    const elapsed = Math.min(delta, ROUND_SECONDS - time);
    // An inactive tab must not extend the round or simulate minutes of movement using one stale input.
    const sim = Math.min(0.25, elapsed);
    time += elapsed - sim;
    // Keep forward distance below 0.22 m per movement collision query even at full sprint.
    const steps = Math.max(1, Math.ceil(sim * 48));
    for (let n = 0; n < steps && !ended; n++) tick(sim / steps, inputs);
    if (time >= ROUND_SECONDS - EPS) {
      time = ROUND_SECONDS;
      finish();
    }
    while (events.length && events[0].time < time - 4) events.shift();
  }
  function snapshot() {
    const rows = actors.map((a) => ({
      id: a.id,
      name: a.name,
      team: a.team,
      bot: a.bot,
      x: a.x,
      y: a.y,
      z: a.z,
      vx: a.vx,
      vy: a.vy,
      vz: a.vz,
      yaw: a.yaw,
      pitch: a.pitch,
      pages: a.pages,
      alive: a.alive,
      protected: a.alive && a.wardUntil > time + EPS,
      protection: Math.max(0, a.wardUntil - time),
      respawnIn: a.alive ? 0 : Math.max(0, a.returnAt - time),
      kills: a.kills,
      deaths: a.deaths,
      assists: a.assists,
      streak: a.streak,
    }));
    const results = rows
      .map(({ id, name, team, bot, kills, deaths, assists, streak }) => ({
        id,
        name,
        team,
        bot,
        kills,
        deaths,
        assists,
        streak,
      }))
      .sort(
        (a, b) =>
          b.kills - a.kills || b.assists - a.assists || a.deaths - b.deaths || a.name.localeCompare(b.name)
      );
    return {
      time,
      mode,
      venueIndex,
      target,
      remaining: Math.max(0, ROUND_SECONDS - time),
      ended,
      winner,
      score: [...score],
      actors: rows,
      results,
      projectiles: projectiles.map(({ id, owner, team, x, y, z, vx, vy, vz }) => ({
        id,
        ownerId: owner.id,
        team,
        x,
        y,
        z,
        vx,
        vy,
        vz,
      })),
      events: events.map((e) => ({ ...e })),
    };
  }
  return { update, snapshot };
}
