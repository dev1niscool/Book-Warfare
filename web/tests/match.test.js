import test from 'node:test';
import assert from 'node:assert/strict';
import { createMatch } from '../src/match.js';

const people = [
  { id: 'river', name: 'River Folio', team: 'river' },
  { id: 'quad', name: 'Quad Folio', team: 'quad' },
];
function campus(overrides = {}) {
  return {
    venues: [{ name: 'Test court', x: 0, y: 0, z: 0, radius: 10 }],
    groundAt: () => 0,
    canMove: () => true,
    traceSegment: () => null,
    ...overrides,
  };
}
function duel(world = campus()) {
  return createMatch({ campus: world, mode: 'duel', players: people });
}
function run(game, seconds, inputs = {}) {
  let left = seconds;
  while (left > 1e-9) {
    const dt = Math.min(1 / 40, left);
    game.update(dt, typeof inputs === 'function' ? inputs(game.snapshot()) : inputs);
    left -= dt;
  }
}
function aim(a, b) {
  const dx = b.x - a.x,
    dz = b.z - a.z;
  return {
    fire: true,
    yaw: Math.atan2(dx, -dz),
    pitch: Math.atan2(b.y + 1.29 - a.y - 1.56, Math.hypot(dx, dz)),
  };
}
const riverCasts = (s) => ({ river: aim(s.actors[0], s.actors[1]) });

test('playlists fill the correct seats and private duels reserve both for human opponents', () => {
  const lobby = duel().snapshot();
  assert.deepEqual(
    lobby.actors.map((a) => [a.id, a.team, a.pages, a.bot, a.protected]),
    [
      ['river', 0, 3, false, true],
      ['quad', 1, 3, false, true],
    ]
  );
  assert.equal(lobby.target, 10);
  const practice = createMatch({
    campus: campus(),
    mode: 'practice',
    players: people.slice(0, 1),
  }).snapshot();
  assert.deepEqual(
    practice.actors.map((a) => a.bot),
    [false, true]
  );
  const team = createMatch({ campus: campus(), mode: 'team', players: people }).snapshot();
  assert.equal(team.target, 25);
  assert.equal(team.actors.filter((a) => a.bot).length, 4);
  assert.equal(team.actors.filter((a) => a.team === 1).length, 3);
  assert.throws(() => createMatch({ campus: campus(), mode: 'duel', players: people.slice(0, 1) }));
  assert.throws(() => createMatch({ campus: campus(), mode: 'duel', players: [people[0], people[0]] }));
});

test('ink has flight time and advances at its stated speed until the exact range cap', () => {
  const segments = [];
  const game = duel(
    campus({
      traceSegment(x, y, z, X, Y, Z, r) {
        if (r === 0.11) segments.push(Math.hypot(X - x, Y - y, Z - z));
        return null;
      },
    })
  );
  run(game, 1.45, { river: { fire: true, yaw: Math.PI / 2 } });
  assert.equal(game.snapshot().projectiles.length, 0);
  run(game, 0.075, { river: { fire: true, yaw: Math.PI / 2 } });
  const bolt = game.snapshot().projectiles[0];
  assert.equal(bolt.ownerId, 'river');
  assert.ok(Math.abs(bolt.vx - 18.5) < 1e-8);
  run(game, 0.5);
  assert.ok(Math.abs(game.snapshot().projectiles[0].x - bolt.x - 9.25) < 1e-6);
  run(game, 2);
  assert.equal(game.snapshot().projectiles.length, 0);
  assert.ok(Math.abs(segments.reduce((a, b) => a + b, 0) - 44.4) < 1e-5);
});

test('a page turn is scored only on the third impact, followed by a three-second return and new ward', () => {
  const game = duel();
  run(game, 1.51);
  const press = riverCasts(game.snapshot());
  game.update(0.01, press);
  assert.equal(game.snapshot().actors[1].pages, 3);
  run(game, 0.8);
  assert.equal(game.snapshot().actors[1].pages, 2);
  assert.deepEqual(game.snapshot().score, [0, 0]);
  game.update(0.01, press);
  run(game, 0.4);
  game.update(0.01, press);
  run(game, 0.8);
  let s = game.snapshot();
  assert.deepEqual(s.score, [1, 0]);
  assert.equal(s.actors[0].kills, 1);
  assert.equal(s.actors[1].deaths, 1);
  assert.equal(s.actors[1].alive, false);
  assert.ok(s.events.some((e) => e.type === 'kill' && e.actorId === 'river' && e.targetId === 'quad'));
  const delay = s.actors[1].respawnIn;
  run(game, delay - 0.04);
  assert.equal(game.snapshot().actors[1].alive, false);
  run(game, 0.05);
  s = game.snapshot();
  assert.equal(s.actors[1].pages, 3);
  assert.equal(s.actors[1].protected, true);
  run(game, 1, riverCasts);
  assert.equal(game.snapshot().actors[1].pages, 3);
});

