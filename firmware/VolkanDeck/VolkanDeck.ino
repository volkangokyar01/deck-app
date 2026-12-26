// Game Deck (formerly Volkan Deck) firmware — LilyGO T-Display-S3 app launcher
// Board: LilyGO T-Display-S3, USB Mode: USB-OTG (TinyUSB), USB CDC On Boot: Enabled
#include "Board.h"
#include "Store.h"
#include "Hid.h"
#include "Stats.h"
#include "WifiLink.h"
#include "Ui.h"
#include "Proto.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "driver/rtc_io.h"
#include "tusb.h"

static const uint32_t OFF_MAGIC = 0x56444F46;   // VDOF; survives software / watchdog resets too
RTC_NOINIT_ATTR uint32_t offMarker;

static void offSleep() {
  offMarker = OFF_MAGIC;
  Serial.enableReboot(false); tud_disconnect();   // CDCOnBoot starts USB in the core, before setup()
  if (bleStarted) { NimBLEDevice::deinit(true); bleStarted = false; }
  // Keep both display enables low, including during deep sleep (LCD power is RTC GPIO15).
  gpio_set_direction((gpio_num_t)PIN_LCD_BL, GPIO_MODE_OUTPUT);
  gpio_set_level((gpio_num_t)PIN_LCD_BL, 0);
  gpio_hold_dis((gpio_num_t)PIN_LCD_BL);
  gpio_hold_en((gpio_num_t)PIN_LCD_BL); gpio_deep_sleep_hold_en();
  rtc_gpio_hold_dis((gpio_num_t)PIN_LCD_POWER);
  rtc_gpio_init((gpio_num_t)PIN_LCD_POWER);
  rtc_gpio_set_level((gpio_num_t)PIN_LCD_POWER, 0);
  rtc_gpio_set_direction((gpio_num_t)PIN_LCD_POWER, RTC_GPIO_MODE_OUTPUT_ONLY);
  rtc_gpio_hold_en((gpio_num_t)PIN_LCD_POWER);

  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);   // no USB / BLE / timer wake; only BOOT low
  esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);
  rtc_gpio_hold_dis((gpio_num_t)PIN_KEY_PWR);
  rtc_gpio_init((gpio_num_t)PIN_KEY_PWR);
  rtc_gpio_set_direction((gpio_num_t)PIN_KEY_PWR, RTC_GPIO_MODE_INPUT_ONLY);
  rtc_gpio_pullup_en((gpio_num_t)PIN_KEY_PWR); rtc_gpio_pulldown_dis((gpio_num_t)PIN_KEY_PWR);
  // Require a continuous released interval, not just one HIGH sample followed by a delay.
  uint32_t releasedAt = 0; bool released = false;
  for (;;) {
    uint32_t now = millis();
    if (!rtc_gpio_get_level((gpio_num_t)PIN_KEY_PWR)) released = false;
    else if (!released) { released = true; releasedAt = now; }
    else if (now - releasedAt >= 80) break;
    delay(5);
  }
  esp_sleep_enable_ext0_wakeup((gpio_num_t)PIN_KEY_PWR, 0);
  esp_deep_sleep_start();
}

/* ---------- link name for status / protocol ---------- */
const char* linkName() {
  switch (activeLink()) { case L_USB: return "usb"; case L_BLE: return "ble"; default: return "none"; }
}

/* ---------- input ---------- */
volatile int32_t encSteps = 0;           // whole clicks, taken by handleInput()
volatile uint8_t encState = 0, encDet = 4;
volatile int8_t encAcc = 0;
static const int8_t ENC_TAB[16] = { 0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0 };
void IRAM_ATTR encISR() {
  uint8_t s = (digitalRead(PIN_ENC_CLK) << 1) | digitalRead(PIN_ENC_DT);
  encState = ((encState << 2) | s) & 0x0F;
  encAcc += ENC_TAB[encState];
  // Count only when the knob sits in a detent (both pins high; half-step knobs also rest at both low) and start
  // from zero there: a stray or missed edge can't build up and swallow the first click after a direction change.
  if (encDet <= 1 || s == 3 || (encDet == 2 && s == 0)) {
    int8_t a = encAcc, h = (encDet + 1) / 2;
    encSteps += a >= 0 ? (a + encDet - h) / encDet : -((-a + encDet - h) / encDet);
    encAcc = 0;
  }
}

struct Btn {
  uint8_t pin; bool down = false, raw = false, longFired = false; uint32_t tChange = 0, tDown = 0;
  explicit Btn(uint8_t p) : pin(p) {}
  // returns 1 short (on release), 2 long (fires once while held), 3 released after long, 0 nothing
  int poll(uint32_t longMs) {
    bool r = digitalRead(pin) == LOW; uint32_t now = millis();
    if (r != raw) { raw = r; tChange = now; }
    if (now - tChange < 25) return 0;
    if (r && !down) { down = true; tDown = now; longFired = false; return 0; }
    if (r && down && !longFired && longMs && now - tDown >= longMs) { longFired = true; return 2; }
    if (!r && down) { down = false; return longFired ? 3 : 1; }
    return 0;
  }
};
Btn bEnc(PIN_ENC_SW), bA(PIN_BTN_A), bB(PIN_BTN_B), bPwr(PIN_KEY_PWR), bRst(PIN_KEY_RST);

/* ---------- power / screen ---------- */
uint32_t lastActivity = 0;
bool screenOff = false, dimmed = false;
bool dirty = true;

// Restore the CPU before processing inputs or heavy transfers; no sleep / USB reset.
static void ecoSuspend() {
  if (!ecoActive) return;
#if VOLKAN_ECO_CPU
  if (!setCpuFrequencyMhz(240)) return;
#endif
  ecoActive = false; dirty = true;
}
static void ecoExit() { ecoSuspend(); lastActivity = millis(); }
static void ecoEnter() {
#if VOLKAN_ECO_CPU
  if (!setCpuFrequencyMhz(80)) return;
#endif
  ecoActive = true;
}
int curBright = -1;

static void setBright(int pct) {
  if (pct == curBright) return;
  curBright = pct; lcd.setBrightness(pct <= 0 ? 0 : map(pct, 1, 100, 8, 255));
}

// Wakes a dimmed / switched-off screen. 1.13.7: the input is never swallowed any more, the knob or key
// acts at once (the first press used to only wake the screen). Returns false so callers keep their shape.
static bool wakeUp() {
  ecoExit();
  screenOff = false; dimmed = false; setBright(S.brightness);
  return false;
}

