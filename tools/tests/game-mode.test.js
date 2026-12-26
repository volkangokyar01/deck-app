// Game mode (2026-12-26): which program counts as a game, and when the mode turns on and off
const { test } = require('node:test');
const assert = require('node:assert/strict');
const { isGame, createGameTracker } = require('../../app/stats.js');
const cs = 'D:\\SteamLibrary\\steamapps\\common\\Counter-Strike Global Offensive\\game\\bin\\win64\\cs2.exe';

test('a library folder is enough; elsewhere full screen + frames; browsers and launchers never', () => {
  assert.equal(isGame({ path: cs, full: false, fps: 0 }), true);
  assert.equal(isGame({ path: 'C:\\Riot Games\\VALORANT\\live\\VALORANT.exe' }), true);
  assert.equal(isGame({ path: 'C:\\Oyun\\eski.exe', full: true, fps: 60 }), true);
  assert.equal(isGame({ path: 'C:\\Oyun\\eski.exe', full: true, fps: 0 }), false);
  assert.equal(isGame({ path: 'C:\\Oyun\\eski.exe', full: false, fps: 60 }), false);
  assert.equal(isGame({ path: 'C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe', full: true, fps: 60 }), false);
  assert.equal(isGame({ path: 'C:\\Program Files (x86)\\Epic Games\\Launcher\\Portal\\Binaries\\Win64\\EpicGamesLauncher.exe' }), false);
  assert.equal(isGame({ path: 'C:\\Riot Games\\Riot Client\\RiotClientServices.exe' }), false);
  assert.equal(isGame({ path: 'D:\\steamapps\\common\\wallpaper_engine\\wallpaper64.exe', full: true, fps: 60 }), false);
  assert.equal(isGame({ path: '' , full: true, fps: 60 }), false);
});
test("the user's own lists win over everything", () => {
  assert.equal(isGame({ path: cs }, { no: ['CS2'] }), false);
  assert.equal(isGame({ path: 'C:\\x\\chrome.exe' }, { yes: ['chrome'] }), true);
});
test('on after 3 s, a short Alt+Tab keeps it, 20 s behind or the end of the process turns it off', () => {
  let alive = true; const t = createGameTracker(() => alive), g = { pid: 7, path: cs }, d = { pid: 9, path: 'C:\\x\\Discord.exe' };
  assert.equal(t(g, {}, 0).on, false); assert.equal(t(g, {}, 2000).on, false);
  assert.deepEqual(t(g, {}, 3000), { on: true, app: 'cs2' });
  assert.equal(t(d, {}, 10000).on, true); assert.equal(t(d, {}, 22999).on, true); assert.equal(t(d, {}, 23000).on, false);
  t(g, {}, 30000); assert.equal(t(g, {}, 33000).on, true);
  alive = false; assert.equal(t(d, {}, 34000).on, false);
});
test('"Bu oyun değil" turns it off at once', () => {
  const t = createGameTracker(() => true), g = { pid: 7, path: cs };
  t(g, {}, 0); assert.equal(t(g, {}, 3000).on, true); assert.equal(t(g, { no: ['cs2'] }, 4000).on, false);
});