test('the nearest surface can stop a fast cast before a book, but a wall behind the book cannot', () => {
  for (const [wall, expected] of [
    [0, 3],
    [-11, 2],
  ]) {
    const game = duel(
      campus({
        traceSegment(x, y, z, X, Y, Z, r) {
          if (z <= wall || Z >= z) return null;
          const t = (wall + r - z) / (Z - z);
          return t >= 0 && t <= 1 ? t : null;
        },
      })
    );
    run(game, 1.51);
    game.update(0.01, riverCasts(game.snapshot()));
    run(game, 0.9);
    const s = game.snapshot();
    assert.equal(s.actors[1].pages, expected);
    assert.ok(s.events.some((e) => e.type === (expected === 3 ? 'wall' : 'hit')));
  }
});

test('friendly ink passes through a teammate and leaves all three pages in place', () => {
  const players = Array.from({ length: 6 }, (_, i) => ({ id: 'p' + i, name: 'Book ' + i, team: i % 2 }));
  const game = createMatch({ campus: campus(), mode: 'team', players });
  run(game, 1.6);
  const [caster, , friend] = game.snapshot().actors;
  const input = aim(caster, friend);
  game.update(0.01, { p0: input });
  run(game, 0.5);
  const s = game.snapshot();
  assert.equal(s.actors[2].pages, 3);
  assert.equal(s.projectiles.length, 1);
  assert.ok(
    Math.hypot(s.projectiles[0].x - caster.x, s.projectiles[0].z - caster.z) >
      Math.hypot(friend.x - caster.x, friend.z - caster.z)
  );
});

test('movement climbs low steps, slides against a blocked axis, and settles after jumping', () => {
  const world = campus({ groundAt: (x) => (x >= 1 ? 0.45 : 0), canMove: (x) => x < 2.5 });
  const game = duel(world);
  const start = game.snapshot().actors[0];
  run(game, 0.5, { river: { strafe: 1, forward: 1, yaw: 0, sprint: true } });
  const atWall = game.snapshot().actors[0];
  assert.ok(atWall.x >= 2.25 && atWall.x < 2.5);
  assert.equal(atWall.y, 0.45);
  assert.ok(atWall.z < start.z - 2);
  run(game, 0.27, { river: { jump: true } });
  assert.ok(game.snapshot().actors[0].y > 1.35);
  run(game, 1);
  assert.equal(game.snapshot().actors[0].y, 0.45);
  const fallback = duel(
    campus({ venues: [{ name: 'Upper terrace', x: 0, z: 0, y: 4, radius: 10 }], groundAt: () => null })
  );
  run(fallback, 0.1, { river: { forward: 1 } });
  assert.equal(fallback.snapshot().actors[0].y, 4);
});

test('bots steer, cast and score autonomously; match and snapshot state remain host-owned', () => {
  const game = createMatch({ campus: campus(), mode: 'team', players: [] });
  const original = game.snapshot();
  original.score[0] = 5000;
  original.actors[0].x = 9000;
  run(game, 2);
  const active = game.snapshot();
  assert.ok(active.actors.some((a) => Math.hypot(a.vx, a.vz) > 1));
  assert.ok(active.score[0] < 5000 && active.actors.every((a) => Math.abs(a.x) < 100));
  run(game, 18);
  assert.ok(game.snapshot().score.some((n) => n > 0));
  const solo = duel();
  solo.update(0.1, {
    river: { yaw: NaN, pitch: Infinity, forward: Infinity, strafe: 'oops', pages: 0, x: 7000 },
  });
  assert.deepEqual(JSON.parse(JSON.stringify(solo.snapshot())), solo.snapshot());
  assert.equal(solo.snapshot().actors[0].pages, 3);
  solo.update(180);
  assert.equal(solo.snapshot().ended, true);
  assert.equal(solo.snapshot().winner, -1);
  assert.equal(solo.snapshot().remaining, 0);
});