// Battery level. On battery the cell voltage is read through a Li-Po discharge curve. On cable the charger
// lifts the measured voltage (charge current x internal resistance, then 4.2 V hold), so the voltage alone
// would say ~100%. There the level starts from the last battery reading and grows at the charge rate,
// kept between what the measured voltage allows (upper) and its IR-corrected value (lower, CC phase only).
RTC_NOINIT_ATTR static uint32_t socMagic;
RTC_NOINIT_ATTR static float socKept;          // survives software resets (update, crash) while on cable
static const uint32_t SOC_MAGIC = 0x56445343;  // VDSC

static float ocvPct(float v) {
  static const float T[][2] = { {3.30f, 0}, {3.50f, 3}, {3.60f, 8}, {3.68f, 15}, {3.73f, 25}, {3.77f, 35},
    {3.80f, 45}, {3.84f, 55}, {3.88f, 63}, {3.93f, 72}, {3.98f, 80}, {4.04f, 88}, {4.10f, 95}, {4.16f, 100} };
  const int n = sizeof(T) / sizeof(T[0]);
  if (v <= T[0][0]) return 0;
  for (int i = 1; i < n; i++)
    if (v < T[i][0]) return T[i - 1][1] + (v - T[i - 1][0]) / (T[i][0] - T[i - 1][0]) * (T[i][1] - T[i - 1][1]);
  return 100;
}

static void readBattery() {
  static float v = 0, soc = -1;
  static uint32_t tLast = 0, tPlug = 0, tUnplug = 0;
  static bool wasExt = false;
  uint32_t now = millis();
  static float vf = 0;               // fast average: sees the step when a charger starts or stops
  static bool charger = false;       // charger-only cable, found from that step
  static bool wasSusp = false;
  float raw = analogReadMilliVolts(PIN_BAT) * 2 / 1000.0f;
  float vfPrev = vf;
  v = v == 0 ? raw : v * 0.9f + raw * 0.1f;
  vf = vf == 0 ? raw : vf * 0.5f + raw * 0.5f;
  float dt = tLast ? (now - tLast) / 1000.0f : 0; tLast = now;
  // The board has no VBUS sense: pulling the cable from a computer only gives a USB "suspend", the
  // "mounted" flag stays set. So a suspended host does not count as cable, and the voltage step
  // (charge current x cell resistance) marks a charger being plugged in or pulled out.
  bool hostUsb = usbMounted && !usbSuspended;
  if (vfPrev == 0 && vf > 4.25f) charger = true;   // booted on a charger: cell above a resting Li-Po
  if (vfPrev > 0 && vf - v > BAT_STEP_V) charger = true;    // fast average jumped above the slow one
  if (vfPrev > 0 && v - vf > BAT_STEP_V) charger = false;
  if (usbSuspended && !wasSusp) charger = false;    // cable pulled from the computer
  wasSusp = usbSuspended;
  extPower = hostUsb || charger;
  if (soc < 0) {   // first reading after boot
    if (socMagic == SOC_MAGIC && socKept >= 0 && socKept <= 100) soc = socKept;
    else soc = extPower ? ocvPct(v - BAT_IR_V) : ocvPct(v);
  }
  if (extPower) {
    if (!wasExt) tPlug = now;
    float rate = BAT_CHARGE_MA * 100.0f / BAT_MAH / 3600.0f;          // %/s in the constant-current phase
    if (soc > 80) rate *= max(0.15f, (100 - soc) / 20.0f);           // tapering constant-voltage phase
    soc += rate * dt;
    float hi = v < 4.12f ? ocvPct(v) : 100;                            // terminal voltage >= rest voltage
    float lo = v < 4.12f && now - tPlug > 60000 ? ocvPct(v - BAT_IR_V) : 0;
    soc = constrain(soc, lo, hi);
    if (soc > 99.5f) soc = 100;
  } else {
    if (wasExt) tUnplug = now;
    float s = ocvPct(v);
    // after unplugging the cell relaxes for a few minutes: only let the level fall, slowly
    if (now - tUnplug < 180000 && tUnplug) { if (s < soc) soc = max(s, soc - 0.05f * dt); }
    else if (s < soc) soc = max(s, soc - 0.2f * dt);                    // follow drops, smooth load dips
    else if (s > soc + 8) soc = s;                                       // re-sync (e.g. other battery)
  }
  wasExt = extPower;
  socKept = soc; socMagic = SOC_MAGIC;
  batPct = (uint8_t)constrain((int)(soc + 0.5f), 0, 100);
  charging = extPower && batPct < 100;
}

static void goSleep() {
  offMarker = OFF_MAGIC;
  spr.fillSprite(SC_BG);
  text("Kapanıyor", 160, 85, FB18, SC_SUB, textdatum_t::middle_center);
  spr.pushSprite(0, 0); delay(600);
  setBright(0);
  lcd.sleep();
  ledcDetach(PIN_LCD_BL);
  offSleep();
}

/* ---------- navigation & actions ---------- */

