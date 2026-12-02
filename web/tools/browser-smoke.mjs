// Play a packaged build through the same controls a reader uses.
import assert from 'node:assert/strict';
import { mkdir } from 'node:fs/promises';
import { chromium } from 'playwright-core';

const url = process.env.GAME_URL || 'http://127.0.0.1:4173/';
const capture = process.env.SCREENSHOTS;
if (capture) await mkdir(capture, { recursive: true });
const browser = await chromium.launch({
  executablePath: process.env.CHROMIUM_PATH || '/usr/bin/chromium',
  headless: true,
  args: [
    '--no-sandbox',
    '--disable-dev-shm-usage',
    '--use-angle=swiftshader',
    '--enable-unsafe-swiftshader',
    '--disable-background-timer-throttling',
    '--disable-renderer-backgrounding',
    '--disable-backgrounding-occluded-windows',
  ],
});
const problems = [];
async function openPage(mobile = false) {
  const context = await browser.newContext({
    viewport: mobile ? { width: 390, height: 844 } : { width: 1024, height: 700 },
    deviceScaleFactor: 1,
    isMobile: mobile,
    hasTouch: mobile,
  });
  // Managed browsers may require a test TURN service to connect across contexts.
  // The production build has no dependency on the local test relay.
  if (process.env.ROOM_ICE_CONFIG) {
    await context.addInitScript((config) => {
      const NativePeerConnection = window.RTCPeerConnection;
      window.RTCPeerConnection = class extends NativePeerConnection {
        constructor(options) {
          super({ ...options, ...config });
        }
      };
    }, JSON.parse(process.env.ROOM_ICE_CONFIG));
  }
  const page = await context.newPage();
  page.setDefaultTimeout(25_000);
  page.on('pageerror', (error) => problems.push(error.message));
  page.on('console', (message) => {
    if (/THREE.WebGLProgram: Shader Error|INVALID_(?:OPERATION|VALUE)|out of memory/i.test(message.text())) {
      problems.push(message.text().slice(0, 600));
    }
  });
  page.on('response', (response) => {
    if (response.status() >= 400 && response.url().startsWith(url))
      problems.push(response.status() + ' ' + response.url());
  });
  await page.goto(url, { waitUntil: 'domcontentloaded' });
  await page.waitForFunction(() => document.querySelector('#field')?.options.length === 12);
  return page;
}
async function picture(page, name) {
  if (capture) await page.screenshot({ path: capture + '/' + name + '.jpg', type: 'jpeg', quality: 82 });
}
async function active(page) {
  await page.locator('#game-screen').waitFor({ state: 'visible', timeout: 100_000 });
  await page.waitForFunction(() => /^2:[0-5]\d$/.test(document.querySelector('#clock')?.textContent), null, {
    timeout: 60_000,
  });
  assert(
    await page.locator('#arena').evaluate((c) => !!c.getContext('webgl2') && c.width > 200 && c.height > 100)
  );
}
async function room(page, role, name) {
  await page.locator('[data-mode="' + role + '"]').click();
  await page.locator('#player-name').fill(name);
  if (role === 'join') await page.locator('#manual-join').click();
  else await page.locator('.launch').click();
  await page.locator('#room-screen').waitFor({ state: 'visible' });
}
async function manual(page) {
  if (!(await page.locator('#manual').evaluate((el) => el.open)))
    await page.locator('#manual summary').click();
}
async function soloAndTouch() {
  const page = await openPage();
  await picture(page, 'home');
  await page.locator('#field').selectOption({ label: 'Kirkland Court' });
  await page.locator('#player-name').fill('River Reader');
  await page.locator('.launch').click();
  await page.locator('#room-screen').waitFor({ state: 'visible' });
  assert.match(await page.locator('#roster').innerText(), /River Reader/);
  await picture(page, 'room');
  await page.locator('#ready').click();
  await active(page);
  await page.keyboard.down('KeyW');
  await page.waitForTimeout(360);
  await page.keyboard.up('KeyW');
  await page.keyboard.press('Space');
  await page.mouse.down();
  await page.waitForTimeout(450);
  await page.mouse.up();
  await page.keyboard.down('Tab');
  await page.locator('#standings').waitFor({ state: 'visible' });
  assert.match(await page.locator('#standings-content').innerText(), /Annenberg Tray/);
  await page.keyboard.up('Tab');
  await picture(page, 'kirkland');
  await page.keyboard.press('Escape');
  await page.locator('#panel-pause').waitFor({ state: 'visible' });
  await page.locator('#panel-pause [data-action="leave"]').click();
  await page.locator('#format').selectOption('team');
  await page.locator('#field').selectOption({ label: 'Tercentenary Theatre' });
  await page.locator('.launch').click();
  await active(page);
  await page.keyboard.down('Tab');
  await page.locator('#standings').waitFor({ state: 'visible' });
  assert.match(await page.locator('#standings-content').innerText(), /HOLLIS Hold/);
  await page.keyboard.up('Tab');
  await picture(page, 'team');
  await page.context().close();
  const phone = await openPage(true);
  await picture(phone, 'mobile');
  assert(await phone.evaluate(() => document.documentElement.scrollWidth <= innerWidth + 1));
  await phone.locator('.launch').tap();
  await phone.locator('#ready').tap();
  await active(phone);
  await phone
    .getByRole('button', { name: /cast|fire/i })
    .first()
    .waitFor({ state: 'visible' });
  await picture(phone, 'mobile-field');
  await phone.context().close();
  console.log(
    'Practice at Kirkland, team play in the Yard, standings, match menu and touch controls passed.'
  );
}
async function network(kind) {
  const host = await openPage(),
    guest = await openPage();
  await room(host, 'host', 'River Host');
  if (kind === 'invite') {
    await host.waitForFunction(
      () => document.querySelector('#invite-code').textContent.trim().startsWith('bw-'),
      null,
      { timeout: 45000 }
    );
    const inviteUrl = new URL(url);
    inviteUrl.searchParams.set('room', await host.locator('#invite-code').textContent());
    await guest.goto(inviteUrl.href);
    await guest.locator('#player-name').fill('Quad Guest');
    await guest.locator('.launch').click();
  } else {
    await manual(host);
    await host.locator('#make-offer').click();
    await host.waitForFunction(() => document.querySelector('#manual-out').value.startsWith('BW1.'), null, {
      timeout: 25000,
    });
    const offer = await host.locator('#manual-out').inputValue();
    await room(guest, 'join', 'Quad Guest');
    await manual(guest);
    await guest.locator('#manual-in').fill(offer);
    await guest.locator('#manual-send').click();
    await guest.waitForFunction(() => document.querySelector('#manual-out').value.startsWith('BW1.'), null, {
      timeout: 25000,
    });
    await host.locator('#manual-in').fill(await guest.locator('#manual-out').inputValue());
    await host.locator('#manual-send').click();
  }
  await host.waitForFunction(() => document.querySelector('#roster').innerText.includes('Quad Guest'));
  await guest.waitForFunction(() => document.querySelector('#roster').innerText.includes('River Host'));
  await guest.locator('#ready').click();
  await host.waitForFunction(() =>
    [...document.querySelectorAll('#roster li')].some(
      (row) => row.textContent.includes('Quad Guest') && row.textContent.includes('Ready')
    )
  );
  await guest.locator('#ready').click();
  await host.waitForFunction(() =>
    [...document.querySelectorAll('#roster li')].some(
      (row) => row.textContent.includes('Quad Guest') && !row.textContent.includes('Ready')
    )
  );
  await host.locator('#ready').click();
  await guest.locator('#ready').click();
  await Promise.all([active(host), active(guest)]);
  await guest.keyboard.down('Tab');
  await guest.locator('#standings').waitFor({ state: 'visible' });
  assert.match(await guest.locator('#standings-content').innerText(), /River Host/);
  await guest.keyboard.up('Tab');
  await picture(guest, 'online-duel');
  await guest.context().close();
  await host.locator('#room-screen').waitFor({ state: 'visible' });
  assert(!(await host.locator('#roster').innerText()).includes('Quad Guest'));
  await host.context().close();
  console.log(
    'Two browser clients connected via ' +
      kind +
      ', loaded the field, entered a duel and released the departed seat.'
  );
}
try {
  if (!process.env.NETWORK_ONLY) await soloAndTouch();
  if (process.env.NETWORK_SMOKE) await network(process.env.NETWORK_SMOKE === 'invite' ? 'invite' : 'manual');
  assert.deepEqual(problems, []);
} finally {
  await browser.close();
}
