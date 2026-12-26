// Desktop-app additions on top of the settings page (only active inside the Game Deck app)
(function () {
  if (!window.deck) return;
  const OS = deck.platform;                 // 'win32' | 'darwin'
  const HOST = OS === 'darwin' ? 'mac' : 'win';
  const MIN_FW = '1.2.0';
  const MAIL_FW = '1.8.0';
  document.title = 'Game Deck';
  // protocol page: keyboard fallbacks of this computer only
  document.querySelectorAll('#view-proto [data-os]').forEach(e => { e.hidden = e.dataset.os !== HOST; });
  if (OS === 'darwin') {
    METHODS[0][1] = 'Uygulama adıyla aç'; METHODS[0][2] = 'Cihaz Spotlight ile uygulamanın adını arar.';
    METHODS[1][1] = 'Spotlight ile ara'; METHODS[1][2] = "Cihaz Spotlight'a adı yazar ve Enter'a basar.";
  }
  let connecting = false, busy = false, direct = false;

  /* ---- app updates: main process owns networking, verification and installation ---- */
  let updateState = null, updateNoticeShown = false;
  const updateStatus = el('span', { class: 'fwstate', role: 'status', 'aria-live': 'polite' }, 'Henüz kontrol edilmedi.');
  const updateDetail = el('p', { class: 'hint' });
  const updateMessage = el('p', { class: 'hint', hidden: true });
  const updateNotice = el('p', { class: 'hint', hidden: true });
  const updateChannel = el('input', { type: 'checkbox', onchange: async e => {
    try { renderUpdate(await deck.updateChannel(e.target.checked)); } catch (err) { toast('Ayar kaydedilemedi: ' + err.message); }
  } });
  const updateCheck = el('button', { class: 'btn', onclick: async () => {
    try { renderUpdate(await deck.checkUpdates()); } catch (err) { toast('Güncelleme kontrol edilemedi: ' + err.message); }
  } }, 'Güncellemeleri kontrol et');
  const updateApply = el('button', { class: 'btn primary', disabled: true, onclick: async () => {
    try { renderUpdate(await deck.applyUpdate()); } catch (err) { toast('Güncelleme yüklenemedi: ' + err.message); }
  } }, 'Güncelle ve yeniden başlat');
  const updateRepo = el('button', { class: 'btn', hidden: true, onclick: () => deck.openUpdateRepo() }, 'GitHub sayfasını aç');
  const updateBox = el('div', { id: 'appUpdate', style: 'scroll-margin-top:16px' },
    el('div', { class: 'updhead' }, el('b', {}, 'Uygulama'), updateStatus),
    updateNotice, updateDetail, updateMessage, el('div', { class: 'row' }, updateCheck, updateApply, updateRepo));
  document.getElementById('updApp').append(updateBox);
  document.getElementById('devAdvApp').append(el('div', { class: 'panel', id: 'cardChannel' }, el('div', { class: 'panel-h' }, el('h2', {}, 'Güncelleme kanalı')),
    el('div', { class: 'panel-b' }, el('label', { class: 'sw' }, el('span', {}, 'Sadece yayınlanan sürümler', el('small', {}, 'Kapalıysa her yeni değişiklik gelir (main).')), updateChannel))));
  const extras = document.getElementById('extrasApp');
  function openUpdates() {
    document.querySelector('nav.tabs button[data-view="device"]')?.click();
    updateBox.scrollIntoView({ behavior: 'smooth', block: 'start' });
    renderStatus();                         // keep the embedded firmware hint in this same view
  }
  function relativeUpdateDate(date) {
    const seconds = (new Date(date).getTime() - Date.now()) / 1000;
    if (!Number.isFinite(seconds)) return '';
    const r = new Intl.RelativeTimeFormat('tr', { numeric: 'auto' });
    for (const [unit, size] of [['year', 31536e3], ['month', 2592e3], ['day', 86400], ['hour', 3600], ['minute', 60]])
      if (Math.abs(seconds) >= size) return r.format(Math.round(seconds / size), unit);
    return r.format(Math.round(seconds), 'second');
  }
  function renderUpdate(s) {
    if (!s) return;
    updateState = s;
    const working = ['checking', 'downloading', 'installing'].includes(s.phase);
    updateStatus.textContent = ({ current: 'Güncel', available: 'Güncelleme var', checking: 'Kontrol ediliyor…', downloading: 'İndiriliyor…', installing: 'Kuruluyor…', error: 'Hata' })[s.phase] || s.message;
    updateMessage.textContent = s.message; updateMessage.hidden = s.phase !== 'error' && !s.needsInstaller;
    updateDetail.textContent = s.latest ? s.latest.message + ' · ' + s.latest.author + ' · ' + relativeUpdateDate(s.latest.date) : '';
    updateDetail.hidden = !s.latest;
    updateCheck.disabled = working; updateChannel.disabled = working; updateChannel.checked = s.releasesOnly;
    updateApply.disabled = working || !s.packaged || !s.available || s.needsInstaller;
    updateApply.textContent = !s.packaged ? 'Geliştirme modunda yükleme kapalı' : s.phase === 'downloading' ? 'İndiriliyor…' : s.phase === 'installing' ? 'Kuruluyor…' : 'Güncelle ve yeniden başlat';
    updateApply.hidden = !s.available && !working;
    updateRepo.hidden = !s.needsInstaller;
    if (s.receipt && !updateNoticeShown) {
      updateNoticeShown = true;
      updateNotice.textContent = 'Güncellendi: ' + s.receipt.message; updateNotice.hidden = false;
      toast(updateNotice.textContent); openUpdates();
      deck.acknowledgeUpdate().catch(() => {});
    }
  }
  deck.onUpdateState(renderUpdate); deck.onUpdateOpen(openUpdates);
  deck.updateState().then(renderUpdate).catch(() => {});
  setInterval(() => { if (updateState) renderUpdate(updateState); }, 60e3);

  /* ---- automatic connection (main process picks the deck's port, no chooser) ---- */
  // USB first; with no cable to this computer, the deck's Bluetooth data channel (firmware 1.6.0+)
  let bleReady = null, bleTriedAt = 0, bleFails = 0, bleUnpairedNote = false;
  // 2026-10-10: after a Bluetooth link drops (deck restarted or switched off and on) try again every 4 s for 3 minutes,
  // instead of the slow back-off, so the app is back by itself without being restarted
  let bleFastUntil = 0, connectingAt = 0;
  // 2026-12-26, measured on the deck (Windows): connecting within about half a second after the drop works every time;
  // 1.2 s or later Windows never gives this process the services again. So the first try starts at once and goes
  // straight to the deck: no USB look, no pairing question.
  let bleQuick = false;
  window.onBleDropped = () => { bleFails = 0; bleTriedAt = 0; bleFastUntil = Date.now() + 180e3; bleQuick = true; setTimeout(() => deck.connectNow?.(), 0); };
  // 2026-10-22: the scan did not see the deck at all (switched off when the computer started, out of range)
  const bleUnseen = () => typeof bleLastErr !== 'undefined' && !!bleLastErr?.unseen;
  // the window is opened while not connected: try now instead of at the end of the wait
  // what the last unsuccessful scan saw (2026-10-31): none at all = the deck was not advertising / Bluetooth off
  let bleSeenText = '';
  deck.onBleSeen?.(s => {
    const t = !s.names.length ? 'taramada hiç Game Deck görünmedi (cihaz kapalı, uzakta ya da görünür değil)'
      : 'taramada görünen: ' + s.names.join(', ') + ' · aranan ad: ' + s.want + ' (Cihaz ayarları → ad)';
    if (t !== bleSeenText) { bleSeenText = t; log('', '  Bluetooth: ' + t); }
  });
  window.addEventListener?.('focus', () => { if (!port && !connecting && Date.now() - bleTriedAt > 5e3) bleTriedAt = 0; });
  // "Bluetooth ile bağlan" (2026-10-18): connect now. 2026-11-02: connect() itself decides about a running attempt
  // (a Bluetooth scan gives way to the click, a USB attempt is waited for); this used to wait 20 s and then start a
  // second attempt next to the running one (both wrote the port)
  window.__deckBleConnect = async () => {
    if (port) return;
    await deck.bleManual?.(cfg.device?.name || 'Game Deck').catch(() => {});
    const own = !connecting;                                    // the automatic loop may hold the flag: leave it to it
    if (own) { connecting = true; connectingAt = Date.now(); }
    try { bleTriedAt = Date.now(); await connect(false, true); if (port) bleFails = 0; await bleWedgeCheck(); }
    catch (e) { log('er', '  Bluetooth: ' + (e && e.message || e)); }
    finally { if (own) connecting = false; }
    if (port && deviceInfo && !connecting) await afterConnect();   // otherwise the heartbeat below does it
  };
  // Is the deck plugged into this computer? getPorts() may be empty until a port was picked once,
  // so ask the main process too (it answers requestPort without a chooser).
  const usbDeck = async () => {
    try { if ((await navigator.serial.getPorts()).some(p => p.getInfo().usbVendorId === ESP_VID)) return true; } catch (e) {}
    try { return !!(await navigator.serial.requestPort({ filters: [{ usbVendorId: ESP_VID }] })); } catch (e) { return false; }
  };
  // 2026-11-02: can the deck's USB port be opened? A cable to this computer whose port another program holds
  // (Arduino IDE, a browser tab with the settings page) used to drop a working Bluetooth link every cycle:
  // switch to USB, fail to open, reconnect Bluetooth, repeat.
  let usbBusyNote = false;
  const usbOpenable = async () => {
    let p = null;
    try { p = (await navigator.serial.getPorts()).find(x => x.getInfo().usbVendorId === ESP_VID) || await navigator.serial.requestPort({ filters: [{ usbVendorId: ESP_VID }] }); } catch (e) { return false; }
    try { await p.open({ baudRate: 115200 }); } catch (e) { return false; }
    try { await p.close(); } catch (e) {}
    return true;
  };
  let autoRun = 0;                                              // the invocation that owns `connecting`
  // 2026-11-04: Chromium's Web Bluetooth on Windows: once the data channel was lost, every new attempt in this process
  // finds the deck (gatt.connect works) but never gets its services. Measured on the real deck: no recovery in the
  // same process (same device, new scan, all services, 20 s pause), a new process connects in 16-20 s. It started
  // each time the Windows Bluetooth adapter stopped answering (BTHUSB event 3). After two such failures (three if
  // this process never had a Bluetooth link) the app restarts itself (main.js ble-relaunch); while the user is in the
  // window it only says so and restarts once the window is left.
  const bleWedgeErr = e => !!e && !e.unseen && ((e.name === 'TimeoutError' && /^(servis|yazma kanalı|okuma kanalı|bildirim) /.test(e.message || ''))
    || (e.name === 'NetworkError' && /retrieve services/i.test(e.message || '')));
  let bleWedges = 0, bleHadLink = false, bleWedgeNote = false;
  const bleWedgeCheck = async () => {
    if (port?.isBle) { bleWedges = 0; bleHadLink = true; bleWedgeNote = false; return; }
    if (!bleWedgeErr(typeof bleLastErr !== 'undefined' ? bleLastErr : null)) { bleWedges = 0; return; }
    if (++bleWedges < (bleHadLink ? 2 : 3)) return;
    if (!bleWedgeNote) {
      bleWedgeNote = true;
      const n = await deck.bleAdapterTimeouts?.().catch(() => null);
      log('er', '  Bluetooth takıldı: Windows Bluetooth katmanı cihazın servislerini artık getirmiyor' + (n ? ' · bilgisayarın Bluetooth adaptörü son 15 dakikada ' + n + ' kez yanıt vermedi (adaptörü USB 2.0 portuna ya da uzatma kablosuna tak, güç tasarrufunu kapat, sürücüyü güncelle)' : ''));
    }
    const r = await deck.bleRelaunch?.().catch(() => null);
    if (r?.ok) { log('er', '  Bluetooth: uygulama yeniden başlatılıyor'); return; }
    if (r?.reason === 'focused') serialNote('Bluetooth bağlantısı takıldı. Pencereden çıkınca uygulama kendini yeniden başlatır (ya da kapatıp aç). Sık oluyorsa bilgisayarın Bluetooth adaptörünü çıkarıp tak.');
  };
  // 2026-12-26: react to the cable at once instead of at the next 3 s round. Through the main process: a Bluetooth
  // scan needs its user gesture. Unplugged: 2.5 s first, a deck that only restarted is back on USB by then.
  navigator.serial?.addEventListener?.('connect', () => { for (const ms of [50, 600]) setTimeout(() => { if (!port || port.isBle) deck.connectNow?.(); }, ms); });
  navigator.serial?.addEventListener?.('disconnect', () => {
    if (cfg.device.connection === 'usb') return;
    deck.blePaired?.(cfg.device.name || 'Game Deck').catch(() => {});   // the slow Windows question, asked meanwhile
    setTimeout(() => { if (!port && !connecting && !busy) { bleTriedAt = 0; deck.connectNow?.(); } }, 2500);
  });
  window.__deckAutoConnect = async () => {
    // stuck rule: 120 s is above the slowest attempt that still makes progress (USB try, blePaired up to 15-20 s,
    // Bluetooth steps up to ~75 s with their own time limits). Also covers an attempt started by a click / at load
    // (connectRun without `connecting`), which would otherwise block the automatic loop for good.
    const runOld = typeof connectRun === 'function' && connectRun() && Date.now() - connectRunAt() > 120e3;
    if ((connecting && Date.now() - connectingAt > 120e3) || runOld) {
      log('er', '  Bağlantı denemesi takıldı, yeniden deneniyor'); connecting = false; autoRun++;   // its finally no longer owns the flag
      if (typeof connectAbandon === 'function') connectAbandon();   // whatever the hung attempt opens later is discarded (body.html)
      if (!deviceInfo) try { await disconnect(); } catch (e) {}     // a half-open port; a working connection (a click) stays
    }
    // connectRun: a "USB ile bağlan" click is connecting right now
    if (connecting || busy || (typeof connectRun === 'function' && connectRun()) || (port && !port.isBle)) return;
    connecting = true; connectingAt = Date.now(); const me = ++autoRun, quick = bleQuick && !port && cfg.device.connection !== 'usb' && typeof lastBleDev !== 'undefined' && !!lastBleDev;
    bleQuick = false;
    try {
      if (quick) {
        bleTriedAt = Date.now();
        if (await connect(true, true) !== 'busy' && !port) bleFails++;
        await bleWedgeCheck();
      }
      if (port) {                                               // on Bluetooth: move to USB as soon as the cable is here
        if (!(await usbDeck())) { usbBusyNote = false; return; }
        if (!(await usbOpenable())) {
          if (!usbBusyNote) log('', '  Kablo bağlı ama USB portu başka bir programda açık (Arduino IDE, tarayıcıdaki ayar sayfası): Bluetooth\'ta kalınıyor');
          usbBusyNote = true; return;
        }
        usbBusyNote = false;
        log('', '  Kablo bağlı: USB\'ye geçiliyor'); await disconnect();
      }
      if (!port) await connect(true);                           // USB always first
      // No cable to this computer: the deck's Bluetooth data channel
      // after failed tries wait longer (12 s, 30 s, 1 min, then 5 min) so Windows isn't asked to pair over and over
      // a deck this app already reached is tried directly (no scan, no pairing prompt): every 15 s at most
      // a deck the scan did not see cannot raise a pairing prompt either: every 20 s, so a deck switched on after the
      // computer started connects within seconds (2026-10-22; it waited up to 5 min)
      const bleWait = Date.now() < bleFastUntil ? 4e3 : (typeof lastBleDev !== 'undefined' && lastBleDev) ? 15e3 : bleUnseen() ? 20e3 : [12e3, 30e3, 60e3][bleFails] || 300e3;
      const bleDue = !port && cfg.device.connection !== 'usb' && Date.now() - bleTriedAt > bleWait;
      if (bleDue) {
        if (!('bluetooth' in navigator)) { if (bleReady !== false) log('er', '  Bluetooth: bu pencerede Web Bluetooth yok'); bleReady = false; }
        if (bleReady === null) {
          bleReady = await deck.bleReady().catch(() => false);
          if (!bleReady) log('er', '  Bluetooth kapalı: Mac-Kur.command bir kez yeniden çalıştırılmalı (Bluetooth izni).');
        }
        if (bleReady) {
          bleTriedAt = Date.now();
          const avail = await navigator.bluetooth.getAvailability?.().catch(() => true);
          if (avail === false) log('er', '  Bluetooth: bilgisayarın Bluetooth\'u kapalı ya da uygulamanın izni yok');
          else if (!(await deck.blePaired?.(cfg.device.name || 'Game Deck').catch(() => true) ?? true)) {
            if (!bleUnpairedNote) log('', '  Bluetooth: cihaz bu bilgisayarla eşleşmemiş. Cihazda Bağlantılar → Yeni cihaz eşleştir, sonra Windows Ayarlar → Bluetooth ve cihazlar → Cihaz ekle → Bluetooth.');
            bleUnpairedNote = true;
          } else {
            bleUnpairedNote = false;
            // "busy": skipped because a click is connecting; not a failed Bluetooth try
            if (await connect(true, true) !== 'busy') { bleFails = port ? 0 : bleUnseen() ? bleFails : bleFails + 1; await bleWedgeCheck(); }
          }
        }
      }
    } catch (e) { log('er', '  Bağlantı: ' + (e && e.message || e)); } finally { if (autoRun === me) connecting = false; }
    if (port && deviceInfo && !connecting) await afterConnect();
  };
  async function afterConnect() {
    checkedPort = port;
    direct = false;
    if (!deviceInfo.fw || !verGE(deviceInfo.fw, MIN_FW)) {
      serialNote('Uygulamaları doğrudan açmak için kartta firmware v' + MIN_FW + ' gerekiyor (kartta v' + (deviceInfo.fw || '?') + ' var). Cihaz ayarları → Firmware yükle ile güncelle; o zamana kadar cihaz eski klavye yöntemiyle açar.');
      fwNeeded = true; renderStatus(); renderEditor();
    } else {
      try { const host = await deck.hostName?.().catch(() => '') || ''; await send({ cmd: 'companion', os: HOST, mediaLaunch: true, ack: true, idle: idleSec, ...(host ? { host } : {}) }, 2500, true); direct = true; } catch (e) {}
    }
    // 1.17.0: register this computer on the deck so its "Bilgisayarı aç" key can wake it (Wake-on-LAN)
    if (deviceInfo.fw && verGE(deviceInfo.fw, '1.17.0')) {
      try {
        const nic = await deck.wolInfo?.().catch(() => null), host = await deck.hostName?.().catch(() => '') || '';
        if (nic && nic.mac) await send({ cmd: 'wol_add', name: (host || nic.name || 'Bilgisayar').slice(0, 24), mac: nic.mac }, 2500, true);
      } catch (e) {}
    }
    pushStatus();
    await pollStats(true);
  }
  // flashing needs the port to itself
  const _flashTo = flashTo;
  flashTo = async function (p) { busy = true; try { return await _flashTo(p); } finally { busy = false; } };

  /* ---- heartbeat: while this arrives, the deck sends launch events instead of typing ---- */
  // idle seconds of this computer: with two computers the deck follows the one in use (firmware 1.9.1)
  let idleSec = 0;
  setInterval(() => { deck.idleTime?.().then(v => { if (typeof v === 'number' && v >= 0) idleSec = v; }).catch(() => {}); }, 1000);
  let checkedPort = null;
  setInterval(() => {
    // the page may have connected on its own (already-allowed port): run the direct-mode handshake once per connection
    if (port && deviceInfo && checkedPort !== port && !connecting && !busy) { checkedPort = port; afterConnect(); }
    if (writer && deviceInfo && direct && !busy) sendRaw({ cmd: 'companion', os: HOST, mediaLaunch: true, idle: idleSec });
    if (!port) direct = false;
    if (port?.isBle) bleHadLink = true;
    pushStatus();
  }, 2000);
  function pushStatus() {
    const on = !!(port && deviceInfo);
    deck.status({ connected: on, direct: on && direct, mail: on && !!deviceInfo.fw && verGE(deviceInfo.fw, MAIL_FW), text: on ? (deviceInfo.name || 'Game Deck') + (deviceInfo.fw ? ' · v' + deviceInfo.fw : '') + (port.isBle ? ' · Bluetooth' : '') : 'Bağlı değil' });
    const ct = document.getElementById('connText');
    if (on && ct) ct.textContent = (deviceInfo.name || 'Cihaz') + (deviceInfo.fw ? ' · v' + deviceInfo.fw : '') + (port.isBle ? ' · Bluetooth' : '');
  }

  /* ---- the deck asked us to open an app ---- */
  window.onDeckLaunch = async m => {
    log('rx', '← aç: ' + (m.name || m.app));
    const a = cfg.apps.find(x => x.id === m.app);       // local settings fill in what the deck doesn't know yet
    if (a) Object.assign(m, { name: a.name, method: a.launch.method, value: a.launch.value, path: a.targets?.win || a.launch.path || '', mac: a.targets?.mac || a.launch.mac || '', bg: !!a.bg });
    const r = await deck.launch(m);
    if (r && r.ok) log('', '  açıldı (' + r.how + ')');
    else {
      const msg = (m.name || 'Uygulama') + ' açılamadı: ' + (r && r.error || 'bilinmeyen hata');
      log('er', '  ' + msg); toast(msg); deck.notify('Game Deck', msg);
    }
  };

  /* ---- optional Windows CPU sensor driver: explicit consent and one UAC ---- */
  if (OS === 'win32') {
    let sensorWorking = false, sensorInstalled = false, sensorFps = false, sensorFpsOld = false, sensorStatusRevision = 0;
    const sensorNote = el('p', { class: 'hint', role: 'status', 'aria-live': 'polite', style: 'white-space:pre-line' }, 'CPU sıcaklığı ve oyun içi FPS için bir kez yönetici onayı gerekir.');
    const consentText = el('p', { class: 'hint' });
    const consentConfirm = el('button', { class: 'btn primary' });
    const consentCancel = el('button', { class: 'btn', onclick: () => { sensorConsent.hidden = true; } }, 'Vazgeç');
    const sensorConsent = el('div', { hidden: true }, consentText, el('div', { class: 'row' }, consentConfirm, consentCancel));
    function renderSensorButtons() {
      sensorButton.disabled = sensorWorking; sensorRemove.disabled = sensorWorking;
      sensorRemove.hidden = !sensorInstalled;
      exNow('sensorPanel', sensorWorking ? 'İşlem sürüyor…' : !sensorInstalled ? 'Kurulu değil' : !sensorFps ? 'FPS eksik' : sensorFpsOld ? 'Güncelleme var' : 'Kurulu');
      sensorButton.textContent = !sensorInstalled ? 'CPU sıcaklığı ve FPS için kur' : !sensorFps ? 'Oyun FPS ölçümünü ekle' : sensorFpsOld ? 'FPS ölçümünü güncelle' : 'Sensör kurulumunu yenile';
    }
    async function performSensorAction(remove) {
      if (sensorWorking) return;
      sensorStatusRevision++;
      sensorWorking = true; sensorConsent.hidden = true; renderSensorButtons();
      sensorNote.textContent = remove ? 'Windows yönetici onayı isteyecek; sensör kurulumu kaldırılıyor…' : 'Dosyalar doğrulanıyor; Windows yönetici onayı isteyecek…';
      try {
        const r = await (remove ? deck.uninstallSensors() : deck.installSensors());
        sensorNote.textContent = r.message;
        if (r.ok) sensorInstalled = !remove;
        // Check partial installs/removals too, without replacing the detailed result.
        try { const s = await deck.sensorStatus(); sensorInstalled = s.installed; sensorFps = !!s.fps; sensorFpsOld = !!s.fpsOld; } catch (_) {}
      } catch (e) { sensorNote.textContent = (remove ? 'Sensör kaldırılamadı: ' : 'Sensör kurulamadı: ') + e.message; }
      finally { sensorWorking = false; renderSensorButtons(); }
    }
    function askSensorConsent(remove) {
      if (sensorWorking) return;
      consentText.textContent = remove
        ? 'Bu kullanıcıya ait sensör görevi ve dosyaları kaldırılacak. PawnIO yalnız Game Deck (Volkan Deck) kurduysa ve başka bir Windows kullanıcısının sensör görevi yoksa kaldırılır. CPU sıcaklığı “—” görünecek. Devam edilsin mi?'
        : 'Windows CPU sıcaklığını yalnız bir sürücü üzerinden okuyabildiği için imzalı, açık kaynaklı ve çekirdek düzeyinde çalışan PawnIO sürücüsü kurulacak. Oyun içi FPS için Intel\'in imzalı, açık kaynaklı PresentMon aracı kurulur; oyuna hiçbir şey eklemez, Windows\'un kare olaylarını okur. Bu kullanıcı her oturum açtığında sensörü ve FPS\'i yönetici yetkileriyle okuyan iki başlangıç görevi kurulacak. Ağda dinleyen hiçbir hizmet yoktur. Kurulumu “Kaldır” düğmesiyle kaldırabilirsiniz.';
      consentConfirm.textContent = remove ? 'Kaldır' : 'Anladım, kur';
      consentConfirm.onclick = () => performSensorAction(remove);
      sensorConsent.hidden = false; consentConfirm.focus();
    }
    const sensorButton = el('button', { class: 'btn', onclick: () => askSensorConsent(false) }, 'CPU sıcaklığı için sürücüyü kur');
    const sensorRemove = el('button', { class: 'btn', hidden: true, onclick: () => askSensorConsent(true) }, 'Sensör sürücüsünü kaldır');
    const sensorBox = exRow('sensorPanel', 'activity', 'CPU sıcaklığı ve oyun FPS', '', sensorNote, el('div', { class: 'row' }, sensorButton, sensorRemove), sensorConsent,
      el('p', { class: 'hint' }, 'Kurmazsan CPU yükü çalışır; sıcaklık ve FPS “—” görünür.'));
    // FPS diagnostics (2026-10-12): which step is missing when the card stays empty
    const fpsLine = el('p', { class: 'hint mono', style: 'white-space:pre-line' }, '');
    sensorBox.querySelector('.exbody').append(fpsLine);
    window.onFpsInfo = (info, fps) => {
      if (!sensorInstalled) { fpsLine.textContent = ''; return; }
      if (!sensorFps) { fpsLine.textContent = 'FPS: PresentMon kurulu değil → “Oyun FPS ölçümünü ekle”.'; return; }
      if (!info) { fpsLine.textContent = 'FPS: bilgi yok'; return; }
      const lines = [];
      if (!info.file) lines.push('FPS görevi: fps.json yok (görev hiç yazmadı; oturumu kapatıp açmayı ya da kurulumu yenilemeyi dene).');
      else lines.push('FPS görevi: son yazma ' + info.age + ' sn önce' + (info.age > 4 ? ' (şu an kare gönderen program yok ya da görev durdu)' : ''));
      lines.push('Ön plandaki süreç: ' + (info.fgSeen ? (info.fg || '?') : 'okunamıyor'));
      if (info.procs.length) lines.push('Kare gönderenler: ' + info.procs.map(p => p.name + ' (' + p.pid + ', ' + Math.round(p.fps) + ' fps)').join(', '));
      lines.push('Karta giden: ' + (fps && fps.fps != null ? Math.round(fps.fps) + ' fps · ' + fps.app : 'yok'));
      fpsLine.textContent = lines.join('\n');
    };
    extras.append(sensorBox); renderSensorButtons();
    const revision = sensorStatusRevision;
    deck.sensorStatus().then(s => {
      if (revision !== sensorStatusRevision) return;
      sensorInstalled = s.installed; sensorFps = !!s.fps; sensorFpsOld = !!s.fpsOld; renderSensorButtons();
      if (s.installed && s.fps && s.fpsOld) sensorNote.textContent = 'FPS ölçümünün yeni sürümü var: “FPS ölçümünü güncelle” (yönetici onayı ister) daha düzgün ölçer.';
      else if (s.installed && !s.fps) sensorNote.textContent = 'Oyun içi FPS için kurulumu bir kez daha çalıştır (“Oyun FPS ölçümünü ekle”, yönetici onayı ister).';
      else if (s.installed) sensorNote.textContent = s.live ? 'Sensör ve FPS görevleri çalışıyor.' : 'Sensör kurulmuş; değer bekleniyor. Gerekirse kurulumu yenile.';
    }).catch(() => {});
  }

  /* ---- Outlook: new mail → a note on the deck (firmware 1.8.0); the main process watches Outlook ---- */
  {
    let mail = { settings: { enabled: true, seconds: 10, subject: true }, state: {} };
    const mailReady = () => !busy && !!writer && !!deviceInfo && direct && !!deviceInfo.fw && verGE(deviceInfo.fw, MAIL_FW);
    const noteFor = (subject, unread, fresh) => ({ cmd: 'mail', subject, ...(unread != null ? { unread } : {}), new: fresh || 1, ms: mail.settings.seconds * 1000 });
    deck.onMail(m => {
      if (!mailReady()) return;
      log('rx', '✉ Outlook: yeni posta' + (m.subject ? ' · ' + m.subject : ''));
      sendRaw(noteFor(m.subject, m.unread, m.fresh));
    });
    window.onDeckMail = async m => {
      if (m.action !== 'open') return;
      log('rx', '← Outlook aç');
      try {
        const r = await deck.openOutlook();
        if (!r || !r.ok) { const msg = 'Outlook açılamadı: ' + (r && r.error || 'bilinmeyen hata'); log('er', '  ' + msg); toast(msg); deck.notify('Game Deck', msg); }
      } catch (e) { log('er', '  Outlook açılamadı: ' + e.message); }
    };
    const on = el('input', { type: 'checkbox', onchange: e => setMail({ enabled: e.target.checked }) });
    const subject = el('input', { type: 'checkbox', onchange: e => setMail({ subject: e.target.checked }) });
    const seconds = el('select', { onchange: e => setMail({ seconds: Number(e.target.value) }) });
    for (const n of [5, 10, 15, 30, 60]) seconds.append(el('option', { value: n }, n + ' saniye'));
    const test = el('button', { class: 'btn', onclick: () => {
      if (!mailReady()) { toast(deviceInfo?.fw && !verGE(deviceInfo.fw, MAIL_FW) ? 'Bildirim için kartta firmware v' + MAIL_FW + ' gerekiyor' : 'Cihaz bağlı değil'); return; }
      sendRaw(noteFor(OS === 'win32' && mail.settings.subject ? 'Deneme: Game Deck bildirimi' : '', mail.state.unread, 1));
      toast('Deneme bildirimi gönderildi');
    } }, 'Deneme bildirimi');
    const box = exRow('mailPanel', 'mail', 'Outlook bildirimi', '',
      el('label', { class: 'sw' }, el('span', {}, 'Yeni postada cihazda bildirim', el('small', {}, 'Basınca Outlook açılır; çevirince kapanır.')), on),
      OS === 'win32' ? el('label', { class: 'sw' }, el('span', {}, 'Konuyu göster'), subject) : null,
      el('label', { class: 'field' }, el('span', {}, 'Ekranda kalma süresi'), seconds),
      el('div', { class: 'row' }, test),
      el('p', { class: 'hint' }, OS === 'darwin' ? 'Outlook ayarlarında Dock simgesi rozeti açık olmalı; macOS\'te konu okunamaz.' : 'Yalnız klasik Outlook açıkken çalışır.'));
    const status = box.querySelector('.now');
    extras.append(box);
    const renderMail = () => {
      const s = mail.settings, st = mail.state || {};
      on.checked = s.enabled; subject.checked = s.subject; subject.disabled = !s.enabled; seconds.value = String(s.seconds); seconds.disabled = !s.enabled;
      status.textContent = !s.enabled ? 'Kapalı'
        : !(port && deviceInfo) ? 'Cihaz bağlı değil'
        : !deviceInfo.fw || !verGE(deviceInfo.fw, MAIL_FW) ? 'Kartta firmware v' + MAIL_FW + ' gerekiyor'
        : !st.active ? 'Bekleniyor'
        : st.error && st.running ? "Outlook'a ulaşılamadı"
        : !st.running ? (OS === 'win32' && st.newOutlook ? 'Yeni Outlook açık; klasik Outlook gerekli' : 'Outlook açık değil')
        : 'İzleniyor' + (st.unread != null ? ' · ' + st.unread + ' okunmamış' : '');
      status.title = st.error || '';
    };
    const setMail = async patch => {
      try { mail = await deck.mailSettings(patch); } catch (e) { toast('Ayar kaydedilemedi: ' + e.message); }
      renderMail();
    };
    deck.onMailState(st => { mail.state = st; renderMail(); });
    deck.mailSettings().then(r => { mail = r; renderMail(); }).catch(() => {});
    setInterval(renderMail, 2000);                // connection and firmware changes
  }

  /* ---- automatic weather location, including while the deck is disconnected ---- */
  let locationPolling = false, geoAttempted = false, geoAt = 0, geoOK = false;
  const geoKey = KEY + '.location-attempt';
  async function requestLocation(retry = false) {
    if (!cfg.home?.weather?.auto || locationPolling) return;
    locationPolling = true;
    weatherLocationStatus = 'Konum aranıyor…';
    const status = document.getElementById('wxLocationStatus'); if (status) status.textContent = weatherLocationStatus;
    try {
      await deck.stats({ weather: cfg.home.weather, geolocation: { pending: true } });
      let geo = null, previous = '';
      try { previous = localStorage.getItem(geoKey) || ''; } catch (_) {}
      let allowed = retry || !previous;
      if (!allowed) {
        try { allowed = (await navigator.permissions.query({ name: 'geolocation' })).state === 'granted'; } catch (_) {}
      }
      if (allowed && navigator.geolocation && await deck.locationAvailable()) {
        try { localStorage.setItem(geoKey, 'attempted'); } catch (_) {}
        geo = await new Promise(resolve => {
          const timer = setTimeout(() => resolve(null), 15000);
          navigator.geolocation.getCurrentPosition(p => { clearTimeout(timer); resolve({ lat: p.coords.latitude, lon: p.coords.longitude }); }, () => { clearTimeout(timer); resolve(null); }, { timeout: 15000, maximumAge: 3600000, enableHighAccuracy: false });
        });
        if (geo) { try { localStorage.setItem(geoKey, 'granted'); } catch (_) {} }
      }
      geoAttempted = true; geoAt = Date.now(); geoOK = !!geo;
      await deck.stats({ weather: cfg.home.weather, geolocation: geo });
    } catch (_) {
      geoAttempted = true; geoAt = Date.now(); geoOK = false;
      await deck.stats({ weather: cfg.home.weather, geolocation: null }).catch(() => {});
    } finally { locationPolling = false; }
    await pollLocation();
  }
  window.retryWeatherLocation = () => requestLocation(true);
  // back from System Settings with the permission granted: try again right away
  window.addEventListener?.('focus', () => { if (cfg.home?.weather?.auto && geoAttempted && !geoOK && !locationPolling) requestLocation(true); });
  async function pollLocation() {
    if (locationPolling || !cfg.home?.weather?.auto || ['downloading', 'installing'].includes(updateState?.phase)) return;
    // after a failure (e.g. permission lost after an update) retry every 5 min instead of hourly
    if (!geoAttempted || Date.now() - geoAt >= (geoOK ? 3600000 : 300000)) { await requestLocation(); return; }
    weatherLocationFailed = geoAttempted && !geoOK;
    for (const id of ['wxLocationSettings', 'wxLocationHint']) { const e = document.getElementById(id); if (e) e.hidden = !weatherLocationFailed; }
    locationPolling = true;
    try {
      const snapshot = await deck.stats({ weather: cfg.home.weather });
      if (!cfg.home?.weather?.auto) return;
      const loc = snapshot.location;
      weatherLocationStatus = loc?.error || (loc?.pending ? 'Konum aranıyor…' : '');
      weatherLocationSource = loc?.source || '';
      weatherLocationFailed = geoAttempted && !geoOK || weatherLocationSource === 'last';
      for (const id of ['wxLocationSettings', 'wxLocationHint']) { const e = document.getElementById(id); if (e) e.hidden = !weatherLocationFailed; }
      if (loc?.city) {
        const w = cfg.home.weather;
        if (w.city !== loc.city || w.lat !== loc.lat || w.lon !== loc.lon) { Object.assign(w, { city: loc.city, lat: loc.lat, lon: loc.lon }); save(); drawScreen(); renderJson(); }
      }
      const selected = document.getElementById('wxSelected'), status = document.getElementById('wxLocationStatus');
      if (selected) selected.textContent = weatherLocationLabel();
      if (status) status.textContent = weatherLocationStatus;
    } catch (_) { weatherLocationStatus = 'Konum bulunamadı'; const status = document.getElementById('wxLocationStatus'); if (status) status.textContent = weatherLocationStatus; }
    finally { locationPolling = false; }
  }
  pollLocation(); setInterval(pollLocation, 5000);

  /* ---- cached widget groups (firmware 1.4.0+), full snapshot after reconnect ---- */
  const statsRates = { cpu: 1000, gpu: 1000, net: 1000, fps: 1000, ram: 2000, game: 5000, time: 60000, weather: 900000, fx: 1800000 };
  let statsPolling = false, statsPort = null, statsWriter = null;
  let statsSent = {}, statsSlow = {};
  async function pollStats(full = false) {
    if (statsPolling || busy || !writer || !deviceInfo?.fw || !verGE(deviceInfo.fw, '1.4.0')) return;
    if (updateState && ['downloading', 'installing'].includes(updateState.phase)) return;
    statsPolling = true;
    const link = writer, connectedPort = port;
    try {
      const snapshot = await deck.stats({ weather: cfg.home?.weather || null, games: window.deckGameLists?.() });
      window.onGameInfo?.(snapshot.game, snapshot.gameInfo);
      window.onFpsInfo?.(snapshot.fpsInfo, snapshot.fps);
      if (writer !== link || port !== connectedPort || busy || !deviceInfo?.fw || !verGE(deviceInfo.fw, '1.4.0')) return;
      if (statsPort !== port || statsWriter !== writer) { full = true; statsSent = {}; statsSlow = {}; statsPort = port; statsWriter = writer; }
      const now = Date.now(), groups = {};
      for (const [group, rate] of Object.entries(statsRates)) {
        if (!snapshot[group]) continue;
        const slow = ['weather', 'fx', 'game'].includes(group), value = slow ? JSON.stringify(snapshot[group]) : '';
        // First successful slow response / a newly chosen city should appear immediately.
        if (full || !statsSent[group] || now - statsSent[group] >= rate || (slow && statsSlow[group] !== value)) {
          groups[group] = snapshot[group]; statsSent[group] = now; if (slow) statsSlow[group] = value;
        }
      }
      if (!Object.keys(groups).length) return;
      await sendRaw({ cmd: 'stats', ...groups });
      window.onDeckStats?.(groups);
    } catch (e) {} finally { statsPolling = false; }
  }
  setInterval(() => pollStats(), 1000);
  // Bluetooth watchdog (2026-10-10): a deck that restarted can leave the link half open (nothing arrives, writes
  // hang). The deck answers every second's stats; 10 s of silence → ask hello, no answer → drop and reconnect.
  let bleProbe = false;
  setInterval(async () => {
    if (!port || !port.isBle || bleProbe || busy || connecting || Date.now() - lastRxAt < 10e3) return;
    bleProbe = true;
    try { await send({ cmd: 'hello' }, 2000, true); }
    catch (e) { log('er', '  Bluetooth: cihaz yanıt vermiyor, yeniden bağlanılıyor'); try { await disconnect(); } catch (_) {} window.onBleDropped(); }
    finally { bleProbe = false; }
  }, 3000);

  /* ---- media + volume/brightness pages (firmware 1.3.0+): this computer feeds the deck ---- */
  const MEDIA_FW = '1.3.0';
  let mediaTarget = (cfg.pages && cfg.pages.media && cfg.pages.media.player) || 'auto';
  let lastArtKey, wantArtKey = '', wantArtAt = 0, artGeneration = 0, mediaRevision = 0, artBusy = false, deckPage = '', controlling = 0, controlAt = 0;
  window.onDeckSerialOpen = () => { lastArtKey = undefined; wantArtKey = ''; artGeneration++; mediaRevision++; deckPage = ''; };
  const pagesOn = () => { const p = cfg.pages || {}; return { media: !p.media || p.media.enabled !== false, sys: !p.system || p.system.enabled !== false }; };
  const hostReady = () => !(updateState && ['downloading', 'installing'].includes(updateState.phase)) && !busy && !!writer && !!deviceInfo && direct && !!deviceInfo.fw && verGE(deviceInfo.fw, MEDIA_FW);
  // One poll in flight per lane; a concurrent run requests one more after completion.
  function createPollRunner(poll, cadence, timers = { setTimeout: (fn, ms) => setTimeout(fn, ms), clearTimeout: id => clearTimeout(id) }) {
    let active = false, again = false, timer = null;
    async function run() {
      if (timer != null) { timers.clearTimeout(timer); timer = null; }
      if (active) { again = true; return; }
      active = true;
      try { do { again = false; await poll(); } while (again); }
      catch (e) { console.error('Bilgisayar sorgusu', e); }
      finally { active = false; timer = timers.setTimeout(run, cadence()); }
    }
    return run;
  }
  // Media: 0.5 s playing, 1 s paused; other pages 2 s, unknown 1 s. Bluetooth the same (2026-12-26: a message takes ~60 ms).
  function mediaCadence() {
    const ms = deckPage === 'media' || deckPage === 'quick' ? (hostDemo.media.playing ? 500 : 1000) : deckPage ? 2000 : 1000;
    return ms;
  }
  const sysCadence = () => ['system', 'media', 'quick'].includes(deckPage) ? 1000 : 2000;
  const controlBusy = () => controlling > 0 && performance.now() - controlAt < 3000;
  // 2026-12-26: "none" (the default) opens the player used last, else Spotify (Mac: Apple Music); "off" opens nothing.
  // A browser is not remembered: its last tab may have been any video.
  let usedPlayer = ''; try { usedPlayer = localStorage.getItem('gamedeck.player') || ''; } catch (e) {}
  function idlePlayer() {
    const l = cfg.pages?.media?.launch || 'none';
    return l === 'off' ? 'none' : l !== 'none' ? l : usedPlayer || (HOST === 'mac' ? 'music' : 'spotify');
  }
  function rememberPlayer(m) {
    if (!m.playing || m.player === usedPlayer || !(['spotify', 'music'].includes(m.player) || m.name === 'YouTube Music')) return;
    usedPlayer = m.player; try { localStorage.setItem('gamedeck.player', usedPlayer); } catch (e) {}
  }
  async function pollMedia() {
    if (!hostReady() || !(pagesOn().media || deckPage === 'quick') || controlBusy()) return;
    const link = writer, revision = mediaRevision, generation = artGeneration, started = performance.now();
    const st = await deck.hostState({ target: mediaTarget, launch: idlePlayer(), media: true, sys: false });
    // A button press or reconnect makes this answer stale.
    if (writer !== link || revision !== mediaRevision || generation !== artGeneration || controlBusy() || !hostReady() || !st?.media) return;
    await sendRaw({ cmd: 'media', ...st.media }, () => revision === mediaRevision);
    Object.assign(hostDemo.media, st.media); hostDemo.at = performance.now(); rememberPlayer(st.media);
    const key = st.media.artKey || '';
    if (hostDemo.artKey !== key) { hostDemo.art = null; hostDemo.artKey = key; }
    if (key !== wantArtKey) { wantArtKey = key; wantArtAt = started; }
    pushArt();                                            // cover loading never holds up media polling
  }
  // Wait up to 4 s for a cover; drop it if its track is no longer current.
  async function pushArt() {
    if (artBusy) return;
    artBusy = true;
    try {
      while (hostReady() && (pagesOn().media || deckPage === 'quick') && wantArtKey !== lastArtKey) {
        const key = wantArtKey, link = writer, generation = artGeneration;
        if (!key) { if (await sendRaw({ cmd: 'media_art', key: '' })) lastArtKey = ''; else break; continue; }
        const art = await deck.mediaArt(key, 4000);
        if (writer !== link || generation !== artGeneration) break;
        if (key !== wantArtKey) continue;                   // track changed while loading
        if (!art || art.key !== key) {
          if (lastArtKey && await sendRaw({ cmd: 'media_art', key: '' })) lastArtKey = '';
          break;
        }
        if (await sendRaw({ cmd: 'media_art', ...art }, () => writer === link && key === wantArtKey)) {
          lastArtKey = key; setMediaArt(art);
          if (deck.debug) console.log('[Volkan süre] kapak', Math.round(performance.now() - wantArtAt) + ' ms', '(sorgu başı → yazıldı)');
        } else if (writer === link && key === wantArtKey) break;
      }
    } catch (e) { console.error('Kapak', e); } finally { artBusy = false; }
  }
  async function pollSys() {
    // 2026-12-26: also with the Ses ve parlaklık page switched off; the microphone sign, the keys and the quick panel need it
    if (!hostReady()) return;
    const link = writer;
    const st = await deck.hostState({ target: mediaTarget, media: false, sys: true, music: Object.values(cfg.keys || {}).some(l => l?.includes?.('__tmusic')) });
    if (writer !== link || !hostReady() || !st?.sys) return;
    if (st.sys.vol != null) Object.assign(hostDemo.sys, { vol: st.sys.vol, mute: !!st.sys.mute, bright: st.sys.bright ?? hostDemo.sys.bright, micMute: st.sys.micMute ?? null });
    await sendRaw({ cmd: 'sys', vol: st.sys.vol, mute: !!st.sys.mute, bright: st.sys.bright, micMute: st.sys.micMute ?? null, ...('music' in st.sys ? { music: st.sys.music, musicName: st.sys.musicName } : {}) });
  }
  deck.onPageVisible?.(v => window.onPageVisible?.(v));
  window.onDeckSelect = id => {
    const was = deckPage; deckPage = String(id || '');
    if (deckPage !== was && (['media', 'quick'].includes(deckPage) || was === 'media')) runMedia();
    if (['system', 'quick'].includes(deckPage) && was !== deckPage) runSys();
  };
  window.onDeckMedia = async m => {
    if (m.player) { mediaTarget = m.player; pageState.player = m.player; }
    mediaRevision++;
    if (m.action === 'select') { log('rx', '← oynatıcı: ' + mediaTarget); runMedia(); return; }
    controlling++; controlAt = performance.now();
    try {
      const r = await deck.mediaControl(m.action, mediaTarget, { launch: idlePlayer() });
      if (!r || !r.ok) log('er', '  medya: ' + (r && r.error || 'hata'));
    } catch (e) { log('er', '  medya: ' + e.message); }
    finally {
      controlling--; mediaRevision++; runMedia();
      // the player publishes the new song a moment after the button: look again soon instead of at the next round
      if (['next', 'prev'].includes(m.action)) for (const ms of [250, 600]) setTimeout(runMedia, ms);
    }
  };
  // volume / brightness changes arrive every ~60 ms while the knob turns: keep only the newest, one call at a time
  let sysPending = null, sysBusy = false;
  let outputBusy = false;
  async function switchOutput() {
    if (outputBusy) return;
    outputBusy = true;
    try {
      const r = await deck.audioOutputNext(window.deckOutputs?.() || []);
      if (!r?.ok) log('er', '  ses çıkışı: ' + (r?.error || 'hata'));
      await sendRaw({ cmd: 'out', ok: !!r?.ok, name: r?.ok ? r.name : r?.error || 'Ses çıkışı değişmedi' });
      runSys();
    } finally { outputBusy = false; }
  }
  window.onDeckSys = async m => {
    if (m.output != null) return switchOutput();
    sysPending = { ...(sysPending || {}), ...(m.vol != null ? { vol: m.vol } : {}), ...(m.mute != null ? { mute: m.mute } : {}), ...(m.micMute != null ? { micMute: m.micMute } : {}), ...(m.bright != null ? { bright: m.bright } : {}), ...(m.music != null ? { music: m.music } : {}) };
    if (sysBusy) return;
    sysBusy = true;
    try { while (sysPending) { const p = sysPending; sysPending = null; await deck.sysSet(p); } }
    finally { sysBusy = false; }
  };

  const runMedia = createPollRunner(pollMedia, mediaCadence), runSys = createPollRunner(pollSys, sysCadence);
  runMedia(); runSys();

  /* ---- per-app direct targets in the editor ---- */
  const _renderEditor = renderEditor;
  renderEditor = function () { _renderEditor.apply(this, arguments); try { addTargetBox(); } catch (e) { console.error(e); } };
  async function iconFromDataUrl(a, url) {
    if (!url) return;
    try { const r = await blobToIcon(await (await fetch(url)).blob()); a.iconData = r.data; a.color = r.color; } catch (e) {}
  }
  function syncFallbackFields(a) {
    const fields = document.getElementById('fallbackFields');
    fields?.replaceChildren(methodFields(a, () => { save(); drawScreen(); renderList(); renderCtlMap(); }));
    document.querySelectorAll('#launchAdvanced [data-method]').forEach(b => b.setAttribute('aria-pressed', String(b.dataset.method === a.launch.method)));
    const sum = document.getElementById('sumTxt'); if (sum) sum.textContent = launchSummary(a.launch);
  }
  function addTargetBox() {
    if (edit.kind !== 'app') return;
    const a = appById(edit.id), slot = document.getElementById('targetSlot'); if (!a || !slot) return;
    const special = a.launch.method === 'key' || (a.launch.method === 'taskbar' && !a.targets?.[OS === 'darwin' ? 'mac' : 'win'] && !a.launch.path && !a.launch.mac);
    if (special) {
      const note = el('p', { class: 'hint' }, 'Bu uygulama kısayol tuşuyla açılıyor; ayarı aşağıdaki Gelişmiş bölümünde.'); slot.append(note);
      if (a.launch.method === 'key') return;
    }
    a.targets ||= { win: a.launch.path || '', mac: a.launch.mac || '' };
    const k = OS === 'darwin' ? 'mac' : 'win';
    const initial = a.targets[k] || (OS === 'darwin' ? a.launch.method === 'run' && /^[a-z][a-z0-9+.-]+:/i.test(a.launch.value || '') ? a.launch.value : a.name : typeof a.launch.value === 'string' ? a.launch.value : '');
    const box = el('div', { class: 'srcbox', id: 'directBox' });
    const inp = el('input', { type: 'text', id: 'appTarget', 'aria-label': 'Ne açılsın', class: 'mono', value: initial, placeholder: OS === 'darwin' ? '/Applications/Spotify.app' : 'Program yolu veya adres', style: 'flex:1;min-width:120px', oninput: e => {
      const target = e.target.value.trim(); a.targets[k] = target; if (OS === 'win32') delete a.src;
      // A new typed path no longer belongs to the old shortcut's working directory.
      autoFallback(a, OS, target, null); save();
      syncFallbackFields(a);
    }, onchange: async () => {
      const target = a.targets[k]; if (OS !== 'win32' || !/\.(lnk|url)$/i.test(target)) return;
      try { const info = await deck.appInfo(target); if (a.targets[k] !== target) return; if (info.src) a.src = info.src; autoFallback(a, OS, target, info.src || null); save(); syncFallbackFields(a); }
      catch (_) {}
    } });
    const pick = el('button', { class: 'btn sm', onclick: async () => {
      pick.disabled = true;
      try {
        const list = await deck.pickApps(false), it = list?.[0]; if (!it) return;
        a.targets[k] = it.path; if (OS === 'win32') { if (it.src) a.src = it.src; else delete a.src; }
        autoFallback(a, OS, it.path, it.src || null);
        if (!a.iconData) await iconFromDataUrl(a, it.icon); changed(); toast('Seçildi: ' + it.name);
      } catch (e) { toast('Seçilemedi: ' + e.message); } finally { pick.disabled = false; }
    } }, 'Seç…');
    const test = el('button', { class: 'btn sm ghost', onclick: async () => {
      test.disabled = true;
      try { const r = await deck.launch({ app: a.id, name: a.name, method: a.launch.method, value: a.launch.value, path: a.targets.win, mac: a.targets.mac, bg: !!a.bg }); toast(r?.ok ? a.name + ' açıldı' : 'Açılamadı: ' + (r?.error || 'Bilinmeyen hata')); }
      catch (e) { toast('Denenemedi: ' + e.message); } finally { test.disabled = false; }
    } }, 'Dene');
    box.append(el('div', { class: 'field' }, el('span', {}, 'Ne açılsın'), el('div', { class: 'row' }, inp, pick, test)),
      el('p', { class: 'hint' }, OS === 'darwin' ? '.app ya da komut dosyası (.command, .sh, .py, .scpt) seç veya uygulama adı / adres yaz.' : '.exe, .lnk, .url ya da komut dosyası (.bat, .cmd, .ps1, .vbs) yolu veya adres yaz. Boşsa uygulama adı kullanılır.'),
      el('label', { class: 'sw' }, el('span', {}, 'Arka planda aç', el('small', {}, 'Şu an önde olan pencere önde kalır.')), el('input', { type: 'checkbox', id: 'appBg', checked: !!a.bg, onchange: e => { a.bg = e.target.checked; save(); } })));
    slot.append(box);
  }

  /* ---- macOS: pick .app bundles with the native dialog, or drop them on the list ---- */
  if (OS === 'darwin') {
    async function addMacApps(list) {
      let last = null, dup = 0;
      for (const it of list) {
        if (!it || !it.path) continue;
        if (cfg.apps.length >= MAX_APPS) { toast('En fazla ' + MAX_APPS + ' uygulama'); break; }
        if (cfg.apps.some(x => x.targets && x.targets.mac === it.path)) { dup++; continue; }
        const a = { id: uid(), name: it.name.slice(0, 24), icon: it.script ? 'terminal' : guessIcon(it.name), color: it.script ? '#334155' : '#64748B', inWheel: true, launch: { method: 'search', value: it.name }, targets: { win: '', mac: it.path } };
        await iconFromDataUrl(a, it.icon);
        cfg.apps.push(a); last = a;
      }
      save();
      if (last) { selectApp(last.id); toast(last.name + ' eklendi. Cihaza göndermek için “Cihaza yaz”.'); }
      else { renderAll(); if (dup) toast('Bu uygulama zaten listede'); }
    }
    const b = document.getElementById('btnBrowse');
    if (b) b.onclick = async () => {
      try { const list = await deck.pickApps(true); if (list && list.length) await addMacApps(list); }
      catch (e) { toast('Uygulama eklenemedi: ' + e.message); }
    };
    const _import = importFiles;
    importFiles = async function (files) {
      const arr = [...files], apps = [], rest = [];
      for (const f of arr) { const p = deck.pathForFile(f); if (/\.app\/?$/i.test(p) || /\.(command|sh|zsh|bash|py|scpt|applescript)$/i.test(p)) apps.push(p.replace(/\/$/, '')); else if (OS === 'darwin' && /\.(exe|lnk|url)$/i.test(f.name)) toast('macOS için .app seç'); else rest.push(f); }
      if (apps.length) await addMacApps(await Promise.all(apps.map(p => deck.appInfo(p))));
      if (rest.length) return _import(rest);
    };
    const hint = b && b.closest('div') && [...document.querySelectorAll('.hint, p')].find(x => /\.exe, kısayol/.test(x.textContent));
    if (hint) hint.textContent = 'Uygulamalar klasöründen uygulama ya da komut dosyası (.command, .sh, .py, .scpt…) seç veya Finder\'dan buraya sürükle. İkon ve ad kendiliğinden gelir.';
  }

  // Host style is applied only to the outgoing device config; the saved config stays stable.
  renderTplMenu(); renderEditor();
  deck.version().then(v => { const t = document.querySelector('.brand .sub'); if (t) t.textContent = 'Masaüstü v' + v; }).catch(() => {});
})();