static void selectIndex(int i) {
  int n = items.size(); if (!n) return;
  if (S.wrap) i = (i % n + n) % n; else i = constrain(i, 0, n - 1);
  if (i != sel || subPage) { sel = i; adjust = 0; subPage = 0; connEdit = false; panelOn = 0; dirty = true; evtSelect(); }
}
static Item* curItem() { return items.empty() ? nullptr : &items[sel]; }
static uint8_t curKind() { return shownKind(); }
// Medya / Ses ve parlaklık / Bağlantılar: its place in the list, or over the current item when it is not in the list
static void openPage(uint8_t k) {
  bool was = panelOn; panelOn = 0; adjust = 0; connEdit = false; dirty = true;
  for (int i = 0; i < (int)items.size(); i++) if (items[i].kind == k) {
    if (i != sel || subPage) selectIndex(i); else if (was) evtSelect();
    return;
  }
  if (subPage != k || was) { subPage = k; evtSelect(); }
}
// A / B: an app, or a page
static void doLaunch(App* a);
static void toggleMic(); static void toggleMute();
// 1.17.0: turn the computers on — USB remote wakeup (sleeping computer on the cable) and Wake-on-LAN over Wi-Fi
static void wakeComputers() {
  bool usb = usbWake();
  int n = wolSend();
  if (n > 0) toast(n == 1 ? String("Açılış sinyali: ") + wolT[0].name : String("Açılış sinyali ") + n + " bilgisayara", 2500);
  else if (usb) toast("Bilgisayar uyandırıldı (USB)");
  else if (n == -2) toast("Kayıtlı bilgisayar yok: Game Deck'i bilgisayarda bir kez aç", 3000);
  else toast("Wi-Fi bağlı değil: Cihaz ayarları → Wi-Fi", 3000);
}
static void goHome();
static void restartNow();
static void screenToggle();
// 1.20.0: volume, brightness and the player in one place, from any screen; closes by itself after 6 s
static uint32_t panelOpenedAt = 0;
static void panelOpen() { panelOn = 1; panelAt = panelOpenedAt = millis(); hudKind = HUD_NONE; dirty = true; evtSelect(); }
static void panelClose() { if (panelOn) { panelOn = 0; dirty = true; evtSelect(); } }
static void mediaAction(const char* act, uint16_t key);
static void cyclePlayer();
// 1.20.0: a shortcut of the computer itself; {Windows, macOS} modifiers (1 Ctrl, 2 Shift, 4 Alt, 8 Win / Cmd) and key
static void hostKey(uint8_t wm, uint8_t wk, uint8_t mm, uint8_t mk, const char* done) {
  if (activeLink() == L_NONE) { toast("Bilgisayara bağlı değil"); return; }
  if (S.hostMac && !mk) { toast("macOS'te yok"); return; }
  if (S.hostMac) tap(mm, mk); else tap(wm, wk);
  if (done) toast(done);
}
static void nextHost() {
  auto H = btHosts();
  if (H.size() < 2) { toast("Tek bilgisayar kayıtlı: Bağlantılar → Yeni cihaz", 3000); return; }
  int i = -1; for (int k = 0; k < (int)H.size(); k++) if (bt.hasSel && !memcmp(H[k].a, bt.sel, 6)) i = k;
  auto& h = H[(i + 1) % H.size()]; btSelect(h.a); toast(btName(h.a) + " seçildi");
}
static void gameToggle() {
  bool on = !gameOn(); gameForce = on == gameAuto() ? -1 : on;
  toast(String(on ? "Oyun modu açık" : "Oyun modu kapalı") + (gameForce >= 0 ? " · elle" : " · otomatik"));
}
static void quickAct(const String& id) {
  if (uint8_t t = quickToggle(id)) {                // 1.14.0: microphone / sound (headphones) on A / B
    if (t == QA_WAKE) { wakeComputers(); dirty = true; return; }
    if (t == QA_SCREEN) { screenToggle(); return; }
    if (t == QA_HOME) { goHome(); return; }
    if (t == QA_QUICK) { if (panelOn) panelClose(); else panelOpen(); return; }
    if (t == QA_OFF) { ecoExit(); goSleep(); return; }
    if (t == QA_RESTART) { restartNow(); return; }
    if (t >= QA_PLAY) {
      switch (t) {
        case QA_PLAY: mediaAction("play_pause", CC_PLAY); break;
        case QA_NEXT: case QA_PREV: mediaAction(t == QA_NEXT ? "next" : "prev", t == QA_NEXT ? CC_NEXT : CC_PREV); if (curKind() != K_MEDIA) hudShow(t == QA_NEXT ? HUD_NEXT : HUD_PREV); break;
        case QA_PLAYER: cyclePlayer(); break;
        case QA_GAME: gameToggle(); break;
        case QA_HOST: nextHost(); break;
        case QA_LOCK: hostKey(8, 0x0F, 1 | 8, 0x14, nullptr); break;                  // Win+L · Ctrl+Cmd+Q
        case QA_SHOT: hostKey(8, 0x46, 2 | 8, 0x20, "Ekran görüntüsü alındı"); break;  // Win+PrtSc · Shift+Cmd+3
        case QA_CLIP: hostKey(8 | 4, 0x0A, 0, 0, "Son an kaydı istendi"); break;       // Win+Alt+G (Game Bar)
        case QA_DESK: hostKey(8, 0x07, 0, 0x44, nullptr); break;                       // Win+D · F11
        case QA_OUT:                                                                  // 1.21.0: next sound output, by the desktop app
          if (S.hostMac) toast("macOS'te yok"); else if (!companionOn()) toast("Masaüstü uygulaması gerekli"); else evtSys("output", 1);
          break;
      }
      dirty = true; return;
    }
    if (t == QA_MIC) { toggleMic(); if (sysLive() && sysSt.mic >= 0) hudShow(HUD_MIC); }
    else { toggleMute(); toast(sysLive() && sysSt.vol >= 0 ? (sysSt.mute ? "Ses kapalı" : "Ses açık") : String("Sessiz tuşu gönderildi")); }
    dirty = true; return;
  }
  uint8_t pg = quickPage(id);
  if (!pg) { doLaunch(appById(id)); return; }
  openPage(pg);
}
static void screenToggle() {
  ecoExit();
  if (screenOff || dimmed) wakeUp();
  else { screenOff = true; setBright(0); }
}
static void goHome() {
  wakeUp(); adjust = 0; connEdit = false; panelClose();
  selectIndex(homeIndex());
  dirty = true;
}
static void restartNow() {
  ecoExit(); setBright(S.brightness);
  spr.fillSprite(SC_BG); text("Yeniden başlatılıyor", 160, 85, FB18, SC_SUB, textdatum_t::middle_center); spr.pushSprite(0, 0);
  delay(300); ESP.restart();
}
// 1.18.0: a key runs its list in order; turning the device off or restarting it comes last
static void runKey(uint8_t k) {
  bool off = false, restart = false;
  for (int i = 0; i < S.keyN[k]; i++) {
    const String& id = S.keys[k][i];
    if (id == "__off") off = true;
    else if (id == "__restart") restart = true;
    else quickAct(id);
  }
  if (off) { ecoExit(); goSleep(); }
  if (restart) restartNow();
}
static bool keyHas(uint8_t k, const char* id) { for (int i = 0; i < S.keyN[k]; i++) if (S.keys[k][i] == id) return true; return false; }
// Power key turned the device on: its "açılınca" list runs once. "Bilgisayarı aç" waits for the Wi-Fi connection.
static uint32_t bootWakeAt = 0;
static void runBootKey() {
  for (int i = 0; i < S.keyN[KEY_PWRON]; i++) {
    const String& id = S.keys[KEY_PWRON][i];
    if (id == "__wake") { if (wifiWanted()) { bootWakeAt = millis() | 1; toast("Wi-Fi bekleniyor: bilgisayar açılacak", 4000); } else wakeComputers(); }
    else if (id != "__off" && id != "__restart") quickAct(id);
  }
}
static void bootWakeLoop() {
  if (!bootWakeAt) return;
  if (wifiConnected()) { bootWakeAt = 0; wakeComputers(); dirty = true; }
  else if (millis() - bootWakeAt > 30000) { bootWakeAt = 0; toast("Wi-Fi bağlanamadı: bilgisayar açılamadı", 3000); dirty = true; }
}
/* ---------- media & system pages ---------- */
bool volPending = false, brightPending = false, musicPending = false;

