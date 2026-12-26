// One ordered list of screens (firmware 1.20.0) and web site shortcuts in the settings page
const test = require('node:test');
const assert = require('node:assert');
const fs = require('fs');
const path = require('path');
const vm = require('vm');
const root = path.join(__dirname, '..', '..');
const read = f => fs.readFileSync(path.join(root, f), 'utf8');

// buildItems() of the firmware, translated to JavaScript
function fwItems(S) {
  const ui = read('firmware/VolkanDeck/Ui.h');
  let src = ui.slice(ui.indexOf('static void addItem('), ui.indexOf('static String itemId('));
  src = src.replace('static void addItem(const String& id)', 'function addItem(id)').replace('static void buildItems()', 'function buildItems()')
    .replace('uint8_t k =', 'let k =').replace('bool placed', 'let placed').replace(/for \((?:const )?(?:auto&|char\*) (\w+) : \{([^}]*)\}\)/g, 'for (const $1 of [$2])').replace(/for \((?:const )?auto& (\w+) : ([\w.]+)\)/g, 'for (const $1 of $2)')
    .replace(/&a\b/g, 'a').replace(/push_back\(\{ (\w+), (\w+), (\w+) \}\)/g, 'push({ home: $1, app: $2, kind: $3 })').replace(/items\.clear\(\)/, 'items.length = 0').replace(/items\.empty\(\)/, '!items.length').replace(/nullptr/g, 'null');
  const ctx = { S, items: [], subPage: 0, K_HOME: 'home', K_WIDGETS: 'widgets', K_MEDIA: 'media', K_SYS: 'system', K_CONN: 'connections', K_APP: 'app' };
  vm.runInNewContext(src + ';buildItems()', ctx);
  return ctx.items.map(i => i.app ? i.app.id : i.kind);
}
function webOrder(c) {
  const web = read('web/body.html'), from = web.indexOf('const WHEEL_PAGES=');
  return vm.runInNewContext(web.slice(from, web.indexOf('function syncWheel(', from)) + ';wheelOrder', {})(c);
}
test('one list: the chosen order, the same on the deck and in the settings page', () => {
  const ids = { __home: 'home', __widgets: 'widgets', __media: 'media', __system: 'system', __connections: 'connections' };
  const cases = [
    { wheel: undefined, on: [1, 1, 1, 1], apps: { x: 1, y: 1 }, want: ['widgets', 'media', 'system', 'connections', 'x', 'y'] },          // older settings
    { wheel: ['y', '__system', '__media', 'x', '__connections', '__widgets'], on: [1, 1, 1, 1], apps: { x: 1, y: 1 }, want: ['y', 'system', 'media', 'x', 'connections', 'widgets'] },
    { wheel: ['__media', 'gone', '__media', 'x', '__system'], on: [0, 1, 1, 0], apps: { x: 0, y: 0 }, want: ['media', 'system'] },          // no app shortcuts at all
    { wheel: ['__media'], on: [0, 1, 1, 0], apps: { x: 1 }, want: ['media', 'system', 'x'] },                                             // added by an older settings page
    { wheel: ['x', '__media', '__home', '__system'], on: [0, 1, 1, 0], apps: { x: 1 }, want: ['x', 'media', 'home', 'system'] },                    // left of home, home, right of home
    { wheel: [], on: [0, 0, 0, 0], apps: {}, want: [] }].map(c => c.want.includes('home') ? c : { ...c, want: ['home', ...c.want] });
  for (const c of cases) {
    const apps = Object.entries(c.apps).map(([id, on]) => ({ id, inWheel: !!on })), [w, m, s, n] = c.on.map(Boolean);
    assert.deepEqual([...fwItems({ homeOn: true, widgetsOn: w, mediaOn: m, sysOn: s, connOn: n, wheel: c.wheel || [], apps })], c.want);
    const pages = { widgets: { enabled: w }, media: { enabled: m }, system: { enabled: s }, connections: { enabled: n } };
    assert.deepEqual([...webOrder({ wheel: c.wheel, home: { enabled: true }, pages, apps })].map(id => ids[id] || id), c.want);
  }
  assert.deepEqual([...fwItems({ homeOn: false, wheel: [], apps: [] })], ['home'], 'never an empty device');
  assert.deepEqual([...fwItems({ homeOn: false, mediaOn: true, wheel: ['__media', '__home'], apps: [] })], ['media'], 'home switched off');
});

test('there is no menu any more; a key opens a page that is not in the list over the current one', () => {
  const ino = read('firmware/VolkanDeck/VolkanDeck.ino'), ui = read('firmware/VolkanDeck/Ui.h'), web = read('web/body.html');
  assert.ok(!/K_MENU|menuPages|menuCur|menuPress/.test(ino + ui + web)); assert.ok(!/return "Menü"|name:"Menü"/.test(ui + web));
  const open = ino.slice(ino.indexOf('static void openPage('), ino.indexOf('// A / B: an app, or a page'));
  assert.match(open, /if \(items\[i\]\.kind == k\)/); assert.match(open, /subPage = k; evtSelect\(\);/);
  assert.match(ino, /openPage\(K_MEDIA\);/, 'launching a music app still opens Medya');
});

