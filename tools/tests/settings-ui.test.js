// Render the real editor functions with a small DOM stub; no Electron or UI dependency needed.
const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs'), vm = require('node:vm'), path = require('node:path');
const source = fs.readFileSync(path.join(__dirname, '../../web/body.html'), 'utf8');
const companion = fs.readFileSync(path.join(__dirname, '../../app/companion.js'), 'utf8');
function page(platform) {
  const ids = new Map();
  class Element {
    constructor(tag) { this.tag = tag; this.children = []; this.dataset = {}; this.events = {}; this.attributes = {}; this.nodeType = 1; }
    append(...kids) { for (const kid of kids.flat()) if (kid != null) { this.children.push(kid); if (typeof kid === 'object') kid.parent = this; } }
    replaceChildren(...kids) { this.children = []; this.append(...kids); }
    addEventListener(k, fn) { this.events[k] = fn; }
    setAttribute(k, v) { this.attributes[k] = v; if (k === 'id') ids.set(v, this); if (k.startsWith('data-')) this.dataset[k.slice(5)] = v; if (k === 'open') this.open = true; if (k === 'disabled') this.disabled = true; }
    before(...kids) { const at = this.parent.children.indexOf(this); this.parent.children.splice(at, 0, ...kids); }
    get childNodes() { return this.children; }
    get textContent() { return this.text ?? this.children.map(k => typeof k === 'object' ? k.textContent : k).join(' '); }
    set textContent(v) { this.text = v; }
  }
  const document = { createElement: tag => new Element(tag), createTextNode: text => String(text),
    querySelector: s => ids.get(s.slice(1)) || null, getElementById: id => ids.get(id), querySelectorAll: () => [] };
  for (const id of ['edBody', 'edTitle', 'btnTest', 'devForm', 'brandName']) { const el = new Element('div'); el.setAttribute('id', id); }
  const ctx = vm.createContext({ document, window: { deck: platform ? { platform } : undefined }, deck: platform ? { platform } : undefined,
    clone: x => JSON.parse(JSON.stringify(x)), uid: () => Math.random().toString(36),
    save() {}, drawScreen() {}, renderList() {}, renderCtlMap() {}, renderAll() {}, changed() {}, toast() {},
    appById: id => ctx.cfg.apps.find(a => a.id === id), COLORS: ['#64748B'], ICONS: { star: '' },
    svgIcon: () => new Element('svg'), svgPath: () => new Element('svg'), NAME_MAX: 14, MAX_APPS: 20,
    PLAYERS: [['spotify', 'Spotify']], port: null, confirmDelete: false, animFrames: [],
    launchSummary: l => l.value || l.method, geoSeq: 0, setTimeout, clearTimeout,
    deviceInfo: null, FIRMWARE: { version: '1.6.3' }, verGE: (a, b) => a >= b });
  function load(from, until, file = source) { vm.runInContext(file.slice(file.indexOf(from), file.indexOf(until, file.indexOf(from))), ctx); }
  load('const METHODS =', 'const KEYS =');
  load('const KEYS =', 'const MAX_APPS =');
  load('const $ =', 'const svgIcon =');
  load('/* Templates', 'let cfg =');
  load('const HOME =', 'const editFor =');
  ctx.cfg = ctx.defaultConfig(); ctx.edit = { kind: 'app', id: ctx.cfg.apps[0].id };
  load('let captureOff=', '// city search for');
  load('const CARD_ICONS=', '\nfunction renderStatus()');
  load('function runCmd(', '\nfunction guessIcon('); // declarations before importFiles are pure
  load('function autoFallback(', '\nasync function importFiles(');
  ctx.OS = platform; ctx.iconFromDataUrl = async () => {};
  load('  function syncFallbackFields(', '\n  /* ---- macOS: pick', companion);
  return { ctx, ids, body: ids.get('edBody'), render: () => { ctx.renderEditor(); if (platform) ctx.addTargetBox(); } };
}

for (const platform of ['darwin', 'win32', null]) test(`page editors render on first open, without an app id (${platform || 'browser'})`, () => {
  // selectPage() sets edit = {kind} with no id, and no advanced section exists yet
  for (const kind of ['widgets', 'media', 'system', 'home']) {
    const { ctx, body } = page(platform);
    ctx.edit = { kind }; ctx.renderEditor();
    assert.ok(body.children.length, kind);
  }
});