static void mediaAction(const char* act, uint16_t key) {
  mediaFlashAct = act; mediaFlashAt = millis(); dirty = true;
  bool launchPlay = !strcmp(act, "play_pause") && companionOn() && companionMediaLaunch &&
                    (!mediaLive() || !media.player.length()) && (mediaTarget != "auto" || S.mediaLaunch != "none");
  if ((mediaLive() && media.appCtl) || launchPlay) {           // the desktop app talks to Spotify / Music / the browser directly
    evtMedia(act);
    if (!strcmp(act, "play_pause")) media.playing = !media.playing;
    return;
  }
  if (!consumerTap(key)) toast("Bilgisayara bağlı değil");   // media keys: whatever is playing on the computer
}

static void cyclePlayer() {
  static const char* order[4] = { "auto", "spotify", "music", "ytmusic" };
  int i = 0; for (int k = 0; k < 4; k++) if (mediaTarget == order[k]) i = k;
  mediaTarget = order[(i + 1) % 4];
  evtMedia("select");
  media.stamp = 0;                             // wait for the new player's info
  toast(mediaTarget == "auto" ? String("Oynatıcı: otomatik") : String(PLAYER_NAMES[i % 3]));
  dirty = true;
}

// 1.20.0: fast turning moves further (time per click: under 45 ms twice, under 22 ms three times as far)
static int levelBoost(int steps) {
  static uint32_t at = 0; static bool up = false;
  uint32_t now = millis(), per = (now - at) / max(1, abs(steps)); bool same = up == (steps > 0);
  at = now; up = steps > 0;
  return !same ? 1 : per < 22 ? 3 : per < 45 ? 2 : 1;
}
static void levelStep(bool vol, int steps) {
  int& v = vol ? sysSt.vol : sysSt.bright;
  if (sysLive() && v >= 0) {
    v = constrain(v + steps * (vol ? 2 : 5) * levelBoost(steps), 0, 100);
    sysLocalAt = millis();
    (vol ? volPending : brightPending) = true;
  } else {                                     // no desktop app (or value unknown): send keys
    for (int i = 0; i < abs(steps); i++) consumerTap(vol ? (steps > 0 ? CC_VOL_UP : CC_VOL_DOWN) : (steps > 0 ? CC_BRIGHT_UP : CC_BRIGHT_DOWN));
    keyFlash = steps > 0 ? 1 : -1; keyFlashWhat = vol ? 1 : 2; keyFlashAt = millis();
  }
  adjustAt = millis(); dirty = true;
}

// 1.21.0: the player's own volume (Spotify in the Windows volume mixer); the game and the voice chat keep theirs
static void musicStep(int steps) {
  if (sysLive() && sysSt.music >= 0) {
    sysSt.music = constrain(sysSt.music + steps * 2 * levelBoost(steps), 0, 100);
    sysLocalAt = millis(); musicPending = true; hudShow(HUD_MUSIC);
  } else toast(!sysLive() ? String("Masaüstü uygulaması gerekli") : (sysSt.musicName.length() ? sysSt.musicName : String("Müzik")) + " kapalı");
  dirty = true;
}

static void toggleMic() {      // microphone mute needs the desktop app (no standard keyboard key for it)
  if (sysLive() && sysSt.mic >= 0) { sysSt.mic = sysSt.mic ? 0 : 1; sysLocalAt = millis(); evtSys("micMute", sysSt.mic); }
  else toast(companionOn() ? "Mikrofon bulunamadı" : "Mikrofon için masaüstü uygulaması gerekli");
  dirty = true;
}
static void toggleMute() {
  if (sysLive() && sysSt.vol >= 0) { sysSt.mute = !sysSt.mute; sysLocalAt = millis(); evtSys("mute", sysSt.mute); }
  else consumerTap(CC_MUTE);
  dirty = true;
}

static String musicPlayerForApp(const App& a) {
  String text = a.name + " " + a.launch.value + " " + a.launch.path + " " + a.launch.mac;
  text.replace("Ü", "ü"); text.replace("İ", "i"); text.toLowerCase();
  if (text.indexOf("spotify") >= 0) return "spotify";
  if (text.indexOf("youtube music") >= 0 || text.indexOf("music.youtube.com") >= 0) return "ytmusic";
  if (text.indexOf("apple music") >= 0 || text.indexOf("music.app") >= 0 || text.indexOf("müzik") >= 0 || text.indexOf("muzik") >= 0 || text.indexOf("itunes") >= 0) return "music";
  return "";
}

// 1.20.0: hold a key and turn, on every screen; each key has its own turn action (A volume, B brightness, knob song by
// default). The held key then does nothing on release (longFired). False: no key held or nothing assigned.
static bool chordTurn(int steps) {
  Btn* b = bEnc.down ? &bEnc : bA.down ? &bA : bB.down ? &bB : nullptr;
  if (!b) return false;
  uint8_t row = b == &bEnc ? KEY_KNOB_TURN : b == &bA ? KEY_A_TURN : KEY_B_TURN;
  if (!S.keyN[row]) return false;
  uint32_t now = millis();
  if (b == &bEnc && !b->longFired && now - b->tDown < 120) return true;   // the knob moved a little while being pressed
  b->longFired = true;
  const String& id = S.keys[row][0]; uint8_t k = curKind();
  if (id == "__ttrack") {
    static uint32_t skipAt = 0;
    if (now - skipAt < 350) return true;                                  // one song per flick
    skipAt = now;
    mediaAction(steps > 0 ? "next" : "prev", steps > 0 ? CC_NEXT : CC_PREV);
    if (panelOn) panelAt = now; else if (k != K_MEDIA) hudShow(steps > 0 ? HUD_NEXT : HUD_PREV);
    return true;
  }
  if (id == "__tdeck") {                                                  // the deck's own light, until it restarts
    S.brightness = constrain(S.brightness + steps * 5, 5, 100); setBright(S.brightness); hudShow(HUD_DECK); dirty = true;
    return true;
  }
  if (id == "__tseek" || id == "__tscroll" || id == "__tzoom") {
    bool up = steps > 0;
    if (activeLink() == L_NONE) { toast("Bilgisayara bağlı değil"); dirty = true; return true; }
    for (int i = 0; i < min(abs(steps), 4); i++) {
      if (id == "__tseek") tap(0, up ? 0x4F : 0x50);                      // right / left arrow
      else if (id == "__tscroll") tap(0, up ? 0x4E : 0x4B);               // Page Down / Up
      else tap(S.hostMac ? 8 : 1, up ? 0x57 : 0x56);                      // Ctrl / Cmd with keypad + / -
    }
    return true;
  }
  if (id == "__tmusic") { musicStep(steps); return true; }
  bool vol = id == "__tvol";
  if (panelOn) { panelOn = vol ? 1 : 2; panelAt = now; }
  else if (k == K_SYS) { if (adjust) adjust = vol ? 1 : 2; }
  else hudShow(vol ? HUD_VOL : HUD_BRIGHT);
  levelStep(vol, steps);
  return true;
}