test('web site shortcut: addresses are normalised, only http(s) is accepted, the name comes from the domain', () => {
  const web = read('web/body.html');
  const src = web.slice(web.indexOf('function normalizeUrl('), web.indexOf('async function addWebLink('));
  const ctx = { URL }; vm.runInNewContext(src, ctx);
  assert.strictEqual(ctx.normalizeUrl('youtube.com'), 'https://youtube.com/');
  assert.strictEqual(ctx.normalizeUrl(' https://www.netflix.com/browse '), 'https://www.netflix.com/browse');
  assert.strictEqual(ctx.normalizeUrl('javascript:alert(1)'), null);
  assert.strictEqual(ctx.normalizeUrl('file:///C:/x'), null);
  assert.strictEqual(ctx.normalizeUrl('localhost'), null);
  assert.strictEqual(ctx.normalizeUrl(''), null);
  assert.strictEqual(ctx.siteName('https://www.youtube.com/'), 'Youtube');
  assert.strictEqual(ctx.siteName('https://music.youtube.com/'), 'Youtube');
  assert.strictEqual(ctx.siteName('https://www.hepsiburada.com.tr/'), 'Hepsiburada');
  assert.match(web, /launch:\{method:"run",value:url\}, targets:\{win:url,mac:url\}/);
});

test('knob: one step per click, the list has ends', () => {
  const web = read('web/body.html'), from = web.indexOf('function wheelStep(');
  const step = vm.runInNewContext(web.slice(from, web.indexOf('\n', from)) + ';wheelStep', { wheel: () => [1, 2, 3], Math });
  assert.deepEqual([step(0, 1), step(1, 1), step(2, 1), step(2, -1), step(0, -1)], [1, 2, 2, 1, 0]);
  assert.match(read('firmware/VolkanDeck/VolkanDeck.ino'), /i = wheelStep\(i, steps > 0 \? 1 : -1\)/);
  assert.match(web, /sel=wheelStep\(sel,d\);/);
});

test('A / B can open a page; config keeps the page ids', () => {
  const ino = read('firmware/VolkanDeck/VolkanDeck.ino'), ui = read('firmware/VolkanDeck/Ui.h'), web = read('web/body.html');
  assert.match(ui, /id == "__media" \? K_MEDIA : id == "__system" \? K_SYS : id == "__connections" \? K_CONN : 0/);
  assert.match(ino, /else if \(S\.keyN\[row\]\) runKey\(row\);/);
  const q = ino.slice(ino.indexOf('static void quickAct('), ino.indexOf('static void screenToggle() {'));
  assert.match(q, /if \(!pg\) \{ doLaunch\(appById\(id\)\); return; \}/);
  assert.match(q, /openPage\(pg\);/);
  assert.match(web, /qref=v=>\["__media","__system","__connections","__mic","__mute","__wake"\]\.includes\(v\)\?v:ref\(v\)/, 'device projection keeps page ids');
  assert.match(web, /!\["__media","__system","__connections","__mic","__mute","__wake"\]\.includes\(c\.quick\[k\]\) && !c\.apps\.some/, 'migration keeps page ids');
});

test('A / B toggle the microphone or the sound output (1.14.0)', () => {
  const ino = read('firmware/VolkanDeck/VolkanDeck.ino'), ui = read('firmware/VolkanDeck/Ui.h'), web = read('web/body.html');
  assert.match(ui, /return id == "__mic" \? QA_MIC : id == "__mute" \? QA_MUTE : id == "__wake" \? QA_WAKE :/);
  const q = ino.slice(ino.indexOf('static void quickAct('), ino.indexOf('static void screenToggle() {'));
  assert.match(q, /if \(t == QA_MIC\) \{ toggleMic\(\);/);
  assert.match(q, /else \{ toggleMute\(\);/);
  assert.ok(q.indexOf('quickToggle(id)') < q.indexOf('quickPage(id)'), 'toggles are handled before pages and apps');
  for (const p of ['K_APP', 'K_HOME', 'K_MEDIA']) assert.ok(ui.includes('drawKeyStrip(' + p + ')'), 'the strip over the keys says what they do');
  assert.match(web, /qref=v=>\["__media","__system","__connections","__mic","__mute","__wake"\]\.includes\(v\)/);
  assert.match(web, /QUICK_ACTS\.find\(q=>q\.id===id\)/);
  assert.ok(!/^\s*mic:/m.test(web.slice(web.indexOf('const ICONS = {'), web.indexOf('const XICONS'))), 'mic is not offered as an app icon (the device has no such line icon)');
});
