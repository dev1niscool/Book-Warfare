import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { inflateSync } from 'node:zlib';
import { decodeCampusCollision } from '../src/campus-collision.js';

const asset = (name) => readFileSync(new URL('../public/campus/' + name, import.meta.url));
const campus = decodeCampusCollision(inflateSync(asset('collision.bc')));
const { venues } = JSON.parse(asset('campus.json'));

test('the measured Widener staircase is continuously climbable on the centre and both sides', () => {
  const east = 0.22845,
    south = -0.97355;
  for (const offset of [-4, 0, 4]) {
    let previous = 0;
    for (let distance = 14; distance >= 0.91; distance -= 0.1) {
      const x = 51.05 + east * distance - south * offset;
      const z = -312.6 + south * distance + east * offset;
      const foot = campus.groundAt(x, z, previous);
      assert.ok(campus.canMove(x, z, foot, 0.28), 'blocked on a tread');
      // The approach transitions from the 15 cm path to the 11 cm stair apron.
      assert.ok(foot >= previous - 0.05 && foot - previous <= 0.2, 'tread height');
      previous = foot;
    }
    assert.ok(Math.abs(previous - 4.78) < 0.01, 'portico height');
  }
});

test('Kirkland archways are open between courtyard and street and solid on each side', () => {
  for (const [cx, cz, sx, sz] of [
    [-291.64, 17.87, -279.19, 25.98],
    [-330.1, -6.75, -341.1, -13.77],
  ]) {
    const dx = sx - cx,
      dz = sz - cz,
      length = Math.hypot(dx, dz);
    let foot = 0;
    for (let along = -1; along < length + 1; along += 0.1) {
      const x = cx + (dx * along) / length,
        z = cz + (dz * along) / length;
      foot = campus.groundAt(x, z, foot);
      assert.ok(campus.canMove(x, z, foot, 0.28));
    }
    assert.equal(campus.traceSegment(cx, 1.4, cz, sx, 1.4, sz, 0.09), null);
    const x = (cx + sx) / 2,
      z = (cz + sz) / 2;
    for (const side of [-1, 1]) {
      const hit = campus.traceSegment(
        x,
        1.4,
        z,
        x + ((side * dz) / length) * 5,
        1.4,
        z - ((side * dx) / length) * 5,
        0.09
      );
      assert.ok(hit > 0.22 && hit < 0.4, 'arch wall stops magical ink');
    }
  }
});

test('the whole-map collision is available around the spawn ring at all twelve courts', () => {
  assert.equal(venues.length, 12);
  for (const venue of venues) {
    for (let k = 0; k < 48; k++) {
      const angle = (k * 2 * Math.PI) / 48;
      const x = venue.x + Math.cos(angle) * venue.radius * 0.75,
        z = venue.z + Math.sin(angle) * venue.radius * 0.75;
      assert.ok(campus.canMove(x, z, campus.groundAt(x, z, 0), 0.28), venue.name);
    }
  }
});