for (const platform of ['darwin', 'win32', null]) test(`all editor kinds render; platform controls and advanced defaults (${platform || 'browser'})`, () => {
  const { ctx, ids, body, render } = page(platform);
  for (const kind of ['home', 'widgets', 'media', 'system', 'app']) { ctx.edit.kind = kind; render(); assert.ok(body.children.length); }
  if (platform) {
    const advanced = ids.get('launchAdvanced'); assert.equal(!!advanced.open, false);
    assert.ok(ids.get('directBox').textContent.includes('Ne açılsın'));
    assert.ok(ids.get('directBox').textContent.includes(platform === 'darwin' ? '.app' : '.exe'));
    assert.ok(!ids.get('directBox').textContent.includes(platform === 'darwin' ? '.exe' : '.app'));
    const a = ctx.cfg.apps[0]; a.launch = { method: 'key', mods: ['ctrl'], key: 'A' }; render();
    assert.ok(ids.get('launchAdvanced').open); assert.ok(body.textContent.includes('Bu uygulama kısayol tuşuyla açılıyor'));
    a.launch = { method: 'taskbar', value: 2 }; delete a.targets; render(); assert.ok(ids.get('launchAdvanced').open);
  } else { assert.equal(ids.get('launchAdvanced'), undefined); assert.ok(body.textContent.includes('Nasıl açılsın')); }
  ctx.renderDeviceForm();
  if (platform) { assert.equal(!!ids.get('deviceAdvanced').open, false); assert.ok(ids.get('devForm').textContent.includes('Klavye düzeni')); assert.ok(!ids.get('devForm').textContent.includes('Windows klavye')); }
  ctx.edit.kind = 'media'; render();
  if (platform) assert.ok(!body.textContent.includes(platform === 'darwin' ? 'Windows:' : 'macOS:'));
  ctx.edit.kind = 'system'; render();
  if (platform) assert.ok(!body.textContent.includes(platform === 'darwin' ? 'Windows:' : 'macOS:'));
});

test('weather migration preserves chosen city and manual İstanbul; browser only offers manual search', () => {
  for (const platform of ['darwin', 'win32', null]) {
    const { ctx } = page(platform), c = ctx.defaultConfig();
    assert.equal(c.home.weather.auto, !!platform);
    delete c.home.weather.auto; ctx.validate(c); assert.equal(c.home.weather.auto, !!platform);
    c.home.weather = { city: 'İzmir', lat: 38.42, lon: 27.14 }; ctx.validate(c); assert.equal(c.home.weather.auto, false);
    c.home.weather = { city: 'İstanbul', lat: 41.01, lon: 28.97, auto: false }; ctx.validate(c); assert.equal(c.home.weather.auto, false);
    ctx.cfg = c;
    const city = ctx.weatherCitySec().textContent;
    assert.equal(city.includes('Konumumdan otomatik bul'), !!platform); assert.ok(city.includes('Şehir ara'));
  }
});

test('typing a target updates fallback fields without losing the editor or other computer target', () => {
  const { ctx, ids, render } = page('darwin'), a = ctx.cfg.apps[0];
  a.targets = { win: 'C:\\Discord.exe', mac: '/Applications/Discord.app' }; render();
  const target = ids.get('appTarget');
  target.events.input({ target: { value: '/Applications/Spotify.app' } });
  assert.equal(a.targets.win, 'C:\\Discord.exe'); assert.equal(a.launch.value, 'Spotify');
  assert.equal(ids.get('appTarget'), target, 'typing keeps the focused input');
  assert.equal(ids.get('searchVal').attributes.value, 'Spotify');
  target.events.change(); assert.equal(ids.get('appTarget'), target, 'blur must not destroy the picker before its click');
  ids.get('searchVal').events.input({ target: { value: 'Özel ad' } });
  target.events.input({ target: { value: '/Applications/Chrome.app' } });
  assert.equal(a.launch.value, 'Özel ad'); assert.equal(a.fallbackCustom, true);
});

test('media launch editor uses none for old configs and exposes all choices; weather source is visible', () => {
  const { ctx, ids, body, render } = page('darwin');
  ctx.edit.kind = 'media'; render(); assert.ok(body.textContent.includes('Hiçbir şey çalmıyorsa aç'));
  const c = ctx.defaultConfig(); delete c.pages.media.launch; ctx.validate(c); assert.equal(c.pages.media.launch, 'none');
  ids.get('mediaLaunch').events.change({ target: { value: 'spotify' } }); assert.equal(ctx.cfg.pages.media.launch, 'spotify');
  vm.runInContext('weatherLocationSource="geo";cfg.home.weather.city="Ankara"', ctx);
  assert.equal(ctx.weatherLocationLabel(), 'Otomatik: Ankara (konum)');
  vm.runInContext('weatherLocationSource="ip"', ctx);
  assert.equal(ctx.weatherLocationLabel(), 'Yaklaşık konum (IP): Ankara — yanlışsa şehri elle seç');
  ctx.cfg.home.weather.auto = true; assert.ok(ctx.weatherCitySec().textContent.includes('Tekrar dene'));
});
test('simulator launch changes the session player and page only when media is enabled', () => {
  const queue = [], ctx = vm.createContext({ performance: { now: () => 0 }, matchMedia: () => ({ matches: true }),
    requestAnimationFrame: fn => queue.push(fn), setTimeout: fn => queue.push(fn), drawScreen() {}, renderCtlMap() {},
    cfg: { pages: { media: { enabled: true, player: 'auto' } }, home: {} }, pageState: { adjust: 1 }, sel: 0, launching: null,
    wheel: () => [{ name: 'Spotify', launch: { value: 'SPOTIFY:' } }, { page: 'media' }], appById: () => null });
  const start = source.indexOf('function musicPlayerForApp(');
  vm.runInContext(source.slice(start, source.indexOf('/* ---------- Left list', start)), ctx);
  for (const [a, player] of [[{ name: 'sPoTiFy' }, 'spotify'], [{ launch: { mac: '/Applications/Music.app' } }, 'music'],
    [{ name: 'MÜZİK' }, 'music'], [{ launch: { path: 'C:\\iTunes.exe' } }, 'music'], [{ launch: { value: 'https://MUSIC.YOUTUBE.COM' } }, 'ytmusic'],
    [{ name: 'YouTube Music' }, 'ytmusic'], [{ name: 'OBS' }, '']]) assert.equal(ctx.musicPlayerForApp(a), player);
  ctx.simulateLaunch(); queue.shift()(1); queue.shift()();
  assert.equal(ctx.sel, 1); assert.equal(ctx.pageState.player, 'spotify'); assert.equal(ctx.cfg.pages.media.player, 'auto');
  ctx.cfg.pages.media.enabled = false; ctx.sel = 0; ctx.pageState.player = null;
  ctx.simulateLaunch({ name: 'Apple Music' }); queue.shift()(1); queue.shift()(); assert.equal(ctx.sel, 0); assert.equal(ctx.pageState.player, null);
});

