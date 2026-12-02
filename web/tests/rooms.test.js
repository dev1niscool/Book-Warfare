import test from 'node:test';
import assert from 'node:assert/strict';
import { HostLobby, MAX_LOAD_MS } from '../src/room-lobby.js';

test('duel admission, cancellable countdown, field change, simultaneous load, rematch and replacement', () => {
  const lobby = new HostLobby('Host', 'duel', 0),
    state = lobby.state;
  lobby.ready('host', true, 0);
  assert.equal(state.phase, 'lobby');
  const guest = lobby.admit('Guest');
  assert.throws(() => lobby.admit('Third'), /full/);
  lobby.ready(guest, true, 2);
  assert.equal(state.countdown, 3);
  assert.equal(lobby.ready(guest, true, 1500), false);
  lobby.tick(2002);
  assert.equal(state.countdown, 1);
  lobby.ready(guest, false, 3001);
  assert.equal(lobby.tick(3002), false);
  lobby.ready(guest, true, 3100);
  lobby.setField(4);
  assert.ok(state.players.every((p) => !p.ready));
  assert.equal(state.field, 4);
  lobby.ready('host', true, 4000);
  lobby.ready(guest, true, 4000);
  lobby.tick(7000);
  assert.equal(state.phase, 'loading');
  assert.equal(lobby.loaded('host', state.round - 1), false);
  lobby.loaded('host', state.round);
  assert.equal(state.phase, 'loading');
  lobby.loaded(guest, state.round);
  assert.equal(state.phase, 'playing');
  lobby.finish({ winner: guest });
  assert.equal(state.result.winner, guest);
  lobby.reset();
  assert.ok(state.players.every((p) => !p.ready && !p.loaded));
  lobby.depart(guest);
  const replacement = lobby.admit('New guest');
  assert.notEqual(guest, replacement);
  assert.equal(state.players.at(-1).slot, 1);
});

test('load timeout and departures release the host for a fresh round', () => {
  const lobby = new HostLobby('Host', 'duel', 2),
    guest = lobby.admit('Guest');
  for (let i = 0; i < 2; i++) {
    lobby.ready('host', true, 0);
    lobby.ready(guest, true, 0);
    lobby.tick(3000);
    assert.equal(lobby.state.phase, 'loading');
    if (!i) lobby.tick(3000 + MAX_LOAD_MS);
    else lobby.depart(guest);
    assert.equal(lobby.state.phase, 'lobby');
  }
});

test('six team seats alternate colors and reclaimed seats preserve team balance', () => {
  const lobby = new HostLobby('Host', 'team', 0);
  const ids = Array.from({ length: 5 }, (_, i) => lobby.admit('Guest ' + i));
  assert.throws(() => lobby.admit('Seventh'), /full/);
  lobby.depart(ids[2]);
  lobby.admit('Replacement');
  assert.deepEqual(
    lobby.state.players.map((p) => p.slot),
    [0, 1, 2, 3, 4, 5]
  );
  assert.equal(lobby.state.players.filter((p) => p.team === 'quad').length, 3);
  for (const p of lobby.state.players) lobby.ready(p.id, true, 0);
  lobby.tick(3000);
  for (const p of lobby.state.players) lobby.loaded(p.id, 1);
  assert.equal(lobby.state.phase, 'playing');
});