static void doLaunch(App* a) {
  if (!a) return;
  const Launch& L = a->launch;
  bool direct = L.method == M_RUN || L.method == M_SEARCH || ((L.method == M_TASKBAR) && (L.path.length() || L.mac.length()));
  // apps are opened only by the desktop app (system call); no Win+R / Start / Spotlight typing unless enabled
  if (direct && !companionOn() && !S.kbFallback) { toast("Game Deck uygulaması açık değil"); dirty = true; return; }
  if (activeLink() == L_NONE && !companionOn()) { toast("Bilgisayara bağlı değil"); dirty = true; return; }
  bool onApp = !items.empty() && !subPage && items[sel].kind == K_APP && items[sel].app == a;
  bool ok = true, sent = companionOn() && direct;
  if (sent) evtLaunch(a);                                       // desktop app opens it directly; 1.20.0: before the ring, not after it
  if (!onApp) { toast(a->name + " açılıyor"); render(linkName()); }
  else for (int i = sent ? 0 : 4; i <= (sent ? 6 : 4); i++) { launchP = i / 6.0f; render(linkName()); delay(12); }
  if (!sent) ok = runLaunch(a->launch, a->name);
  launchP = -1;
  if (!ok) toast("Bilgisayara bağlı değil");
  else if (S.mediaOn) {
    String player = musicPlayerForApp(*a);
    if (player.length()) {
      mediaTarget = player;                    // session pin, never change S.mediaPlayer / saved config
      media.stamp = 0; evtMedia("select");
      openPage(K_MEDIA);
    }
  }
  dirty = true;
}

/* ---------- Bağlantılar page ---------- */
static void connAct() {
  auto rows = connRows();
  if (connCur < 0 || connCur >= (int)rows.size()) return;
  const ConnRow& r = rows[connCur];
  if (r.type != CR_FORGET) connConfirmAt = 0;
  switch (r.type) {
    case CR_ALL: btSelectAll(); toast("Eşleşmiş bütün bilgisayarlar bağlanabilir"); connEdit = false; break;
    case CR_HOST: btSelect(r.a); toast(btName(r.a) + " seçildi"); connEdit = false; break;
    case CR_PAIR: btPairStart(); connEdit = false; break;
    case CR_FORGET:
      if (connConfirmAt && millis() - connConfirmAt < 4000) {
        connConfirmAt = 0; connCur = 0; connEdit = false;
        toast("Siliniyor…"); render(linkName());
        toast(bleForget() ? "Eşleşmeler silindi · bilgisayarlarda da kaldır" : "Silinemedi: cihazı yeniden başlatıp dene", 3500);
      }
      else connConfirmAt = max<uint32_t>(1, millis());   // never ahead of now (see keyPoll)
      break;
  }
  dirty = true;
}
static void connPress() {
  if (!bleStarted) { toast("Bluetooth kapalı: uygulamada Bağlantı → Otomatik"); dirty = true; return; }
  if (bt.off) { toast("A: Bluetooth'u aç"); dirty = true; return; }
  if (btPairing()) { btPairStop(); toast("Eşleştirme iptal"); dirty = true; return; }
  if (!connEdit) { auto rows = connRows(); connEdit = true; connCur = connActiveRow(rows); connConfirmAt = 0; connAt = millis(); dirty = true; return; }
  connAt = millis(); connAct();
}
// Bluetooth events from the NimBLE task: toasts, pairing end, names
static void connPoll() {
  uint32_t now = millis();
  if (bt.pairUntil && !btPairing()) { btPairStop(); toast("Eşleştirme süresi doldu"); dirty = true; }
  if (connEdit && now - connAt > 20000) { connEdit = false; connConfirmAt = 0; dirty = true; }
  if (panelOn && now - panelAt > 6000) panelClose();                  // 1.20.0: quick panel closes by itself
  uint8_t e = bt.evt;
  if (e) {
    bt.evt = BTE_NONE;
    uint8_t a[6]; memcpy(a, bt.evtAddr, 6);
    static uint32_t rejAt = 0;
    switch (e) {
      case BTE_PAIRED:
        btPairStop();
        if (bt.hasSel) btSelect(a);          // "only this computer" moves to the new one
        toast("Eşleşti: " + btName(a), 3000); break;
      case BTE_PAIR_FAIL: toast(btPairing() ? "Eşleşme başarısız, tekrar dene" : "Eşleştirme kapalı: Bağlantılar → Yeni cihaz", 3500); break;
      case BTE_UNPAIRED: toast("Eşleştirme kapalı: Bağlantılar → Yeni cihaz", 3500); break;
      case BTE_REJECT: if (now - rejAt > 30000) { rejAt = now; toast(btName(a) + " seçili değil"); } break;
      case BTE_CONN: toast(btName(a) + " bağlandı"); break;
      default: break;
    }
    if (curKind() == K_CONN || e != BTE_DISC) dirty = true;
  }
  // the computer in use changed: say where the keys go now, refresh the new one
  static uint16_t lastAct = BLE_HS_CONN_HANDLE_NONE;
  uint16_t act = activeHostConn();
  if (act != lastAct) {
    bool had = lastAct != BLE_HS_CONN_HANDLE_NONE;
    lastAct = act;
    if (act != BLE_HS_CONN_HANDLE_NONE) {
      if (had) toast("Aktif: " + hostName(act), 1500);
      media.stamp = 0; sysSt.stamp = 0;          // the screen waits for the new computer's data
      evtStatus(); evtSelect(); if (companionOn()) evtMedia("select");
    }
    dirty = true;
  }
  static uint32_t tName = 0;
  if (now - tName > 3000) { tName = now; btLearnNames(); }
  static uint32_t tPair = 0;
  if (btPairing() && curKind() == K_CONN && now - tPair > 1000) { tPair = now; dirty = true; }   // countdown
}

static void onPress() {
  ecoExit();
  if (items.empty()) return;
  Item& it = items[sel];
  switch (curKind()) {
    case K_HOME: runKey(KEY_KNOB); break;                     // 1.18.0: list of actions (was one app)
    case K_MEDIA: mediaAction("play_pause", CC_PLAY); break;
    case K_SYS: adjust = adjust == 2 ? 0 : adjust + 1; adjustAt = millis(); dirty = true; break;   // volume → brightness → done (1.20.0)
    case K_WIDGETS: break;
    case K_CONN: connPress(); break;
    default: doLaunch(it.app);
  }
}