test('eco controls render and round-trip through device projection and semantic diff', () => {
  const { ctx, ids } = page('darwin');
  ctx.renderDeviceForm();
  const form = ids.get('devForm');
  assert.ok(form.textContent.includes('Boşta tasarruf')); assert.ok(form.textContent.includes('Kabloda')); assert.ok(form.textContent.includes('Pilde'));
  assert.equal(ids.get('ecoAfterUsb').attributes['aria-label'], 'Boşta tasarruf (kabloda)'); assert.equal(ids.get('ecoAfter').attributes['aria-label'], 'Boşta tasarruf (pilde)');
  assert.ok(form.textContent.includes('Ekran açık kalır'));
  for (const key of ['ecoAfterUsb', 'ecoAfter']) {
    const control = ids.get(key); assert.equal(control.children.length, 6);
    assert.deepEqual(control.children.map(c => c.attributes.value), [0, 15, 30, 60, 120, 300]);
    control.events.change({ target: { value: key === 'ecoAfterUsb' ? '120' : '0' } });
  }
  const from = source.indexOf('function forDevice(');
  vm.runInContext(source.slice(from, source.indexOf('function diffValue(', from)), ctx);
  const sent = ctx.forDevice(); assert.equal(sent.device.ecoAfterUsb, 120); assert.equal(sent.device.ecoAfter, 0);
  assert.equal(ctx.configDiff(ctx.cfg, sent, { platform: 'darwin' }).length, 0);
  assert.ok(ctx.configDiff(ctx.cfg, ctx.defaultConfig()).some(d => d.label === 'Cihaz · Boşta tasarruf (kabloda)'));
  const old = ctx.defaultConfig(); delete old.device.ecoAfterUsb; delete old.device.ecoAfter; ctx.validate(old);
  assert.equal(old.device.ecoAfterUsb, 60); assert.equal(old.device.ecoAfter, 30);
  old.device.ecoAfterUsb = 9999; old.device.ecoAfter = -4; ctx.validate(old);
  assert.equal(old.device.ecoAfterUsb, 3600); assert.equal(old.device.ecoAfter, 0);
  const n = ctx.normalizeConfig({ device: { ecoAfterUsb: -5, ecoAfter: 4000 } });
  assert.equal(n.device.ecoAfterUsb, 0); assert.equal(n.device.ecoAfter, 3600);
});

for (const platform of ['darwin', 'win32', null]) test(`location settings recovery appears only after failure in desktop auto mode (${platform || 'browser'})`, async () => {
  const { ctx, body } = page(platform);
  let opens = 0, retries = 0;
  if (platform) ctx.window.deck.openLocationSettings = async () => { opens++; };
  ctx.window.retryWeatherLocation = () => { retries++; };
  const all = e => [e, ...(e?.children || []).flatMap(all)];
  const shown = text => all(body).find(e => e?.tag === 'button' && e.textContent === text && e.attributes.hidden === undefined);
  for (const kind of ['home', 'widgets']) {
    ctx.edit = { kind }; ctx.cfg.home.cards = ['weather', 'cpu']; ctx.cfg.home.weather.auto = true;
    vm.runInContext('weatherLocationFailed=false', ctx); ctx.renderEditor();
    assert.equal(!!shown('Konum ayarlarını aç'), false);
    vm.runInContext('weatherLocationFailed=true', ctx); ctx.renderEditor();
    assert.equal(!!shown('Konum ayarlarını aç'), !!platform);
    if (platform) {
      const hint = all(body).find(e => e?.attributes?.id === 'wxLocationHint');
      assert.equal(hint.textContent, "Konum izni kapalı olabilir. Açtıktan sonra Tekrar dene'ye bas."); assert.equal(hint.attributes.hidden, undefined);
      await shown('Konum ayarlarını aç').events.click(); assert.ok(opens); assert.equal(retries, 0);
    }
    ctx.cfg.home.weather.auto = false; ctx.renderEditor(); assert.equal(!!shown('Konum ayarlarını aç'), false);
  }
});

