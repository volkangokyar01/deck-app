// firmware 1.20.0: quick panel (double press), hold + turn, turning through the screens. The input code of the firmware is
// translated to JavaScript and driven with key events, so the timing rules are tested without a board.
const { test } = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs'), path = require('node:path'), vm = require('node:vm');
const root = path.join(__dirname, '../..');
const read = f => fs.readFileSync(path.join(root, f), 'utf8');
const ino = read('firmware/VolkanDeck/VolkanDeck.ino'), ui = read('firmware/VolkanDeck/Ui.h');
const cut = (s, from, to) => { const i = s.indexOf(from); assert.ok(i >= 0, from); return s.slice(i, s.indexOf(to, i)); };

function toJs(c) {
  const statics = [];
  c = c.replace('static uint32_t pend[2] = { 0, 0 }; uint32_t& p = pend[isA ? 0 : 1];', 'const ix = isA ? 0 : 1;').replace(/static void keyPoll[\s\S]*?\n}\n/, m => m.replace(/(?<![\w.])p(?= = |\)| &&| >=)/g, 'pend[ix]').replace(/now - p\b/g, 'now - pend[ix]'));
  if (c.includes('keyPoll(bool')) statics.push('var pend = [0, 0];');
  c = c.replace(/static (?:const )?(?:uint32_t|bool) ((?:\w+ = [^,;]+)(?:, \w+ = [^,;]+)*);/g, (m, d) => { statics.push('let ' + d + ';'); return ''; });
  c = c.replace(/static bool up = false;/g, '');
  c = c.replace(/^static [\w*& ]+\([^)]*\);.*$/gm, '').replace(/const String& /g, 'const ');
  c = c.replace(/^(?:static )?(?:void|bool|int|uint8_t|Item\*|int8_t) (\w+)\(([^)]*)\) \{/gm, (m, n, a) => `function ${n}(${a.split(',').map(x => x.trim().split(/[ &*]+/).pop()).join(', ')}) {`);
  c = c.replace(/int& v = vol \? sysSt\.vol : sysSt\.bright;/, 'const key = vol ? "vol" : "bright";').replace(/\(vol \? volPending : brightPending\) = true;/, '').replace(/(?<![\w."])v(?= >= 0| = constrain| \+ steps)/g, 'sysSt[key]');
  c = c.replace(/(?:Btn|Item)[*&] (\w+) = /g, 'let $1 = ').replace(/&b(Enc|A|B)\b/g, 'b$1').replace(/&items\[/g, 'items[').replace(/\.empty\(\)/g, '.length === 0').replace(/->/g, '.').replace(/nullptr/g, 'null').replace(/bool\(|\(int\)/g, m => m === '(int)' ? '' : m);
  c = c.replace(/\b(?:uint32_t|uint8_t|bool|int|auto) (?=\w+(?: =|;|,))/g, 'let ');
  c = c.replace(/noInterrupts\(\);|interrupts\(\);/g, '').replace(/\.size\(\)/g, '.length');
  return statics.join('\n') + '\n' + c;
}
function deck({ dbl = ['__quick'], knob = [], a = [], b = [], more = {} } = {}) {
  let t = 1000; const log = [], pins = {};
  const names = cut(read('firmware/VolkanDeck/Store.h'), '{ KEY_A = 0', '}').slice(1).split(',').map(x => x.trim().split(' ')[0]);
  const ctx = vm.createContext({ log, millis: () => t, min: Math.min, max: Math.max, abs: Math.abs, constrain: (v, l, h) => Math.max(l, Math.min(h, v)),
    LOW: 0, digitalRead: p => pins[p] ? 0 : 1, K_HOME: 0, K_MEDIA: 1, K_SYS: 2, K_APP: 3, K_WIDGETS: 4, K_CONN: 5,
    HUD_NONE: 0, HUD_VOL: 1, HUD_BRIGHT: 2, HUD_NEXT: 4, HUD_PREV: 5, HUD_DECK: 3, L_NONE: 0, activeLink: () => 1, tap: (m, k) => log.push('tap ' + m + ' ' + k), setBright() {}, CC_NEXT: 1, CC_PREV: 2, CC_PLAY: 3,
    sel: 0, subPage: 0, adjust: 0, adjustAt: 0, panelOn: 0, panelAt: 0, hudKind: 0, connEdit: false, connConfirmAt: 0, dirty: false, encSteps: 0,
    items: [{ kind: 0, home: true }, { kind: 3, app: 'x' }, { kind: 3, app: 'y' }, { kind: 1 }, { kind: 2 }, { kind: 5 }], sysSt: { vol: 50, bright: 50 }, sysLocalAt: 0, bt: {}, bleStarted: false,
    connRows: () => [1, 2, 3], connCur: 0, connAt: 0, companionOn: () => true, sysLive: () => true, wakeUp: () => false, evtInput: () => {}, evtSelect: () => {}, toast() {},
    mediaAction: x => log.push(x), toggleMute: () => log.push('mute'), toggleMic: () => log.push('mic'), cyclePlayer: () => log.push('player'),
    doLaunch: x => log.push('launch ' + x), hudShow: k => log.push('hud ' + k), connPress: () => { ctx.connEdit = !ctx.connEdit; }, goSleep() {}, ecoExit() {}, restartNow() {}, keyHas: () => false,
    runKeyLog: k => log.push('key ' + names[k]) });
  names.forEach((n, i) => { ctx[n] = i; });
  const keyN = names.map(() => 0), keys = names.map(() => []);
  for (const [k, L] of [['KEY_KNOB_DBL', dbl], ['KEY_KNOB', knob], ['KEY_A', a], ['KEY_B', b], ['KEY_A_TURN', ['__tvol']], ['KEY_B_TURN', ['__tbright']], ['KEY_KNOB_TURN', ['__ttrack']], ...Object.entries(more)]) { keyN[ctx[k]] = L.length; keys[ctx[k]] = L; }
  ctx.S = { wrap: false, encRev: false, hostMac: false, brightness: 80, keyN, keys, pressApp: '' };
  const btn = cut(ino, '  int poll(uint32_t longMs) {', '\n};').replace('int poll(uint32_t longMs)', 'poll(longMs)').replace('bool r = digitalRead(pin) == LOW; uint32_t now', 'let r = digitalRead(this.pin) == LOW, now')
    .replace(/(?<![\w.])(raw|tChange|down|tDown|longFired)\b/g, 'this.$1');
  vm.runInContext(`var Btn = class { constructor(p) { this.pin = p; this.down = this.raw = this.longFired = false; this.tChange = this.tDown = 0; }\n${btn}\n};
    var [bEnc, bA, bB, bPwr, bRst] = ['enc','a','b','pwr','rst'].map(p => new Btn(p));`, ctx);
  vm.runInContext(cut(ui, 'static uint8_t shownKind()', 'static void addItem(').replace('static uint8_t shownKind()', 'function shownKind()').replace('static bool homeShown()', 'function homeShown()').replace('static int homeIndex()', 'function homeIndex()').replace('int i = 0', 'let i = 0').replace('(uint8_t)', '').replace(/!items\.empty\(\)/g, 'items.length > 0').replace(/\.empty\(\)/g, '.length === 0').replace('static int wheelStep(int i, int dir)', 'function wheelStep(i, dir)').replace(/int n = /, 'let n = ').replace(/\.size\(\)/g, '.length').replace(/\(int\)/g, ''), ctx);
  const src = [cut(ino, 'static void selectIndex(int i)', '// Medya / Ses ve parlaklık / Bağlantılar: its place'), cut(ino, 'static void openPage(', '// A / B: an app, or a page'), cut(ino, 'static uint32_t panelOpenedAt', 'static void hostKey('),
    'static void runKey(uint8_t k) { if (S.keys[k][0] == "__quick") { if (panelOn) panelClose(); else panelOpen(); } else runKeyLog(k); }',
    cut(ino, 'static int levelBoost(', 'static void levelStep('), cut(ino, 'static void levelStep(', '\n}\n') + '\n}\n', cut(ino, 'static bool chordTurn(', 'static void doLaunch('),
    cut(ino, 'static void onPress()', '// A and B (1.20.0)'), cut(ino, 'static void keySingle(', 'static void handleInput()'), cut(ino, 'static void handleInput()', 'static void applySideEffects()')].map(toJs).join('\n');
  try { vm.runInContext(src, ctx); } catch (e) { throw new Error(e.message + '\n' + (e.stack || '').split('\n').slice(0, 4).join('\n')); }
  const run = ms => { for (let i = 0; i < ms; i += 5) { t += 5; ctx.handleInput(); } };
  const d = { ctx, log, run, down: p => { pins[p] = true; run(40); }, up: p => { pins[p] = false; run(40); }, turn: n => { for (let i = 0; i < Math.abs(n); i++) { ctx.encSteps = Math.sign(n); run(100); } } };
  d.press = p => { d.down(p); d.up(p); };
  run(200); return d;
}

test('double press opens the quick panel on an app; one press still opens the app', () => {
  const d = deck(); d.ctx.sel = 1;
  d.press('enc'); d.press('enc'); d.run(760);
  assert.equal(d.ctx.panelOn, 1); assert.deepEqual(d.log, [], 'the app does not start');
  d.run(560); d.press('enc'); assert.equal(d.ctx.panelOn, 2, 'one press: brightness');
  d.turn(2); assert.equal(d.ctx.sysSt.bright, 60); assert.equal(d.ctx.sysSt.vol, 50);
  d.press('a'); d.press('b'); assert.deepEqual(d.log, ['play_pause', 'next']);
  d.down('enc'); d.run(800); d.up('enc'); assert.equal(d.ctx.panelOn, 0); assert.equal(d.ctx.sel, 1, 'closing keeps the page under it');
  d.press('enc'); d.run(660); assert.equal(d.log.at(-1), 'launch x');
});
test('home without a knob action: a single press opens the panel, the second click of a double press changes nothing', () => {
  const d = deck(); d.press('enc'); assert.equal(d.ctx.panelOn, 1);
  d.press('enc'); assert.equal(d.ctx.panelOn, 1);
  const k = deck({ knob: ['x'] }); k.press('enc'); k.run(660); assert.equal(k.ctx.panelOn, 0); assert.deepEqual(k.log, ['key KEY_KNOB']);
});
test('hold + turn works on every screen: A = volume, B = brightness, knob = song; the release does nothing', () => {
  const d = deck({ a: ['x'], b: ['y'] });
  for (const sel of [0, 1, 3]) {
    d.ctx.sel = sel; d.log.length = 0; d.ctx.sysSt.vol = d.ctx.sysSt.bright = 50;
    d.down('a'); d.turn(3); d.up('a'); assert.equal(d.ctx.sysSt.vol, 56); assert.equal(d.ctx.sel, sel, 'the wheel stays');
    d.down('b'); d.turn(-2); d.up('b'); assert.equal(d.ctx.sysSt.bright, 40);
    d.down('enc'); d.run(120); d.turn(1); d.up('enc'); d.run(660); assert.equal(d.log.filter(x => x === 'next').length, 1);
    assert.ok(!d.log.some(x => /^key|^launch/.test(x)), 'neither the key list nor the app runs: ' + d.log);
  }
});
test('A / B run their own actions on every screen; without one the page keeps its job', () => {
  const d = deck({ a: ['x'] });
  for (const sel of [0, 1, 3, 4, 5]) { d.ctx.sel = sel; d.log.length = 0; d.press('a'); assert.deepEqual(d.log, ['key KEY_A'], 'screen ' + sel); }
  d.ctx.sel = 3; d.log.length = 0; d.press('b'); assert.deepEqual(d.log, ['next']);
});
test('double press and hold on A / B: only a key with a double press waits; the hold list runs on release when the key also turns', () => {
  const d = deck({ a: ['x'], b: ['y'], more: { KEY_B_DBL: ['z'], KEY_A_HOLD: ['h'], KEY_B_HOLD: ['h'], KEY_B_TURN: [] } });
  d.press('a'); assert.deepEqual(d.log, ['key KEY_A'], 'A acts at once');
  d.log.length = 0; d.press('b'); assert.deepEqual(d.log, []); d.run(560); assert.deepEqual(d.log, ['key KEY_B']);
  d.log.length = 0; d.press('b'); d.press('b'); d.run(660); assert.deepEqual(d.log, ['key KEY_B_DBL']);
  d.log.length = 0; d.down('a'); d.run(700); assert.deepEqual(d.log, [], 'may still become hold + turn'); d.up('a'); assert.deepEqual(d.log, ['key KEY_A_HOLD']);
  d.log.length = 0; d.down('a'); d.run(700); d.turn(1); d.up('a'); assert.deepEqual(d.log.filter(x => /key/.test(x)), []);
  d.log.length = 0; d.down('b'); d.run(700); assert.deepEqual(d.log, ['key KEY_B_HOLD'], 'no turn action: at 0.6 s'); d.up('b'); d.run(660); assert.equal(d.log.length, 1);
});
test('the other turn actions: zoom and seek send keys, the deck light changes, an empty one leaves the knob its normal job', () => {
  const d = deck({ more: { KEY_A_TURN: ['__tzoom'], KEY_B_TURN: ['__tdeck'], KEY_KNOB_TURN: [] } });
  d.down('a'); d.turn(1); d.turn(-1); d.up('a'); assert.deepEqual(d.log.filter(x => /tap/.test(x)), ['tap 1 87', 'tap 1 86']);
  d.down('b'); d.turn(-2); d.up('b'); assert.equal(d.ctx.S.brightness, 70);
  d.down('enc'); d.turn(1); assert.equal(d.ctx.sel, 1); d.up('enc');
});
test('holding the knob without turning still goes home', () => {
  const d = deck(); d.ctx.sel = 2; d.down('enc'); d.run(800); d.up('enc'); assert.equal(d.ctx.sel, 0);
});
test('screens left of home: a turn to the left opens them, a hold comes back to home in the middle', () => {
  const d = deck(); d.ctx.items.unshift(d.ctx.items.splice(3, 1)[0]); d.ctx.sel = 1;
  assert.equal(d.ctx.homeShown(), true); d.turn(-1); assert.equal(d.ctx.curKind(), 1); d.turn(-1); assert.equal(d.ctx.sel, 0, 'the end');
  d.down('enc'); d.run(800); d.up('enc'); assert.equal(d.ctx.sel, 1); assert.equal(d.ctx.homeShown(), true);
  d.turn(1); assert.equal(d.ctx.curKind(), 3);
});
test('turning right goes through every screen and never gets stuck on one', () => {
  const d = deck(), seen = [];
  for (let i = 0; i < 7; i++) { seen.push(d.ctx.curKind()); d.turn(1); }
  assert.deepEqual(seen, [0, 3, 3, 1, 2, 5, 5], 'home, apps, Medya, Ses ve parlaklık, Bağlantılar, end');
  assert.equal(d.ctx.sysSt.vol, 50); d.turn(-9); assert.equal(d.ctx.sel, 0);
});
test('Ses ve parlaklık: press = volume, press = brightness, press = done; Bağlantılar: press = rows', () => {
  const d = deck(); d.turn(4); assert.equal(d.ctx.curKind(), 2);
  d.press('enc'); d.turn(2); assert.equal(d.ctx.sysSt.vol, 54); assert.equal(d.ctx.sel, 4);
  d.press('enc'); d.turn(1); assert.equal(d.ctx.sysSt.bright, 55);
  d.press('enc'); d.turn(1); assert.equal(d.ctx.sel, 5, 'the knob turns the screens again');
  d.press('enc'); d.turn(1); assert.equal(d.ctx.connCur, 1); assert.equal(d.ctx.sel, 5);
  d.press('enc'); d.turn(-1); assert.equal(d.ctx.sel, 4);
  d.down('a'); d.turn(2); d.up('a'); d.run(560); d.turn(-1); assert.equal(d.ctx.sysSt.vol, 58); assert.equal(d.ctx.sel, 3, 'hold + turn does not leave the page in a mode');
});
test('a page that is not in the list opens over the current item; a turn or a hold leaves it', () => {
  const d = deck(); d.ctx.items.splice(3, 3); d.ctx.sel = 1;
  d.ctx.openPage(2); assert.equal(d.ctx.curKind(), 2); assert.equal(d.ctx.homeShown(), false);
  d.turn(1); assert.equal(d.ctx.curKind(), 3); assert.equal(d.ctx.sel, 2);
  d.ctx.sel = 0; d.ctx.openPage(1); assert.equal(d.ctx.homeShown(), false); d.down('enc'); d.run(800); d.up('enc'); assert.deepEqual([d.ctx.subPage, d.ctx.sel, d.ctx.items[0].home], [0, 0, true]);
});
test('app side: the quick panel counts as a fast page, the hidden window does not draw, holds are explained', () => {
  const comp = read('app/companion.js'), web = read('web/body.html');
  assert.match(comp, /deckPage === 'media' \|\| deckPage === 'quick' \? \(hostDemo/);
  assert.match(comp, /\['system', 'media', 'quick'\]\.includes\(deckPage\) \? 1000 : 2000/);
  assert.match(read('app/main.js'), /'page-visible', win\.isVisible\(\) && !win\.isMinimized\(\)/);
  assert.match(web, /if\(pageHidden\|\|document\.hidden\)/);
  assert.match(web, /\["knobDbl","Döndürgeç · çift bas"\]/);
});

test('1.20.2: three presses toggle game mode once; one and two presses keep their jobs', () => {
  const T = { more: { KEY_KNOB_TPL: ['__game'] } }, gap = d => { d.press('enc'); d.run(60); };
  for (const [sel, knob] of [[0, []], [0, ['x']], [1, []], [3, []]]) {
    const d = deck({ ...T, knob }); d.ctx.sel = sel;
    gap(d); gap(d); gap(d); d.run(860);
    assert.deepEqual(d.log, ['key KEY_KNOB_TPL'], 'screen ' + sel); assert.equal(d.ctx.panelOn, 0);
  }
  const m = deck(T); m.ctx.sel = 3; gap(m); gap(m); m.run(760); assert.deepEqual(m.log, ['player']);
  m.log.length = 0; m.press('enc'); m.run(660); assert.deepEqual(m.log, ['play_pause']);
  const a = deck(T); a.ctx.sel = 1; gap(a); gap(a); assert.equal(a.ctx.panelOn, 1, 'the panel does not wait');
  a.run(660); gap(a); gap(a); gap(a); a.run(660); assert.deepEqual(a.log, [], 'inside the open panel presses switch volume / brightness');
  const s = deck(T); s.ctx.sel = 4; gap(s); gap(s); gap(s); assert.deepEqual(s.log, []); assert.equal(s.ctx.adjust, 0);
});

test('1.20.3: in the quick panel A and B run their assigned lists (press, double, hold); the panel stays open', () => {
  const d = deck({ a: ['__mic'], b: ['__next'], more: { KEY_B_DBL: ['__prev'], KEY_B_HOLD: ['__player'] } }); d.ctx.sel = 1;
  d.press('enc'); d.press('enc'); d.run(660); assert.equal(d.ctx.panelOn, 1); d.log.length = 0;
  d.press('b'); d.press('b'); d.run(660); assert.deepEqual(d.log, ['key KEY_B_DBL']);
  d.log.length = 0; d.press('b'); d.run(660); assert.deepEqual(d.log, ['key KEY_B']);
  d.log.length = 0; d.press('a'); d.run(100); assert.deepEqual(d.log, ['key KEY_A']);
  d.log.length = 0; d.down('b'); d.run(700); d.up('b'); assert.deepEqual(d.log, ['key KEY_B_HOLD']);
  d.log.length = 0; d.down('a'); d.run(700); d.up('a'); assert.deepEqual(d.log, ['mute'], 'A has no hold list: mute');
  assert.equal(d.ctx.panelOn, 1); assert.equal(d.ctx.sel, 1);
});

test('1.21.0: hold + turn on "Müzik sesi" changes only the player; closed player: a note', () => {
  const src = cut(ino, 'static void musicStep(', 'static void toggleMic()');
  assert.match(src, /sysSt\.music >= 0/); assert.match(src, /musicPending = true; hudShow\(HUD_MUSIC\)/); assert.match(src, /" kapalı"/);
  assert.match(cut(ino, 'static bool chordTurn(', 'static void doLaunch('), /if \(id == "__tmusic"\) \{ musicStep\(steps\); return true; \}/);
  assert.match(ino, /if \(micOff\(\) != micWas\)/); assert.match(ui, /if \(micOff\(\)\) drawMicOff\(/);
});

test('1.21.1: the second press may come up to 0.5 s after the first', () => {
  const d = deck({ b: ['__next'], more: { KEY_B_DBL: ['__prev'] } });
  d.press('b'); d.run(330); d.press('b'); d.run(700); assert.deepEqual(d.log, ['key KEY_B_DBL'], 'slow double press');
  d.log.length = 0; d.press('b'); d.run(560); d.press('b'); d.run(700); assert.deepEqual(d.log, ['key KEY_B', 'key KEY_B'], 'two single presses');
});

test('1.21.2: a double press works at every millisecond (unsigned time, like on the chip)', () => {
  // same rule as keyPoll, with uint32 arithmetic; the start must never lie after "now"
  const start = cut(ino, 'if (S.keyN[dbl]) p = ', ';').slice('if (S.keyN[dbl]) p = '.length);
  const set = new Function('now', 'return (' + start + ') >>> 0'), waitOver = (now, p) => ((now - p) >>> 0) >= 500;
  for (const now of [0, 1, 2, 1000, 1001, 4294967294]) if (now) assert.equal(waitOver(now, set(now)), false, 'fires at once at ' + now);
  assert.equal(waitOver(1500, set(1000)), true);
  assert.equal(((v => (v | 1) >>> 0)(1000) > 1000) && waitOver(1000, 1001), true, 'the old way did');
});