// A and B (1.20.0): what is assigned to them works on every screen, 1.20.3 also in the quick panel. Left to the page: A on
// Bağlantılar (Bluetooth on / off) and keys with nothing assigned. A press waits for a second one only when the key has a
// double-press list; a hold list runs at 0.6 s, or on release when the key also has a hold-and-turn action.
static void keySingle(bool isA) {
  uint8_t k = curKind(), row = isA ? KEY_A : KEY_B;
  if (panelOn && !S.keyN[row]) { if (isA) mediaAction("play_pause", CC_PLAY); else mediaAction("next", CC_NEXT); }
  else if (!panelOn && isA && k == K_CONN && bleStarted) { btSetOff(!bt.off); connEdit = false; toast(bt.off ? "Bluetooth kapandı" : "Bluetooth açıldı"); dirty = true; }
  else if (S.keyN[row]) runKey(row);
  else if (k == K_MEDIA) { if (isA) mediaAction("prev", CC_PREV); else mediaAction("next", CC_NEXT); }
  else if (k == K_SYS) { if (isA) toggleMute(); else toggleMic(); if (adjust) adjustAt = millis(); }
}
static const uint32_t DBL_MS = 500;              // second (or third) press within this time; 280 until 1.21.1
static void keyPoll(bool isA) {
  Btn& b = isA ? bA : bB;
  static uint32_t pend[2] = { 0, 0 }; uint32_t& p = pend[isA ? 0 : 1];
  uint32_t now = millis();
  uint8_t hold = isA ? KEY_A_HOLD : KEY_B_HOLD, dbl = isA ? KEY_A_DBL : KEY_B_DBL;
  bool mute = isA && !S.keyN[hold] && (panelOn || curKind() == K_MEDIA), held = mute || S.keyN[hold];
  bool late = held && S.keyN[isA ? KEY_A_TURN : KEY_B_TURN];
  int e = b.poll(held && !late ? 600 : 0);
  if (panelOn && (e || p)) panelAt = now;
  if (e == 1 && late && now - b.tDown >= 600) e = 2;
  if (e == 2) {
    p = 0; wakeUp(); evtInput(isA ? "a_hold" : "b_hold");
    if (mute) { toggleMute(); dirty = true; } else runKey(hold);
  } else if (e == 1) {
    wakeUp();
    if (p) { p = 0; evtInput(isA ? "a_dbl" : "b_dbl"); runKey(dbl); return; }
    evtInput(isA ? "a" : "b");
    if (S.keyN[dbl]) p = now ? now : 1; else keySingle(isA);   // not now | 1: one ms ahead wraps the unsigned wait below
  }
  if (p && now - p >= DBL_MS && !b.raw) { p = 0; keySingle(isA); }
}

static void handleInput() {
  // encoder
  static uint32_t pressPendingAt = 0;            // a press that may still become a double press
  // 1.20.2: three presses in a row (default: game mode) on home, apps, Kartlar and Medya. The quick panel opens at the
  // second press as before and closes again at the third; only Medya's player change waits for a possible third press.
  static uint32_t taps = 0, tapAt = 0, playerPendingAt = 0;
  int steps; noInterrupts(); steps = encSteps; encSteps = 0; interrupts();
  if (steps) {
    taps = 0;
    if (playerPendingAt) { playerPendingAt = 0; cyclePlayer(); }
    if (!wakeUp()) {
      if (S.encRev) steps = -steps;
      if (chordTurn(steps)) {}
      else if (panelOn) { levelStep(panelOn == 1, steps); panelAt = millis(); }
      else {
        if (pressPendingAt) { pressPendingAt = 0; onPress(); }      // press, then turn: the press belongs to the item before the turn
        uint8_t k = curKind();
        // 1.20.0: turning goes on to the next screen everywhere; only after a press it works inside the page
        if (k == K_SYS && adjust) levelStep(adjust == 1, steps);
        else if (k == K_CONN && connEdit) {
          int n = connRows().size();
          connCur = constrain(connCur + steps, 0, n - 1); connAt = millis(); connConfirmAt = 0; dirty = true;
        }
        else { int i = sel; for (int s = 0; s < abs(steps); s++) i = wheelStep(i, steps > 0 ? 1 : -1); selectIndex(i); }
      }
      evtInput(steps > 0 ? "cw" : "ccw");
    }
  }
  // double press: on Medya the next player (only when the desktop app can target one), on home / apps / Kartlar the
  // knobDbl list (1.20.0, default: quick panel). Without a single-press job the first press already does it.
  uint32_t now = millis();
  int e = bEnc.poll(700);
  if (e == 1) {
    if (!wakeUp()) {
      evtInput("press");
      uint8_t k = curKind();
      bool plain = k == K_HOME || k == K_APP || k == K_WIDGETS;
      bool dbl = k == K_MEDIA ? companionOn() : plain && S.keyN[KEY_KNOB_DBL];
      bool more = taps && now - tapAt < DBL_MS;
      if (more) taps++; else taps = S.keyN[KEY_KNOB_TPL] && !panelOn && (plain || k == K_MEDIA) ? 1 : 0;
      tapAt = now;
      if (taps == 3) { taps = 0; pressPendingAt = playerPendingAt = 0; panelClose(); runKey(KEY_KNOB_TPL); }
      else if (panelOn) { if (now - panelOpenedAt > DBL_MS) { panelOn = panelOn == 1 ? 2 : 1; panelAt = now; dirty = true; } }   // not the 2nd click of a double press
      else if (dbl && plain && (k == K_WIDGETS || (k == K_HOME && !S.keyN[KEY_KNOB]))) runKey(KEY_KNOB_DBL);
      else if (dbl && pressPendingAt && now - pressPendingAt < DBL_MS) { pressPendingAt = 0; if (k != K_MEDIA) runKey(KEY_KNOB_DBL); else if (taps) playerPendingAt = now ? now : 1; else cyclePlayer(); }
      else if (dbl) pressPendingAt = now ? now : 1;
      else onPress();
    }
  } else if (e == 2 && panelOn) { wakeUp(); panelClose(); }        // hold: close the quick panel, stay on the page under it
  else if (e == 2 && curKind() == K_HOME && S.keyN[KEY_KNOB_HOLD]) {   // 1.18.1: own long-press list on home
    wakeUp(); pressPendingAt = 0; runKey(KEY_KNOB_HOLD);
  } else if (e == 2) {
    // hold the knob: home, from every screen (1.10.0); open modes (volume, cursor) close on the way
    wakeUp(); pressPendingAt = 0;
    adjust = 0; connEdit = false; connConfirmAt = 0;
    selectIndex(homeIndex());
    dirty = true;
  }
  if (pressPendingAt && now - pressPendingAt >= DBL_MS) { pressPendingAt = 0; onPress(); }
  if (playerPendingAt && now - playerPendingAt >= DBL_MS) { playerPendingAt = 0; cyclePlayer(); }

  keyPoll(true); keyPoll(false);

  // 1.18.0: power and reset run their own lists on a short press; the 2 s holds stay fixed (off / restart)
  int p = bPwr.poll(2000);
  if (p == 1) {
    ecoExit();
    if (!keyHas(KEY_PWR, "__screen")) wakeUp();   // a key press always brings the screen back
    runKey(KEY_PWR);
  } else if (p == 2) {                            // 1.18.1: own long-press list (default: turn off)
    ecoExit();
    if (!keyHas(KEY_PWR_HOLD, "__screen")) wakeUp();
    runKey(KEY_PWR_HOLD);
  }
  // safety: 6 s on the power key always turns the device off, 6 s on reset always restarts, whatever the lists say
  if (bPwr.down && now - bPwr.tDown >= 6000) { ecoExit(); goSleep(); }

  int r = bRst.poll(2000);
  if (r == 1) { ecoExit(); wakeUp(); runKey(KEY_RST); }
  else if (r == 2) { ecoExit(); wakeUp(); runKey(KEY_RST_HOLD); }
  if (bRst.down && now - bRst.tDown >= 6000) restartNow();
}