for (const platform of ['darwin', 'win32', null]) test(`dim level and eco speed controls are first-render safe and round-trip (${platform || 'browser'})`, () => {
  const { ctx, ids } = page(platform);
  const controls = [
    ['dimLevelUsb', 'dimAfterUsb', 'Karartınca parlaklık (kabloda)', 30, 17, 5, 90],
    ['dimLevel', 'dimAfter', 'Karartınca parlaklık (pilde)', 10, 17, 5, 90],
    ['ecoFpsUsb', 'ecoAfterUsb', 'Tasarrufta animasyon (kabloda)', 15, 4, 0, 15],
    ['ecoFps', 'ecoAfter', 'Tasarrufta animasyon (pilde)', 0, 4, 0, 15]
  ];
  for (const kind of ['home', 'media', 'widgets', 'system']) {
    ctx.edit = { kind }; ctx.renderEditor(); ctx.renderDeviceForm();
    for (const [key, , label] of controls) assert.equal(ids.get(key).attributes['aria-label'], label);
  }
  assert.deepEqual(ids.get('dimLevelUsb').children.map(c => c.attributes.value), [75, 50, 30, 20, 10, 5, 17]);
  assert.ok(ids.get('dimLevelUsb').children.some(c => c.textContent === '%17' && c.attributes.selected !== undefined));
  assert.deepEqual(ids.get('ecoFps').children.map(c => c.attributes.value), [15, 10, 8, 4, 2, 1, 0]);
  assert.equal(ids.get('ecoFps').children.at(-1).textContent, 'Durdur');
  for (const [key, timer, , value] of controls) {
    assert.equal(!!ids.get(key).disabled, false);
    ids.get(key).events.change({ target: { value: String(value) } });
    ids.get(timer).events.change({ target: { value: '0' } });
    assert.equal(ids.get(key).disabled, true);
    ctx.renderDeviceForm(); assert.equal(!!ids.get(key).disabled, true);
    ids.get(timer).events.change({ target: { value: '30' } });
    assert.equal(ids.get(key).disabled, false);
  }
  const from = source.indexOf('function forDevice(');
  vm.runInContext(source.slice(from, source.indexOf('function diffValue(', from)), ctx);
  const sent = ctx.forDevice();
  for (const [key, , label, value] of controls) {
    assert.equal(sent.device[key], value);
    assert.ok(ctx.configDiff(ctx.cfg, ctx.defaultConfig()).some(d => d.label === 'Cihaz · ' + label));
  }
  assert.equal(ctx.configDiff(ctx.cfg, sent, { platform }).length, 0);
  const defaults = ctx.defaultConfig(), old = ctx.clone(defaults); for (const [key] of controls) delete old.device[key];
  assert.equal(ctx.configDiff(old, defaults, { platform }).length, 0);
  ctx.validate(old);
  for (const [key, , , , def, lo, hi] of controls) {
    assert.equal(old.device[key], def);
    for (const [value, expected] of [[-100, lo], [999, hi]]) {
      old.device[key] = value; ctx.validate(old); assert.equal(old.device[key], expected);
      assert.equal(ctx.normalizeConfig({ device: { [key]: value } }).device[key], expected);
    }
  }
  ctx.cfg.device.ecoFpsUsb = 3; ctx.renderDeviceForm();
  assert.ok(ids.get('ecoFpsUsb').children.some(c => c.attributes.value === 3 && c.attributes.selected !== undefined));
});

for (const platform of ['darwin', 'win32', null]) test(`remembered location is safe on first weather editor render (${platform || 'browser'})`, () => {
  for (const kind of ['home', 'widgets']) {
    const { ctx, ids, body } = page(platform);
    ctx.edit = { kind }; ctx.cfg.home.cards = ['weather', 'cpu']; ctx.cfg.pages.widgets.cards = ['weather'];
    ctx.cfg.home.weather = { auto: true, city: 'Adana', lat: 37, lon: 35.32 };
    vm.runInContext('weatherLocationSource="last";weatherLocationFailed=true;', ctx);
    assert.equal(ids.has('wxSelected'), false); assert.equal(ids.has('launchAdvanced'), false);
    assert.doesNotThrow(() => ctx.renderEditor());
    if (platform) {
      assert.ok(body.textContent.includes('Son bilinen konum: Adana (izin yok, Konum ayarlarını aç)'));
      assert.ok(body.textContent.includes('Tekrar dene'));
      assert.equal(ids.get('wxLocationSettings').attributes.hidden, undefined);
    } else assert.ok(!body.textContent.includes('Son bilinen konum'));
  }
});

