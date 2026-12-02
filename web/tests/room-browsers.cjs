// Run against Chromium with CHROMIUM_PATH=/path/to/chromium node tests/room-browsers.cjs.
// Set ROOM_SIGNAL_PORT to also exercise invite links through a local PeerServer.
// ROOM_ICE_CONFIG can supply a private TCP relay for managed browsers with UDP disabled.
const assert = require('node:assert/strict');
const path = require('node:path');
const { chromium } = require('playwright-core');

(async () => {
  const { createServer } = await import('vite');
  const server = await createServer({
    root: path.resolve(__dirname, '..'),
    configFile: false,
    logLevel: 'error',
    server: { host: '127.0.0.1', port: 0 },
    plugins: [
      {
        name: 'room-test-harness',
        configureServer(vite) {
          vite.middlewares.use('/room-test', (_, res) => {
            res.setHeader('Content-Type', 'text/html');
            res.end('<!doctype html><title>Room test</title>');
          });
        },
      },
    ],
  });
  await server.listen();
  let browser;
  try {
    browser = await chromium.launch({
      headless: true,
      executablePath: process.env.CHROMIUM_PATH || undefined,
      args: ['--no-sandbox'],
    });
    const url = 'http://127.0.0.1:' + server.httpServer.address().port + '/room-test';
    async function client(arg) {
      const page = await browser.newPage();
      await page.goto(url);
      await page.evaluate(async (options) => {
        const { createRoom } = await import('/src/rooms.js');
        window.events = { errors: [], states: [], inputs: [], snapshots: [], closed: [] };
        window.room = createRoom({
          ...options,
          onError: (s) => events.errors.push(s),
          onState: (s) => events.states.push(s),
          onIntent: (id, input) => events.inputs.push({ id, input }),
          onSnapshot: (s) => events.snapshots.push(s),
          onClose: (s) => events.closed.push(s),
        });
      }, arg);
      return page;
    }
    const wait = (page, check, arg) => page.waitForFunction(check, arg, { timeout: 12_000 });
    async function checkTransport(automatic) {
      const rtcConfig = process.env.ROOM_ICE_CONFIG
        ? JSON.parse(process.env.ROOM_ICE_CONFIG)
        : { iceServers: [] };
      const directory =
        process.env.ROOM_SIGNAL_PORT === 'public'
          ? {}
          : {
              host: '127.0.0.1',
              port: Number(process.env.ROOM_SIGNAL_PORT),
              path: '/',
              secure: false,
            };
      const shared = { autoSignal: automatic, rtcConfig, signalOptions: { ...directory, config: rtcConfig } };
      const host = await client({ ...shared, role: 'host', name: 'River', field: 0 });
      await wait(host, () => room.state.players.length === 1);
      if (automatic) await wait(host, () => !!room.status.inviteUrl);
      const invite = await host.evaluate(() => room.status.inviteUrl);
      async function join(name) {
        const guest = await client({ ...shared, name, role: 'guest', invite });
        if (!automatic) {
          const offer = await host.evaluate(() => room.makeOffer());
          const answer = await guest.evaluate((s) => room.answerOffer(s), offer);
          await host.evaluate((s) => room.acceptAnswer(s), answer);
        }
        return guest;
      }
      const guest = await join('Quad');
      await wait(guest, () => room.selfId && room.state?.players.length === 2);
      const guestId = await guest.evaluate(() => room.selfId);
      const third = await join('Overflow');
      await wait(third, () => events.errors.some((e) => /full/.test(e)));
      assert.equal(await host.evaluate(() => room.state.players.length), 2);
      await host.evaluate(() => room.setReady(true));
      await guest.evaluate(() => room.setReady(true));
      await wait(guest, () => room.state.phase === 'countdown');
      await guest.evaluate(() => room.setReady(false));
      await wait(host, () => room.state.phase === 'lobby');
      await host.evaluate(() => room.setField(4));
      await wait(guest, () => room.state.field === 4 && room.state.players.every((p) => !p.ready));
      await host.evaluate(() => room.setReady(true));
      await guest.evaluate(() => room.setReady(true));
      await wait(host, () => room.state.phase === 'loading');
      await host.evaluate(() => room.ackLoaded(room.state.round));
      await wait(guest, () => room.state.players[0].loaded);
      assert.equal(await guest.evaluate(() => room.state.phase), 'loading');
      await guest.evaluate(() => room.ackLoaded(room.state.round));
      await wait(guest, () => room.state.phase === 'playing');
      await guest.evaluate(() => room.sendIntent({ forward: 1, yaw: 0.8, fire: true }));
      await wait(
        host,
        (id) => events.inputs.some((e) => e.id === id && e.input.fire && e.input.forward === 1),
        guestId
      );
      const expected = await host.evaluate(async (id) => {
        const { createMatch } = await import('/src/match.js');
        const campus = {
          venues: [{ name: 'Test court', x: 0, y: 0, z: 0, radius: 10 }],
          groundAt: () => 0,
          canMove: () => true,
          traceSegment: () => null,
        };
        const match = createMatch({ campus, venueIndex: 0, mode: 'duel', players: room.state.players });
        for (let i = 0; i < 100; i++) match.update(0.02, {});
        const input = events.inputs.find((e) => e.id === id).input;
        match.update(0.025, { [id]: input });
        const snap = match.snapshot();
        room.sendSnapshot(snap);
        return snap.actors.find((a) => a.id === id);
      }, guestId);
      await wait(
        guest,
        (id) => events.snapshots.at(-1)?.projectiles.some((bolt) => bolt.ownerId === id),
        guestId
      );
      const remote = await guest.evaluate(
        (id) => events.snapshots.at(-1).actors.find((a) => a.id === id),
        guestId
      );
      assert.deepEqual(remote, expected);
      await host.evaluate(() => room.finish({ winner: 'host' }));
      await wait(guest, () => room.state.result?.winner === 'host');
      await host.evaluate(() => room.rematch());
      await wait(guest, () => room.state.phase === 'lobby' && room.state.players.every((p) => !p.ready));
      await guest.evaluate(() => room.close());
      await wait(host, () => room.state.players.length === 1);
      const replacement = await join('Replacement');
      await wait(replacement, () => room.selfId && room.state?.players.length === 2);
      assert.notEqual(await replacement.evaluate(() => room.selfId), guestId);
      await host.evaluate(() => room.close());
      await wait(replacement, () => events.closed.length === 1);
      for (const page of [host, guest, third, replacement]) await page.close();
      console.log(
        (automatic ? 'Invite link' : 'Manual offer/answer') +
          ' passed with real WebRTC, capacity, cancellation, map reset, both load ACKs, input, snapshot, result, rematch and disconnects.'
      );
    }
    async function checkTeams() {
      const rtcConfig = process.env.ROOM_ICE_CONFIG
        ? JSON.parse(process.env.ROOM_ICE_CONFIG)
        : { iceServers: [] };
      const shared = { mode: 'team', autoSignal: false, rtcConfig };
      const host = await client({ ...shared, name: 'River A', role: 'host' }),
        sides = [host];
      for (const name of ['Quad B', 'River C']) {
        const guest = await client({ ...shared, name, role: 'guest' });
        const offer = await host.evaluate(() => room.makeOffer());
        const answer = await guest.evaluate((s) => room.answerOffer(s), offer);
        await host.evaluate((s) => room.acceptAnswer(s), answer);
        await wait(guest, () => !!room.selfId);
        sides.push(guest);
      }
      for (const page of sides) {
        await wait(page, () => room.state?.players.length === 3);
        assert.deepEqual(await page.evaluate(() => room.state.players.map((p) => p.team)), [
          'river',
          'quad',
          'river',
        ]);
        await page.evaluate(() => room.setReady(true));
      }
      await wait(host, () => room.state.phase === 'loading');
      for (const page of sides.slice(0, 2)) {
        await wait(page, () => room.state.phase === 'loading');
        await page.evaluate(() => room.ackLoaded(room.state.round));
      }
      await wait(sides[2], () => room.state.players.filter((p) => p.loaded).length === 2);
      assert.equal(await sides[2].evaluate(() => room.state.phase), 'loading');
      await sides[2].evaluate(() => room.ackLoaded(room.state.round));
      for (const page of sides) await wait(page, () => room.state.phase === 'playing');
      await sides[1].evaluate(() => room.close());
      await wait(sides[2], () => room.state.players.length === 2 && room.state.phase === 'lobby');
      for (const page of sides) await page.close();
      console.log(
        'Three human team clients passed alternating assignments, the load barrier, and mid-round departure.'
      );
    }
    await checkTransport(false);
    if (process.env.ROOM_SIGNAL_PORT) await checkTransport(true);
    await checkTeams();
  } finally {
    await browser?.close();
    await server.close();
  }
})().catch((error) => {
  console.error(error);
  process.exitCode = 1;
});