static void applySideEffects() {
  applyTheme(effectiveLight());
  buildItems(); adjust = 0; panelOn = 0; hudKind = HUD_NONE; encDet = S.encDetent;
  mediaTarget = S.mediaPlayer;
  if (companionOn()) evtMedia("select");       // keep the desktop app on the same player
  if (sel >= (int)items.size()) sel = homeIndex();
  lcd.setRotation(S.flip ? 3 : 1);
  if (!screenOff && !dimmed) { curBright = -1; setBright(S.brightness); }
  if (S.conn != 1 && !bleStarted) bleBegin(S.name);
  if (pendingName.length()) { bleRename(pendingName); pendingName = ""; }
  dirty = true;
}

/* ---------- new mail note (1.8.0) ---------- */
// The note wakes the screen without counting as a user touch (idle timers keep running behind it).
static void mailWake() {
  ecoSuspend();
  if (!screenOff && dimmed) { dimmed = false; setBright(S.brightness); }
  dirty = true;
}
static void mailClose() { mailNote.until = 0; dirty = true; }
// While the note is on screen it takes the knob, its press and A / B: press, A or B opens Outlook on the
// computer, turning or a long press closes it. Power and restart keys stay with handleInput().
static void mailInput() {
  int steps; noInterrupts(); steps = encSteps; encSteps = 0; interrupts();
  int e = bEnc.poll(700), a = bA.poll(0), b = bB.poll(0);
  if (e == 1 || a == 1 || b == 1) {
    ecoExit(); mailClose();
    if (companionOn()) { evtMail("open"); toast("Outlook açılıyor"); }
    else toast("Masaüstü uygulaması kapalı");
  } else if (steps || e == 2) { ecoExit(); mailClose(); }
}

/* ---------- setup / loop ---------- */
void setup() {
  if (offMarker == OFF_MAGIC && esp_reset_reason() != ESP_RST_POWERON && esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_EXT0) offSleep();
  bool keyBoot = offMarker == OFF_MAGIC && esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT0;   // 1.18.0: turned on with the power key
  offMarker = 0;   // real key wake or fresh power-on: boot normally
  rtc_gpio_hold_dis((gpio_num_t)PIN_KEY_PWR); rtc_gpio_deinit((gpio_num_t)PIN_KEY_PWR);
  rtc_gpio_hold_dis((gpio_num_t)PIN_LCD_POWER); rtc_gpio_deinit((gpio_num_t)PIN_LCD_POWER);
  gpio_set_direction((gpio_num_t)PIN_LCD_BL, GPIO_MODE_OUTPUT); gpio_set_level((gpio_num_t)PIN_LCD_BL, 0);
  gpio_hold_dis((gpio_num_t)PIN_LCD_BL); gpio_deep_sleep_hold_dis();
  pinMode(PIN_LCD_POWER, OUTPUT); digitalWrite(PIN_LCD_POWER, HIGH);
  for (uint8_t p : { PIN_ENC_CLK, PIN_ENC_DT, PIN_ENC_SW, PIN_BTN_A, PIN_BTN_B, PIN_KEY_PWR, PIN_KEY_RST }) pinMode(p, INPUT_PULLUP);

  hidBegin();
  wifiBegin();
  wolLoad();                                       // 1.17.0: computers to wake (Wake-on-LAN)
  Serial.begin(115200);
  Serial.enableReboot(false);
  protoBegin();

  LittleFS.begin(true);
  loadConfig();
  applyTheme(effectiveLight());
  loadAnim(anim); loadAnim(animLight);
  buildItems();
  mediaTarget = S.mediaPlayer;
  sel = homeIndex();

  uiBegin();
  render("none");
  setBright(S.brightness);

  if (S.conn != 1) bleBegin(S.name);

  encDet = S.encDetent;
  encState = (digitalRead(PIN_ENC_CLK) << 1) | digitalRead(PIN_ENC_DT);   // start from where the knob really is
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_CLK), encISR, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_DT), encISR, CHANGE);
  analogReadResolution(12);
  readBattery();
  lastActivity = millis();
  if (keyBoot) {
    if (digitalRead(PIN_KEY_PWR) == LOW) { bPwr.raw = bPwr.down = bPwr.longFired = true; bPwr.tChange = bPwr.tDown = millis(); }   // the waking press is not a press
    runBootKey();
  }
}