for (const platform of ['darwin', 'win32', null]) test(`return to home is one setting, summarised on every page editor (${platform || 'browser'})`, () => {
  const { ctx, ids, body } = page(platform), H = ctx.cfg.home;
  ctx.renderDeviceForm();
  const form = ids.get('devForm');
  assert.ok(form.textContent.includes('Ana ekrana dönüş')); assert.ok(form.textContent.includes('Kartlar ekranında hep kalır'));
  assert.deepEqual(ids.get('homeReturn').children.map(c => c.attributes.value), [0, 15, 30, 60, 120, 180, 300, 600]);
  ids.get('homeReturn').events.change({ target: { value: '600' } }); assert.equal(H.returnAfter, 600);
  H.returnAfter = 45; ctx.renderDeviceForm();
  assert.ok(ids.get('homeReturn').children.some(c => c.attributes.value === 45 && c.attributes.selected !== undefined && c.textContent === '45 sn'));
  ids.get('mediaStay').events.change({ target: { checked: false } }); assert.equal(ctx.cfg.pages.media.stay, false);
  H.returnAfter = 120;
  assert.equal(ctx.returnText('media'), 'Dokunulmazsa 2 dk sonra ana ekrana döner.');
  assert.equal(ctx.returnText('widgets'), 'Bu ekrandayken cihaz ana ekrana dönmez.');
  ctx.cfg.pages.media.stay = true;
  assert.equal(ctx.returnText('media'), 'Bu ekrandayken cihaz ana ekrana dönmez.');
  assert.equal(ctx.returnText('home'), 'Dokunulmazsa 2 dk sonra buraya döner; Kartlar ve Medya ekranında bekler.');
  H.returnAfter = 0; assert.equal(ctx.returnText('system'), 'Ana ekrana otomatik dönüş kapalı.');
  for (const kind of ['home', 'widgets', 'media', 'system']) { ctx.edit = { kind }; ctx.renderEditor(); assert.ok(body.textContent.includes('Ana ekrana dönüş…'), kind); }
  assert.equal(ids.has('mediaStay') && ids.get('mediaStay').parent?.parent?.parent?.parent === body, false, 'media editor no longer owns the stay switch');
  H.enabled = false; ctx.renderDeviceForm();
  assert.ok(ids.get('devForm').textContent.includes('Ana sayfayı aç'));
});

test('app editor: target slot sits right under the name; deleting an app removes it from every key', () => {
  const { ctx, ids, body, render } = page('win32');
  render();
  const kids = body.children, slot = ids.get('targetSlot');
  assert.equal(kids.indexOf(slot), 1); assert.ok(slot.textContent.includes('Ne açılsın'));
  assert.ok(kids.indexOf(ids.get('launchAdvanced')) > kids.indexOf(slot));
  const a = ctx.cfg.apps[0]; ctx.cfg.keys = { a: [a.id], b: [], knob: [a.id], pwr: ['__screen'], pwrOn: [], rst: ['__restart'] }; ctx.KEY_SLOTS = [['a'], ['b'], ['knob'], ['pwr'], ['pwrOn'], ['rst']]; ctx.keyList = k => ctx.cfg.keys[k]; ctx.confirmDelete = true; render();
  const all = e => [e, ...(e?.children || []).flatMap(all)];
  all(body).find(e => e?.tag === 'button' && e.textContent === 'Sil' && String(e.className).includes('danger')).events.click();
  assert.ok(!ctx.cfg.keys.knob.includes(a.id) && !ctx.cfg.keys.a.includes(a.id)); assert.ok(!ctx.cfg.apps.includes(a));
});