test('reaching the target ends the duel and freezes the scoreboard and event stream', () => {
  const game = duel();
  for (let n = 0; n < 4000 && !game.snapshot().ended; n++) game.update(0.025, riverCasts(game.snapshot()));
  const done = game.snapshot();
  assert.equal(done.winner, 0);
  assert.deepEqual(done.score, [10, 0]);
  assert.ok(done.ended && done.remaining > 0);
  assert.equal(done.results[0].id, 'river');
  assert.equal(done.events.at(-1).type, 'end');
  assert.equal(new Set(done.events.map((e) => e.id)).size, done.events.length);
  game.update(10, riverCasts(done));
  assert.deepEqual(game.snapshot(), done);
});

test('books can spawn, fly and score on every shipped campus collision field', async () => {
  const { readFile } = await import('node:fs/promises');
  const { inflateSync } = await import('node:zlib');
  const { decodeCampusCollision } = await import('../src/campus-collision.js');
  const asset = (name) => new URL('../public/campus/' + name, import.meta.url);
  const [manifest, bytes] = await Promise.all([
    readFile(asset('campus.json'), 'utf8'),
    readFile(asset('collision.bc')),
  ]);
  const venues = JSON.parse(manifest).venues;
  const world = { ...decodeCampusCollision(inflateSync(bytes)), venues };
  assert.ok(venues.length >= 12);
  for (let i = 0; i < venues.length; i++) {
    const game = createMatch({ campus: world, venueIndex: i, mode: 'team', players: people.slice(0, 1) });
    const start = game.snapshot();
    assert.ok(
      start.actors.every((a) => world.canMove(a.x, a.z, a.y, 0.34)),
      venues[i].name + ' spawn clearance'
    );
    run(game, 20);
    const end = game.snapshot();
    assert.ok(end.score[0] + end.score[1] > 0, venues[i].name + ' scoring');
    assert.ok(
      end.actors.some((a, n) => distanceFromStart(a, start.actors[n]) > 2),
      venues[i].name + ' movement'
    );
  }
  function distanceFromStart(a, b) {
    return Math.hypot(a.x - b.x, a.z - b.z);
  }
});

test('peer controls affect only the assigned book and a JSON snapshot contains renderable, host-owned state', () => {
  const players = [
    { id: 'host', name: 'Host Folio', team: 'river' },
    { id: 'p1', name: 'Guest Folio', team: 'quad' },
  ];
  const game = createMatch({ campus: campus(), mode: 'duel', players });
  run(game, 1.6);
  const initial = game.snapshot();
  const packet = JSON.parse(
    JSON.stringify({
      t: 'input',
      round: 1,
      input: {
        forward: 0.8,
        strafe: 0.3,
        yaw: 1.15,
        pitch: 0.12,
        fire: true,
        jump: true,
        sprint: true,
        id: 'host',
        team: 0,
        x: 4000,
        pages: 0,
        score: [50, 0],
      },
    })
  );
  // The room authenticates the sender as p1. Positions, score and identity are computed locally.
  game.update(0.02, { p1: packet.input });
  const wire = JSON.stringify({ t: 'snapshot', round: 1, snapshot: game.snapshot() });
  const { snapshot } = JSON.parse(wire);
  const [host, guest] = snapshot.actors;
  assert.deepEqual([host.x, host.y, host.z], [initial.actors[0].x, initial.actors[0].y, initial.actors[0].z]);
  assert.equal(guest.id, 'p1');
  assert.equal(guest.team, 1);
  assert.equal(guest.pages, 3);
  assert.ok(guest.y > initial.actors[1].y && Math.hypot(guest.vx, guest.vz) > 0);
  assert.ok(Math.abs(guest.yaw - 1.15) < 1e-8 && Math.abs(guest.pitch - 0.12) < 1e-8);
  for (const key of ['x', 'y', 'z', 'vx', 'vy', 'vz', 'yaw', 'pitch', 'respawnIn', 'protection']) {
    assert.ok(Number.isFinite(guest[key]), key);
  }
  assert.deepEqual(snapshot.score, [0, 0]);
  assert.equal(snapshot.projectiles[0].ownerId, guest.id);
  assert.equal(snapshot.projectiles[0].team, guest.team);
  assert.ok(
    snapshot.events.some((e) => e.type === 'cast' && e.actorId === guest.id && Number.isInteger(e.id))
  );
  assert.ok(snapshot.results.some((row) => row.id === guest.id && row.kills === 0));
  assert.equal(guest.brain, undefined);
  assert.ok(wire.length < 160000);
});