void loop() {
  protoPoll();
  if (configChangedFlag) { configChangedFlag = false; crumbSet("apply"); applySideEffects(); crumbClear(); }
  if (companionNew) { companionNew = false; toast("Masaüstü uygulaması bağlı"); dirty = true; evtMedia("select"); }
  if (mailNew) { mailNew = false; mailWake(); }
  if (mailActive() && !screenOff) mailInput();
  crumbSet("input"); handleInput(); crumbClear();
  connPoll();
  wifiPoll();
  bootWakeLoop();
  bleAdvWatch();
  if (wf.dirty) { wf.dirty = false; dirty = true; }   // Wi-Fi state (and a moved screen buffer) redraw the screen

  uint32_t now = millis();
  static uint32_t tBat = 0, tStatus = 0, tFrame = 0, tTheme = 0;
  if (now - tTheme >= 3000) { tTheme = now; bool light = effectiveLight(); if (light != lightTheme) { applyTheme(light); dirty = true; } }
  static Link lastLink = L_NONE;
  if (now - tBat > 2000) { tBat = now; uint8_t oldBat = batPct; bool oldCharge = charging; readBattery(); bleBattery(batPct); if (oldBat != batPct || oldCharge != charging) dirty = true; }
  if (now - tStatus > 5000) { tStatus = now; evtStatus(); if (!ecoActive) dirty = true; }
  Link l = activeLink(); if (l != lastLink) { lastLink = l; dirty = true; evtStatus(); }
  static uint8_t lastIcons = 0xFF; static uint32_t tIcons = 0;   // home BT / Wi-Fi icons (1.13.1), also in eco mode
  if (now - tIcons >= 500) { tIcons = now; uint8_t ic = btIconState() | wifiIconState() << 2; if (ic != lastIcons) { lastIcons = ic; if (homeShown()) dirty = true; } }

  // 1.20.0: game started or ended → automatic again; the home screen changes its layout
  static bool gameSeen = false, gameWas = false;
  if (gameAuto() != gameSeen) { gameSeen = gameAuto(); gameForce = -1; }
  if (gameOn() != gameWas) { gameWas = gameOn(); homeFrameShown = false; dirty = true; }
  bool onHome = homeShown();
  bool onWidgets = curKind() == K_WIDGETS;
  if (statsDirty) { statsDirty = false; if (onHome || onWidgets) dirty = true; }

  // media / system pages: send level changes (throttled), leave adjust mode after a pause
  static uint32_t volSentAt = 0, brightSentAt = 0;
  if (volPending && now - volSentAt >= 60) { volPending = false; volSentAt = now; evtSys("vol", sysSt.vol); }
  static uint32_t musicSentAt = 0;
  if (musicPending && now - musicSentAt >= 60) { musicPending = false; musicSentAt = now; evtSys("music", sysSt.music); }
  static bool micWas = false; if (micOff() != micWas) { micWas = micOff(); dirty = true; }   // the sign in the status row
  if (outDirty) { outDirty = false; wakeUp(); dirty = true; }
  if (brightPending && now - brightSentAt >= 200) { brightPending = false; brightSentAt = now; evtSys("bright", sysSt.bright); }
  if (adjust && now - adjustAt > 6000) { adjust = 0; dirty = true; }
  uint8_t kind = curKind();
  bool onPage = kind == K_MEDIA || kind == K_SYS || panelOn;
  if (mediaDirty) { mediaDirty = false; if (onPage || homeShown()) dirty = true; }

  // idle handling
  uint32_t idle = (now - lastActivity) / 1000;
  if (S.homeOn && !(S.mediaStay && curKind() == K_MEDIA) && curKind() != K_WIDGETS && S.returnAfter > 0 && idle >= (uint32_t)S.returnAfter && !items.empty() && !homeShown() && items[homeIndex()].home) { selectIndex(homeIndex()); }
  // dimming / auto power-off: separate settings on cable (USB host or charger) and on battery, 0 = off
  bool onCable = extPower;
  int dimLimit = onCable ? S.dimAfterUsb : S.dimAfter, sleepLimit = onCable ? S.sleepAfterUsb : S.sleepAfter;
  int dimLevel = onCable ? S.dimLevelUsb : S.dimLevel;
  ecoAnimFps = min(S.animFps, onCable ? S.ecoFpsUsb : S.ecoFps);
  int ecoLimit = onCable ? S.ecoAfterUsb : S.ecoAfter;
  bool ecoBlocked = protoTransferBusy() || adjust || (toastUntil && now <= toastUntil) || mailActive() || panelOn || hudActive();
  if (ecoActive && (ecoLimit <= 0 || adjust || (toastUntil && now <= toastUntil) || mailActive())) ecoSuspend();
  if (!ecoActive && !ecoBlocked && ecoLimit > 0 && idle >= (uint32_t)ecoLimit) ecoEnter();
  if (dimmed && dimLimit <= 0) { dimmed = false; setBright(S.brightness); }          // switched to a source with dimming off
  if (!screenOff && !dimmed && dimLimit > 0 && idle >= (uint32_t)dimLimit && !mailActive()) { dimmed = true; }
  if (!screenOff && dimmed) setBright(max(5, S.brightness * dimLevel / 100));
  if (sleepLimit > 0 && idle >= (uint32_t)sleepLimit && !mailActive()) goSleep();

  onHome = homeShown();
  bool mailOn = mailActive();
  static bool mailWas = false;
  if (mailOn != mailWas) { mailWas = mailOn; dirty = true; }   // note shown or gone: redraw the whole screen
  bool animate = onHome && !screenOff && S.animKind != A_NONE && !mailOn;
  static int64_t clockMinute = -1;
  int64_t minute = st.timeAt ? (st.epoch + st.tz + (int64_t)((now - st.timeAt) / 1000)) / 60 : -1;
  bool clockChanged = minute != clockMinute; clockMinute = minute;
  if (clockChanged && !ecoActive) dirty = true;           // 1.15.2: the status-row time on every screen
  static uint16_t liveBits = 0;
  uint16_t bits = (cpuFresh() ? 1 : 0) | (gpuFresh() ? 2 : 0) | (netFresh() ? 4 : 0) | (wxFresh() ? 8 : 0) | (fxFresh() ? 16 : 0) | (mediaLive() ? 32 : 0) | (sysLive() ? 64 : 0) | (fpsFresh() ? 128 : 0);
  bits |= ramFresh() ? 256 : 0;                    // 1.19.0
  if (bits != liveBits) { liveBits = bits; dirty = true; }
  bool toastExpired = toastUntil && now > toastUntil;
  if (toastExpired) { toastUntil = 0; dirty = true; }
  if (hudKind && !hudActive()) { hudKind = HUD_NONE; dirty = true; }
  // 1.20.0: between the full redraws only the animation square is drawn and sent (about a third of the pixels, no text)
  bool animOnly = animate && homeFrameShown && !toastUntil && !hudKind && !panelOn;
  static uint32_t tFull = 0;
  if (!screenOff) {
    if (dirty || (!ecoActive && ((animate && !animOnly && now - tFrame >= 40) || (onPage && now - tFrame >= 250) || ((onHome || onWidgets) && now - tFull >= 1000) || (mailOn && now - tFrame >= 250)))) {
      tFrame = tFull = now; dirty = false; crumbSet("render"); render(linkName()); crumbClear();
    } else if (!ecoActive) {
      if (animOnly && now - tFrame >= 40) { tFrame = now; renderHomeAnim(now); }
    } else {
      if (animate && ecoAnimFps > 0 && now - tFrame >= (uint32_t)(1000 / ecoAnimFps)) { tFrame = now; renderEcoAnim(now); }
      if (clockChanged) renderEcoClock();
    }
  }
  delay(2);
}