test('dark theme is pure black, also behind a dark GIF; the limits match the firmware', () => {
  const store = fs.readFileSync(path.join(__dirname, '../../firmware/VolkanDeck/Store.h'), 'utf8'), ui = fs.readFileSync(path.join(__dirname, '../../firmware/VolkanDeck/Ui.h'), 'utf8');
  assert.match(ui, /SC_PANEL = C\(light \? 0xFFFFFF : 0x000000\)/); assert.match(source, /dark:\{bg:"#000000",panel:"#000000"/);
  const web = vm.runInNewContext(source.slice(source.indexOf('function animBlack('), source.indexOf('\nasync function setFrames(')) + ';animBlack');
  const fw = store.match(/if \((\(\*p >> 11\).*?)\) \*p = 0;/)[1].replace(/\*p/g, 'v');
  for (let r = 0; r < 48; r += 3) for (let g = 0; g < 48; g += 3) for (let b = 0; b < 48; b += 3) {
    const d = [r, g, b, 255], v = (r & 0xF8) << 8 | (g & 0xFC) << 3 | b >> 3; web(d);
    assert.equal(d[0] + d[1] + d[2] === 0, vm.runInNewContext(fw, { v }) || r + g + b === 0, `${r},${g},${b}`);
  }
  const wolf = [13, 13, 16, 255, 176, 176, 176, 255]; web(wolf); assert.deepEqual(wolf, [0, 0, 0, 255, 176, 176, 176, 255]);
});

test('device settings: six sections, rare settings only on the developer page', () => {
  const { ctx, ids } = page('win32'); ctx.renderDeviceForm();
  const view = source.slice(source.indexOf('id="view-device"'), source.indexOf('id="view-dev"'));
  assert.deepEqual([...view.matchAll(/<h2>([^<]+)</g)].map(m => m[1]), ['Bağlantılar ve ekler', 'Güncelleme']);
  const fn = source.slice(source.indexOf('function renderDeviceForm()'), source.indexOf('function fillMemCard'));
  assert.deepEqual([...fn.matchAll(/(?<!rare\.push\()card\("(card\w+)"/g)].map(m => m[1]), ['cardDevice', 'cardScreen', 'cardReturn', 'cardPower']);
  assert.deepEqual([...fn.matchAll(/rare\.push\(card\("(\w+)"/g)].map(m => m[1]), ['cardBle', 'cardMem', 'cardMount', 'deviceAdvanced']);
  assert.ok(!ids.get('devForm').textContent.includes('Çift basınca'));
});

function orderPage() {
  const { ctx } = page('win32'); ctx.selectItem = () => {};
  ctx.cfg.apps = ['a', 'b'].map(id => ({ id, name: id, inWheel: true })); ctx.cfg.wheel = ['a', '__media', 'b', '__system']; ctx.cfg.pages.widgets.enabled = ctx.cfg.pages.connections.enabled = false;
  const start = source.indexOf('function moveItem('); vm.runInContext(source.slice(start, source.indexOf('\nfunction renderTplMenu(', start)), ctx);
  const on = source.indexOf('function setShown('); vm.runInContext(source.slice(on, source.indexOf('\nfunction selectItem(', on)), ctx); ctx.selectHome = () => {};
  return { ctx, order: () => vm.runInContext('wheel().map(x => x.id).join(" ")', ctx) };
}
test('screens and apps are dragged in one list; a hidden one can be dragged in', () => {
  const { ctx, order } = orderPage(); assert.equal(order(), '__home a __media b __system');
  ctx.moveItem('__system', 'a', false); assert.equal(order(), '__home __system a __media b');
  ctx.moveItem('a', 'b', true); assert.equal(order(), '__home __system __media b a');
  ctx.moveItem('__connections', '__system', true); assert.equal(order(), '__home __system __connections __media b a'); assert.equal(ctx.cfg.pages.connections.enabled, true);
  ctx.moveItem('x', 'b', false); ctx.moveItem('b', 'b', false); assert.equal(order(), '__home __system __connections __media b a');
});
test('order buttons, taking off the device, and a deck without any app shortcut', () => {
  const { ctx, order } = orderPage();
  ctx.moveItemTo('b', 1); assert.equal(order(), '__home b a __media __system');
  ctx.moveItemTo('b', 99); assert.equal(order(), '__home a __media __system b'); ctx.moveItemTo('x', 0);
  ctx.setShown('__media', false); assert.equal(order(), '__home a __system b'); assert.equal(ctx.cfg.pages.media.enabled, false);
  ctx.setShown('__media', true); assert.equal(order(), '__home a __system b __media', 'comes back last');
  ctx.hideApps(); assert.equal(order(), '__home __system __media'); assert.equal(ctx.cfg.apps.length, 2, 'the apps stay in the settings');
  ctx.moveSide('__media', true); assert.equal(order(), '__media __home __system'); ctx.moveItemTo('__media', 1); assert.equal(order(), '__home __media __system', 'one step past home');
  ctx.moveItem('__system', '__home', false); assert.equal(order(), '__system __home __media'); ctx.moveSide('__system', false); ctx.moveItemTo('__system', 2); assert.equal(order(), '__home __media __system');
  ctx.cfg.apps = []; assert.equal(ctx.validate(ctx.cfg), true, 'no app is fine');
  ctx.setShown('__home', false); ctx.setShown('__system', false); ctx.setShown('__media', false); assert.equal(order(), '__home', 'never an empty device');
});

test('GIF with its own timing: fps comes from the shortest frame, so long pauses do not freeze the power-saving speed', async () => {
  const { ctx } = page('darwin');
  // 12 s pause + 40-60 ms motion frames (e.g. the Spider-Man GIF): the average frame would be ~1 fps
  const durs = [12000, 40, 120, 50, 60, 60, 10000, 50];
  class ImageDecoder {
    constructor() { this.tracks = { ready: Promise.resolve(), selectedTrack: { frameCount: durs.length } }; this.completed = Promise.resolve(); }
    async decode({ frameIndex }) { return { image: { duration: durs[frameIndex] * 1000, displayWidth: 128, displayHeight: 128, close() {} } }; }
    close() {}
  }
  const canvasCtx = { fillRect() {}, drawImage() {}, getImageData: () => ({ data: new Uint8Array(4) }) };
  ctx.document.createElement = tag => tag === 'canvas' ? { getContext: () => canvasCtx } : null;
  Object.assign(ctx, { ImageDecoder, SCREEN_PALETTES: { dark: { panel: '#0F1012' }, light: { panel: '#ECE8E0' } } });
  ctx.window.ImageDecoder = ImageDecoder;
  const start = source.indexOf('/* ---------- Custom animation');
  vm.runInContext(source.slice(start, source.indexOf('function musicPlayerForApp(', start)), ctx);
  const r = await ctx.processAnimFile({ type: 'image/gif', arrayBuffer: async () => new ArrayBuffer(0) });
  assert.deepEqual([...r.delays], durs); assert.equal(r.fps, 25);
  // even frame times keep the file's timing too; 0 / 10 ms means 100 ms, as in browsers
  durs.splice(0, durs.length, 70, 70, 0, 10);
  const even = await ctx.processAnimFile({ type: 'image/gif', arrayBuffer: async () => new ArrayBuffer(0) });
  assert.deepEqual([...even.delays], [70, 70, 100, 100]);
  // longer than the deck can hold: fewer frames, but the loop takes as long as in the file
  durs.splice(0, durs.length, ...Array.from({ length: 150 }, () => 40));
  const long = await ctx.processAnimFile({ type: 'image/gif', arrayBuffer: async () => new ArrayBuffer(0) });
  assert.equal(long.frames.length, 60); assert.equal(long.delays.reduce((a, b) => a + b, 0), 6000);
  // speed: the preview and the deck get the same table; a file from before 1.20.0 has only an fps
  const D = (A, n) => [...ctx.animDelays(A, Array(n).fill(0))];
  assert.deepEqual(D({ delays: [100, 200], speed: .5 }, 2), [200, 400]); assert.deepEqual(D({ fps: 10 }, 2), [100, 100]);
});

test('light-theme animation: own slot, sent only to firmware 1.7.0+, removable, editor tabs and fallback', async () => {
  const { ctx, ids, body } = page('win32');
  const sent = [], toasts = [];
  Object.assign(ctx, { SCREEN_PALETTES: { dark: { panel: '#0F1012' }, light: { panel: '#ECE8E0' } }, screenLight: false,
    port: {}, deviceInfo: { fw: '1.6.3' }, verGE: (a, b) => a.split('.').map(Number).reduce((r, x, i) => r ?? (x === Number(b.split('.')[i]) ? null : x > Number(b.split('.')[i])), null) ?? true,
    send: async (m) => { sent.push(m); return { ok: true }; }, idbSet: async () => {}, toast: m => toasts.push(m), btoa: s => Buffer.from(s, 'binary').toString('base64') });
  const start = source.indexOf('/* ---------- Custom animation');
  vm.runInContext(source.slice(start, source.indexOf('function musicPlayerForApp(', start)), ctx);
  vm.runInContext('animFrames=[{img:{data:new Uint8Array(4*128*128),width:128,height:128}}];animFramesL=[{img:{data:new Uint8Array(4*128*128),width:128,height:128}},{img:{data:new Uint8Array(4*128*128),width:128,height:128}}]', ctx);
  ctx.cfg.home.anim.kind = 'custom';
  const animMeta = vm.runInContext('animMeta', ctx);
  const meta = animMeta(true); Object.assign(meta, { frames: 2, fps: 10, delays: [100, 8000], name: 'light.gif' });
  assert.equal(ctx.cfg.home.anim.light, meta);
  const btn = { disabled: false }, bar = { style: {} };
  await ctx.sendAnim(btn, bar, true);
  assert.equal(sent.length, 0, 'old firmware would overwrite the dark animation');
  assert.match(toasts.at(-1), /1\.7\.0/);
  ctx.deviceInfo.fw = '1.7.0'; await ctx.sendAnim(btn, bar, true);
  assert.equal(sent[0].cmd, 'anim_begin'); assert.equal(sent[0].slot, 'light'); assert.equal(sent[0].frames, 2); assert.deepEqual([...sent[0].delays], [100, 8000]);
  assert.equal(sent.at(-1).cmd, 'anim_end', toasts.at(-1)); assert.equal(ctx.deviceInfo.animLight, 2);
  sent.length = 0; await ctx.sendAnim(btn, bar, false);
  assert.equal(sent[0].slot, undefined); assert.equal(sent[0].frames, 1);
  // 1.22.0: 160 px frames go to new firmware as they are; older firmware gets 128 px, frames saved at 128 px stay so
  vm.runInContext('animFrames=[{img:{data:new Uint8Array(4*160*160),width:160,height:160}}];animSized=(f,n)=>({data:new Uint8Array(4*n*n),width:n,height:n})', ctx);
  sent.length = 0; await ctx.sendAnim(btn, bar, false);
  assert.equal(sent[0].w, 128); assert.equal(sent[0].bytes, 128 * 128 * 2); assert.equal(sent.at(-1).cmd, 'anim_end', toasts.at(-1));
  ctx.deviceInfo.fw = '1.22.0'; sent.length = 0; await ctx.sendAnim(btn, bar, false);
  assert.equal(sent[0].w, 160); assert.equal(sent[0].h, 160); assert.equal(sent[0].bytes, 160 * 160 * 2); assert.equal(sent.at(-1).cmd, 'anim_end', toasts.at(-1));
  vm.runInContext('animFrames=[{img:{data:new Uint8Array(4*128*128),width:128,height:128}}]', ctx);
  sent.length = 0; await ctx.sendAnim(btn, bar, false); assert.equal(sent[0].w, 128);
  ctx.deviceInfo.fw = '1.7.0';
  // editor: theme tabs; the light tab offers removal and previews the light theme
  ctx.edit = { kind: 'home' }; ctx.renderEditor();
  assert.ok(ids.get('animTab_dark') && ids.get('animTab_light')); assert.equal(ids.get('animClearLight'), undefined);
  ids.get('animTab_light').events.click();
  assert.equal(vm.runInContext('animTab', ctx), 'light'); assert.ok(ids.get('animClearLight'));
  assert.ok(body.textContent.includes("Açık tema GIF'ini cihaza gönder"));
  ctx.edit = { kind: 'media' }; ctx.renderEditor(); assert.equal(vm.runInContext('animTab', ctx), null, 'leaving the home editor ends the theme preview');
  sent.length = 0; await ctx.clearLightAnim();
  assert.deepEqual(sent.map(m => [m.cmd, m.slot]), [['anim_clear', 'light']]);
  assert.equal(ctx.cfg.home.anim.light, undefined); assert.equal(vm.runInContext('animFramesL.length', ctx), 0);
  // the light metadata never goes to the device
  animMeta(true).frames = 3;
  const from = source.indexOf('function forDevice(');
  vm.runInContext(source.slice(from, source.indexOf('function diffValue(', from)), ctx);
  assert.equal(ctx.forDevice().home.anim.light, undefined); assert.equal(ctx.forDevice().home.anim.delays, undefined);
});

test('top tabs never show a scroll bar (Windows classic scroll bars appeared next to "Geliştirici")', () => {
  const css = fs.readFileSync(path.join(__dirname, '../../web/head.css.html'), 'utf8');
  assert.match(css, /nav\.tabs\{[^}]*overflow-x:auto;overflow-y:hidden\}/);
  assert.doesNotMatch(css.match(/nav\.tabs button\{[^}]*\}/)[0], /margin-bottom:-1px/, 'no 1 px overflow below the tabs');
});

test('key editor: one page per key with all its gestures; the action is chosen in the row, more can follow', () => {
  const { ctx, ids, body } = page('win32');
  const at = source.indexOf('const GESTURES='); vm.runInContext(source.slice(at, source.indexOf('/* ---------- Import from computer', at)), ctx);
  Object.assign(ctx, { icoEl: () => ctx.document.createElement('span'), selectSlot() {}, selectApp() {} });
  ctx.cfg.keys = vm.runInContext('keysFrom', ctx)(ctx.cfg, ctx.cfg.apps.map(a => a.id));
  for (const [k] of vm.runInContext('KEY_SLOTS', ctx)) { ctx.edit = { kind: 'slot', slot: k }; ctx.renderEditor(); assert.ok(ids.get('key_' + k), k); }
  ctx.edit = { kind: 'slot', slot: 'a' }; ctx.renderEditor();
  for (const t of ['Bas', 'Çift bas', 'Basılı tut', 'Basılı tut + çevir', 'Mikrofon', 'Oyun modu', 'Ekran görüntüsü']) assert.ok(body.textContent.includes(t), t);
  const set = (k, v) => ids.get('key_' + k).events.change({ target: { value: v } });
  set('aDbl', '__mic'); assert.deepEqual([...ctx.cfg.keys.aDbl], ['__mic']);
  ctx.renderEditor(); set('aDbl', '__lock'); assert.deepEqual([...ctx.cfg.keys.aDbl], ['__lock'], 'replaced, not added');
  ctx.renderEditor(); set('aDbl', ''); assert.deepEqual([...ctx.cfg.keys.aDbl], []);
  set('aTurn', '__tzoom'); assert.deepEqual([...ctx.cfg.keys.aTurn], ['__tzoom']);
});

test('1.20.4: light theme is pure white; GIF cream and near-white become white, colours stay; same rule on the device', () => {
  const store = fs.readFileSync(path.join(__dirname, '../../firmware/VolkanDeck/Store.h'), 'utf8'), ui = fs.readFileSync(path.join(__dirname, '../../firmware/VolkanDeck/Ui.h'), 'utf8');
  const web = fs.readFileSync(path.join(__dirname, '../../web/body.html'), 'utf8');
  const f = vm.runInNewContext(web.slice(web.indexOf('function animWhite('), web.indexOf('async function setFrames(')) + ';animWhite');
  const d = [0xEC, 0xE8, 0xE0, 255, 0xFC, 0xFC, 0xF8, 255, 0x3B, 0x6C, 0xF6, 255]; f(d);
  assert.deepEqual(d, [255, 255, 255, 255, 255, 255, 255, 255, 0x3B, 0x6C, 0xF6, 255]);
  assert.match(store, /\(29 << 11\) \| \(58 << 5\) \| 28/); assert.match(store, /if \(&A == &anim\) animBlack\(p, n\); else animWhite\(p, n\);/);
  const card = ui.slice(ui.indexOf('static void drawNarrowCard('), ui.indexOf('static void drawCard(uint8_t'));
  assert.doesNotMatch(card, /FM9|FSB11|SC_SUB/, 'no small grey text on the game cards');
});
