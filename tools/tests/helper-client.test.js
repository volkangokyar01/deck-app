// The PowerShell helpers of media.js (2026-12-11): Game Deck was seen with two win-helper.ps1 and ~900 MB in all.
// Each process is tracked on its own: a stopped, timed-out or never-ready one is killed and let go, and its late
// 'exit' cannot drop the next one. The artwork helper quits when idle.
const { test } = require('node:test');
const assert = require('node:assert/strict');
const { EventEmitter } = require('node:events');
const { PassThrough } = require('node:stream');
const { helperClient } = require('../../app/media');

function fakeSpawn({ ready = true, answer = true } = {}) {
  const procs = [];
  const spawn = () => {
    const p = new EventEmitter();
    p.stdout = new PassThrough(); p.stdin = new PassThrough();
    p.killed = false; p.kill = () => { p.killed = true; };
    p.stdin.on('data', d => {
      if (!answer) return;
      for (const line of String(d).split('\n').filter(Boolean)) { const q = JSON.parse(line); p.stdout.write(JSON.stringify({ ok: true, id: q.id, r: q.op }) + '\n'); }
    });
    if (ready) setImmediate(() => p.stdout.write('{"ready":true}\n'));
    procs.push(p);
    return p;
  };
  return { spawn, procs };
}
const live = procs => procs.filter(p => !p.killed);
const wait = ms => new Promise(r => setTimeout(r, ms));

test('one process serves every call', async () => {
  const f = fakeSpawn();
  const h = helperClient('x.ps1', { spawn: f.spawn, isWin: true });
  assert.deepEqual(await h.call('vol'), { ok: true, id: 1, r: 'vol' });
  assert.deepEqual(await h.call('media'), { ok: true, id: 2, r: 'media' });
  assert.equal(f.procs.length, 1);
  h.stop();
  assert.equal(live(f.procs).length, 0);
});

test('a late exit of a stopped process does not drop the new one', async () => {
  const f = fakeSpawn();
  const h = helperClient('x.ps1', { spawn: f.spawn, isWin: true });
  await h.call('vol');
  h.stop();                                   // killed, its exit arrives later
  await h.call('vol');
  f.procs[0].emit('exit', 1);                 // must not forget the second process
  await h.call('vol');
  assert.equal(f.procs.length, 2);
  assert.equal(live(f.procs).length, 1);
  assert.equal(h.running(), true);
  h.stop();
});

test('a helper that never becomes ready is killed and the next call starts a new one', async () => {
  const f = fakeSpawn({ ready: false });
  const h = helperClient('x.ps1', { spawn: f.spawn, isWin: true, readyMs: 20 });
  assert.equal((await h.call('vol')).ok, false);
  assert.equal(f.procs[0].killed, true);
  assert.equal(h.running(), false);
  const next = h.call('vol');
  f.procs[1].stdout.write('{"ready":true}\n');
  assert.equal((await next).ok, true);
  assert.equal(live(f.procs).length, 1);
  h.stop();
});

test('a timed-out call replaces the process', async () => {
  const f = fakeSpawn({ answer: false });
  const h = helperClient('x.ps1', { spawn: f.spawn, isWin: true });
  assert.deepEqual(await h.call('media', {}, 20), { ok: false, error: 'timeout' });
  assert.equal(f.procs[0].killed, true);
  assert.equal(h.running(), false);
  h.stop();
});

test('an idle helper quits and comes back on the next call', async () => {
  const f = fakeSpawn();
  const h = helperClient('x.ps1', { spawn: f.spawn, isWin: true, idleMs: 30 });
  await h.call('art');
  await wait(60);
  assert.equal(f.procs[0].killed, true);
  assert.equal(h.running(), false);
  assert.equal((await h.call('art')).ok, true);
  assert.equal(f.procs.length, 2);
  h.stop();
});
