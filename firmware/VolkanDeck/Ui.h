#pragma once
#include "Fonts.h"
#include "Icons.h"

LGFX lcd;
LGFX_Sprite spr(&lcd);

constexpr uint16_t C(uint32_t h) { return (((h >> 16) & 0xF8) << 8) | (((h >> 8) & 0xFC) << 3) | ((h & 0xFF) >> 3); }
uint16_t SC_BG = C(0x000000), SC_PANEL = C(0x000000), SC_LINE = C(0x222326), SC_TEXT = C(0xF2F3F5),
         SC_SUB = C(0x8E9199), SC_DIM = C(0x4A4C52), SC_HL = C(0xF2A93B), SC_RED = C(0xF06A6A),
         SC_ACC = C(0x7D9BFF), ICON_BG = C(0x18191C), SC_GREEN = C(0x3DD68C), SC_SUN = C(0xF2C94C), SC_RAIN = C(0x5AB0FF);
const uint16_t HOME_COL = C(0x3B6CF6), WHITE = 0xFFFF, INK = C(0x17181B);
bool lightTheme = false, ecoActive = false;
int ecoAnimFps = 4;
bool homeFrameShown = false;   // LCD contains a complete home animation frame

void applyTheme(bool light) {
  lightTheme = light;
  SC_BG = C(light ? 0xFFFFFF : 0x000000); SC_PANEL = C(light ? 0xFFFFFF : 0x000000);
  SC_LINE = C(light ? 0xDCDEE3 : 0x222326); ICON_BG = C(light ? 0xECEDF0 : 0x18191C);
  SC_TEXT = C(light ? 0x17181B : 0xF2F3F5); SC_SUB = C(light ? 0x4A4D54 : 0x8E9199); SC_DIM = C(light ? 0x8A8D94 : 0x4A4C52);
  SC_HL = C(light ? 0xD4850A : 0xF2A93B); SC_RED = C(light ? 0xD64545 : 0xF06A6A); SC_ACC = C(light ? 0x3B5BDB : 0x7D9BFF);
  SC_GREEN = C(light ? 0x1E9E5A : 0x3DD68C); SC_SUN = C(light ? 0xC08A00 : 0xF2C94C); SC_RAIN = C(light ? 0x2B7FD9 : 0x5AB0FF);
}

static bool effectiveLight() {
  if (S.theme == "light") return true;
  if (S.theme == "dark") return false;
  struct tm t; if (!localTime(t)) return false;
  int m = t.tm_hour * 60 + t.tm_min;
  return S.lightFrom <= S.darkFrom ? m >= S.lightFrom && m < S.darkFrom : m >= S.lightFrom || m < S.darkFrom;
}

// Choose readable ink on page / player / user colours, without changing their fills.
static float linear(float v) { return v <= .04045f ? v / 12.92f : powf((v + .055f) / 1.055f, 2.4f); }
static uint16_t onColor(uint16_t c) {
  float y = .2126f * linear((c >> 11) / 31.0f) + .7152f * linear(((c >> 5) & 63) / 63.0f) + .0722f * linear((c & 31) / 31.0f);
  return y > .20f ? INK : WHITE;
}

struct UFont { lgfx::PointerWrapper pw; lgfx::VLWfont vf; void load(const uint8_t* a, size_t n) { pw.set(a, n); vf.loadFont(&pw); } };
UFont FM9, FM10, FM16, FSB11, FSB12, FB10, FB11, FB14, FB18, FB26, FN36, FN50;

static void fontsBegin() {
  FM9.load(fM9, sizeof(fM9)); FM10.load(fM10, sizeof(fM10)); FM16.load(fM16, sizeof(fM16));
  FSB11.load(fSB11, sizeof(fSB11)); FSB12.load(fSB12, sizeof(fSB12));
  FB10.load(fB10, sizeof(fB10)); FB11.load(fB11, sizeof(fB11)); FB14.load(fB14, sizeof(fB14)); FB18.load(fB18, sizeof(fB18)); FB26.load(fB26, sizeof(fB26));
  FN36.load(fN36, sizeof(fN36)); FN50.load(fN50, sizeof(fN50));
}

static uint16_t mix(uint16_t a, uint16_t b, float t) {   // t = weight of a
  if (t >= 1) return a; if (t <= 0) return b;
  int ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31, br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
  return ((int)(br + (ar - br) * t) << 11) | ((int)(bg + (ag - bg) * t) << 5) | (int)(bb + (ab - bb) * t);
}

static void text(const String& s, int x, int y, UFont& f, uint16_t col, textdatum_t d = textdatum_t::middle_left) {
  spr.setFont(&f.vf); spr.setTextColor(col); spr.setTextDatum(d); spr.drawString(s, x, y);
}
static int textW(const String& s, UFont& f) { spr.setFont(&f.vf); return spr.textWidth(s); }
static String fit(String t, int max, UFont& f) {
  if (textW(t, f) <= max) return t;
  while (t.length() > 1) {
    int n = t.length() - 1;
    while (n > 0 && ((uint8_t)t[n] & 0xC0) == 0x80) n--;
    t.remove(n);
    if (textW(t + "…", f) <= max) break;
  }
  return t + "…";
}

static const LineIcon* lineIcon(const String& id) {
  for (int i = 0; i < LINE_ICON_COUNT; i++) if (id == LINE_ICONS[i].id) return &LINE_ICONS[i];
  for (int i = 0; i < LINE_ICON_COUNT; i++) if (!strcmp(LINE_ICONS[i].id, "star")) return &LINE_ICONS[i];
  return &LINE_ICONS[0];
}

// alpha mask (W x W) centred at (cx,cy), drawn over a known background colour
static void blendMask(const uint8_t* m, int W, int cx, int cy, uint16_t col, uint16_t bg) {
  int x0 = cx - W / 2, y0 = cy - W / 2;
  for (int y = 0; y < W; y++) for (int x = 0; x < W; x++) {
    uint8_t a = pgm_read_byte(m + y * W + x);
    if (a > 8) spr.drawPixel(x0 + x, y0 + y, mix(col, bg, a / 255.0f));
  }
}

// 40x40 RGB565 icon scaled to size, faded toward bg by alpha
// App icons (N x N RGB565: 64 since 1.15.0, 40 before; 1.14.2): the N px square is drawn as a circle of the given diameter, filling the
// bubble inside its coloured ring. Bilinear scaling (the big bubble is 62 px across), the inscribed circle as mask
// with a soft rim. The settings page flattens see-through pixels onto #1E232C (0x1905); that colour and 0xF81F
// are skipped (their share of a pixel blends into the bubble colour), so the theme's bubble shows through.
static inline bool pixClear(uint16_t c) { return c == 0x1905 || c == 0xF81F; }
static void drawPix(const uint16_t* pix, int N, int cx, int cy, int size, float alpha, uint16_t bg, uint16_t edge) {
  int x0 = cx - size / 2, y0 = cy - size / 2;
  float R = size / 2.0f, sc = (float)N / size;
  for (int y = 0; y < size; y++) {
    float py = y + 0.5f - R;
    for (int x = 0; x < size; x++) {
      float px = x + 0.5f - R, d = sqrtf(px * px + py * py);
      float rim = R - d + 0.5f; if (rim <= 0) continue;               // outside the circle
      // bilinear sample of the 40 px source (pixel centres)
      float sx = (x + 0.5f) * sc - 0.5f, sy = (y + 0.5f) * sc - 0.5f;
      int ix = (int)floorf(sx), iy = (int)floorf(sy); float fx = sx - ix, fy = sy - iy;
      float r = 0, g = 0, b = 0, w = 0;
      for (int k = 0; k < 4; k++) {
        int xx = constrain(ix + (k & 1), 0, N - 1), yy = constrain(iy + (k >> 1), 0, N - 1);
        float wk = ((k & 1) ? fx : 1 - fx) * ((k >> 1) ? fy : 1 - fy);
        uint16_t c = pix[yy * N + xx]; if (pixClear(c) || wk <= 0) continue;
        r += (c >> 11) * wk; g += ((c >> 5) & 63) * wk; b += (c & 31) * wk; w += wk;
      }
      if (w < 0.02f) continue;
      uint16_t c = ((uint16_t)(r / w + 0.5f) << 11) | ((uint16_t)(g / w + 0.5f) << 5) | (uint16_t)(b / w + 0.5f);
      if (alpha < 1) c = mix(c, bg, alpha);
      float cov = min(1.0f, rim) * min(1.0f, w);                       // circle rim and see-through share
      spr.drawPixel(x0 + x, y0 + y, cov >= 1 ? c : mix(c, edge, cov));
    }
  }
}

enum ItemKind : uint8_t { K_HOME = 0, K_MEDIA, K_SYS, K_APP, K_WIDGETS, K_CONN };
struct Item { bool home; App* app; uint8_t kind; };
std::vector<Item> items;
// 1.20.0: one list in the order chosen in the desktop app (S.wheel). "__home" marks the place of home: entries before it
// are reached by turning left, entries after it by turning right; without it home comes first. The old
// "Menü" item is gone. subPage = a page opened by a key although it is not in the list, shown over items[sel].
uint8_t subPage = 0;
int sel = 0;                                       // item on screen
static uint8_t shownKind() { return subPage ? subPage : items.empty() ? (uint8_t)K_APP : items[sel].kind; }
static bool homeShown() { return !items.empty() && !subPage && items[sel].home; }
static int homeIndex() { for (int i = 0; i < (int)items.size(); i++) if (items[i].home) return i; return 0; }
// One knob step from item i (dir +1 right, -1 left). The list has ends: no jump from the last item to home (1.13.9).
static int wheelStep(int i, int dir) {
  int n = items.size();
  return constrain(i + dir, 0, max(0, n - 1));
}

static void addItem(const String& id) {
  if (id == "__home") {
    for (auto& it : items) if (it.home) return;
    if (S.homeOn) items.push_back({ true, nullptr, K_HOME });
    return;
  }
  uint8_t k = id == "__widgets" ? K_WIDGETS : id == "__media" ? K_MEDIA : id == "__system" ? K_SYS : id == "__connections" ? K_CONN : K_APP;
  if (k == K_APP) {
    for (auto& a : S.apps) {
      if (a.id != id || !a.inWheel) continue;
      for (auto& it : items) if (it.app == &a) return;
      items.push_back({ false, &a, K_APP }); return;
    }
    return;
  }
  if (!(k == K_WIDGETS ? S.widgetsOn : k == K_MEDIA ? S.mediaOn : k == K_SYS ? S.sysOn : S.connOn)) return;
  for (auto& it : items) if (it.kind == k) return;
  items.push_back({ false, nullptr, k });
}
static void buildItems() {
  items.clear();
  bool placed = false;
  for (auto& id : S.wheel) if (id == "__home") placed = true;
  if (!placed) addItem("__home");
  for (auto& id : S.wheel) addItem(id);
  for (const char* id : { "__widgets", "__media", "__system", "__connections" }) addItem(id);   // not in the order yet
  for (auto& a : S.apps) addItem(a.id);
  if (items.empty()) items.push_back({ true, nullptr, K_HOME });   // never an empty device
  subPage = 0;
}
static String itemId(const Item& it) {
  switch (it.kind) { case K_HOME: return "home"; case K_MEDIA: return "media"; case K_SYS: return "system"; case K_WIDGETS: return "widgets"; case K_CONN: return "connections"; default: return it.app->id; }
}

const uint16_t MEDIA_COL = C(0xE0457B), SYS_COL = C(0x0EA5A4), WIDG_COL = C(0x8B5CF6), CONN_COL = C(0x2563EB);
// Wi-Fi fan, about 18 x 13
static void gWifi(int cx, int cy, uint16_t c) {
  spr.drawArc(cx, cy + 6, 13, 11, 225, 315, c); spr.drawArc(cx, cy + 6, 8, 6, 225, 315, c); spr.fillSmoothCircle(cx, cy + 5, 2, c);
}
// Bluetooth rune, h = height
static void gBt(int cx, int cy, int h, uint16_t c, float w = 1.6f) {
  int t = h / 2, q = h / 4;
  spr.drawWideLine(cx - q, cy - q, cx + q, cy + q, w, c); spr.drawWideLine(cx + q, cy + q, cx, cy + t, w, c);
  spr.drawWideLine(cx, cy + t, cx, cy - t, w, c);         spr.drawWideLine(cx, cy - t, cx + q, cy - q, w, c);
  spr.drawWideLine(cx + q, cy - q, cx - q, cy + q, w, c);
}
static void bubble(bool home, App* a, int x, int y, int r, float alpha, uint8_t kind = 255) {
  if (kind == K_CONN) {
    uint16_t fill = mix(CONN_COL, SC_BG, alpha);
    spr.fillSmoothCircle(x, y, r, fill);
    gBt(x, y, r >= 25 ? 30 : r >= 15 ? 18 : 10, mix(onColor(CONN_COL), SC_BG, alpha), r >= 25 ? 2.4f : r >= 15 ? 1.6f : 1.0f);
    return;
  }
  if (kind == K_MEDIA || kind == K_SYS || kind == K_WIDGETS) {      // page bubbles use a line icon on their own colour
    uint16_t col = kind == K_MEDIA ? MEDIA_COL : kind == K_SYS ? SYS_COL : WIDG_COL, fill = mix(col, SC_BG, alpha);
    spr.fillSmoothCircle(x, y, r, fill);
    const LineIcon* li = lineIcon(kind == K_MEDIA ? String("music") : kind == K_SYS ? String("gear") : String("activity"));
    const uint8_t* m = r >= 25 ? li->a34 : r >= 15 ? li->a21 : li->a11;
    blendMask(m, (r >= 25 ? 34 : r >= 15 ? 21 : 11) + 4, x, y, mix(onColor(col), SC_BG, alpha), fill);
    return;
  }
  uint16_t col = home ? HOME_COL : a->color;
  uint16_t* px = (!home && a) ? appPix(a) : nullptr;
  if (px) {
    uint16_t bgc = mix(ICON_BG, SC_BG, alpha);
    int ring = r >= 15 ? (r > 20 ? 2 : 1) : 0;
    spr.fillSmoothCircle(x, y, r, bgc);
    drawPix(px, a->pixN, x, y, 2 * (r - ring) + (ring ? 2 : 0), alpha, SC_BG, bgc);   // 1.14.2: fills the ring's inside; the ring covers its soft rim
    if (ring) spr.fillArc(x, y, r - ring, r, 0, 360, mix(col, SC_BG, alpha));
  } else {
    uint16_t fill = mix(col, SC_BG, alpha);
    spr.fillSmoothCircle(x, y, r, fill);
    const LineIcon* li = lineIcon(home ? String("home") : a->icon);
    const uint8_t* m = r >= 25 ? li->a34 : r >= 15 ? li->a21 : li->a11;
    int W = (r >= 25 ? 34 : r >= 15 ? 21 : 11) + 4;
    blendMask(m, W, x, y, mix(onColor(col), SC_BG, alpha), fill);
  }
}

/* ---------- state shared with main ---------- */

float launchP = -1;           // 0..1 while launching
String toastMsg; uint32_t toastUntil = 0;
uint8_t batPct = 0; bool charging = false, extPower = false;

static void toast(const String& m, uint32_t ms = 1800) { toastMsg = m; toastUntil = millis() + ms; }

// Home status row (1.13.1): Bluetooth and Wi-Fi state icons, right of the page counter.
// BT: 0 off (slashed) · 1 on, no computer (grey) · 2 pairing (amber) · 3 connected (blue)
static uint8_t btIconState() {
  if (!bleStarted || bt.off) return 0;
  if (btPairing()) return 2;
  return bleConnected ? 3 : 1;
}
// Wi-Fi: 0 off / no network (slashed) · 1 connecting (amber) · 2 failed / no memory (red slash) · 3..5 connected, 1..3 bars
static uint8_t wifiIconState() {
  const char* ws = wifiStateName();
  if (!strcmp(ws, "connected")) { int r = WiFi.RSSI(); return r > -60 ? 5 : r > -72 ? 4 : 3; }
  if (!strcmp(ws, "off") || !wf.ssid.length()) return 0;
  if (!strcmp(ws, "failed") || !strcmp(ws, "nomem")) return 2;
  return 1;
}
static void gSlash(int cx, int cy, uint16_t c) {   // "not connected" stroke with a background gap
  spr.drawWideLine(cx - 6, cy - 5, cx + 6, cy + 5, 2.6f, SC_BG);
  spr.drawWideLine(cx - 6, cy - 5, cx + 6, cy + 5, 1.2f, c);
}
// Status-row symbols (1.13.4): pixel bitmaps, 1 px strokes at 45 degrees, no anti-aliasing,
// so they stay sharp on the small panel. Row masks, leftmost pixel = highest bit.
static const uint16_t BM_BT[13] = { 0x0008, 0x000C, 0x000A, 0x0049, 0x002A, 0x001C, 0x0008, 0x001C, 0x002A, 0x0049, 0x000A, 0x000C, 0x0008 };   // 7 x 13
static const uint16_t BM_USB[9] = { 0x0018, 0x00F8, 0x0104, 0x7206, 0x7FFF, 0x7086, 0x0044, 0x0038, 0x0018 };   // 15 x 9
static void drawBm(const uint16_t* bm, int w, int h, int x, int y, uint16_t c) {
  for (int j = 0; j < h; j++) {
    uint16_t r = bm[j];
    for (int i = 0; i < w;) {
      if (!(r >> (w - 1 - i) & 1)) { i++; continue; }
      int k = i; while (k < w && (r >> (w - 1 - k) & 1)) k++;
      spr.drawFastHLine(x + i, y + j, k - i, c); i = k;
    }
  }
}
static void pxBt(int cx, int cy, uint16_t c) { drawBm(BM_BT, 7, 13, cx - 3, cy - 6, c); }
static void pxUsb(int cx, int cy, uint16_t c) { drawBm(BM_USB, 15, 9, cx - 7, cy - 4, c); }
static void pxSlash(int cx, int cy, int r, uint16_t c) {   // 1 px "not connected" stroke with a background gap
  spr.drawLine(cx - r + 1, cy - r, cx + r, cy + r - 1, SC_BG); spr.drawLine(cx - r, cy - r + 1, cx + r - 1, cy + r, SC_BG);
  spr.drawLine(cx - r, cy - r, cx + r, cy + r, c);
}
static void drawLinkIcons(int right) {           // right: x where the icons must end
  const uint16_t BT_ON = C(0x60A5FA);
  int wx = right - 8, bx = right - 27;           // Wi-Fi fan ~15 px wide, BT rune 7 px
  uint8_t b = btIconState();
  uint16_t bc = b == 3 ? BT_ON : b == 2 ? SC_HL : SC_DIM;
  pxBt(bx, 7, bc);
  if (b == 3) spr.fillRect(bx + 5, 10, 3, 3, SC_GREEN);            // small dot: a computer is connected
  if (b == 0) pxSlash(bx, 7, 6, SC_DIM);
  uint8_t w = wifiIconState();
  int lvl = w >= 3 ? w - 2 : 0;                  // bars lit
  uint16_t on = w >= 3 ? SC_TEXT : w == 1 ? SC_HL : SC_DIM, off = mix(SC_DIM, SC_BG, .45f);
  spr.fillSmoothCircle(wx, 11, 1.6f, w >= 3 || w == 1 ? on : SC_DIM);
  spr.drawArc(wx, 12, 6, 5, 225, 315, w == 1 || lvl >= 2 ? on : w >= 3 ? off : SC_DIM);
  spr.drawArc(wx, 12, 10, 9, 225, 315, w == 1 || lvl >= 3 ? on : w >= 3 ? off : SC_DIM);
  if (w == 0) gSlash(wx, 7, SC_DIM);
  if (w == 2) gSlash(wx, 7, SC_RED);
}

// Layout: 2 px outer margin, 2 px between panels, panels separated by tone only (no outlines).
// Status row is y 0..13, content y 15..167. x0: where the row starts (home: right of the animation).
// Battery (1.13.3), iOS style: a capsule whose level is a solid fill, the number cut out of it,
// a separate terminal nub, green while charging (small bolt on the left), red below 20 %.
static void drawBattery(int dx = 0) {           // dx: 1.22.0, the clock home shows the row left of the picture
  const int X = 284 + dx, Y = 1, W = 29, H = 12, R = 4;
  uint8_t p = min<uint8_t>(batPct, 100);
  bool low = p < 20 && !charging;
  uint16_t lvl = charging ? SC_GREEN : low ? SC_RED : SC_TEXT;
  uint16_t track = mix(SC_TEXT, SC_BG, .26f);
  int fw = p ? max(3, (W * p + 50) / 100) : 0;
  spr.fillSmoothRoundRect(X, Y, W, H, R, track);
  if (fw) { spr.setClipRect(X, Y, fw, H); spr.fillSmoothRoundRect(X, Y, W, H, R, lvl); spr.clearClipRect(); }
  spr.fillSmoothRoundRect(X + W + 1, Y + 4, 3, 4, 1, p >= 100 ? lvl : track);
  String n = String(p);
  int cx = X + W / 2, cy = Y + H / 2;
  if (fw) { spr.setClipRect(X, Y, fw, H); text(n, cx, cy, FB10, SC_BG, textdatum_t::middle_center); spr.clearClipRect(); }
  if (fw < W) { spr.setClipRect(X + fw, Y, W - fw, H); text(n, cx, cy, FB10, SC_TEXT, textdatum_t::middle_center); spr.clearClipRect(); }
  if (charging) {                                  // bolt left of the capsule
    spr.fillTriangle(280 + dx, 1, 275 + dx, 8, 279 + dx, 8, SC_GREEN);
    spr.fillTriangle(278 + dx, 6, 282 + dx, 6, 277 + dx, 13, SC_GREEN);
  }
}
// The time at the left of the status row (x0 .. x0 + 78): home since 1.15.1, every screen since 1.15.2 (no page number any more)
static void drawStatusClock(int x0) {
  spr.fillRect(x0, 0, 78, 14, SC_BG);
  struct tm t; if (!localTime(t)) return;
  char b[8]; snprintf(b, sizeof b, "%02d:%02d", t.tm_hour, t.tm_min);
  text(b, x0 + 2, 7, FSB11, SC_TEXT);
}
// 1.21.0: the computer's microphone is muted: a red sign on every screen
static const uint16_t BM_MIC[11] = { 0x038, 0x038, 0x038, 0x038, 0x0BA, 0x0BA, 0x082, 0x044, 0x038, 0x010, 0x07C };   // 9 x 11
static bool sysLive();
static bool micOff() { return sysLive() && sysSt.mic == 1; }
static void drawMicOff(int cx) {
  spr.fillSmoothRoundRect(cx - 9, 0, 19, 14, 4, SC_RED);
  drawBm(BM_MIC, 9, 11, cx - 4, 2, WHITE);
  spr.drawLine(cx - 5, 2, cx + 6, 13, SC_RED); spr.drawLine(cx - 6, 1, cx + 5, 12, WHITE); spr.drawLine(cx - 5, 1, cx + 6, 12, WHITE);
}
static void drawStatus(uint16_t dot, const char* link, int x0 = 2, bool home = false) {
  (void)dot;
  if (x0 >= 0) drawStatusClock(x0);            // home with the big clock: no second time here (x0 = -1)
  // 1.15.2: the time on every screen, the page number is gone
  // Link (1.13.2): a symbol instead of "usb" / "ble". Home already shows Bluetooth's state, so a BLE link adds nothing there.
  bool usb = !strcmp(link, "usb"), ble = !strcmp(link, "ble");
  bool linkIcon = !(home && ble);
  // 1.22.1: clock home, the row starts at the left edge above the clock: Bluetooth, Wi-Fi, cable, battery, microphone
  const bool left = home && x0 < 0; const int dx = !left ? 0 : linkIcon ? -215 : -235;
  if (linkIcon) {
    if (ble) pxBt(264 + dx, 7, C(0x60A5FA));
    else { pxUsb(264 + dx, 7, usb ? SC_TEXT : SC_DIM); if (!usb) pxSlash(264 + dx, 7, 6, SC_DIM); }
  }
  if (home) drawLinkIcons((linkIcon ? 250 : 270) + dx);   // home only
  if (micOff()) drawMicOff(left ? 331 + dx : home ? (linkIcon ? 250 : 270) - 46 : 242);
  drawBattery(dx);
}

// A / B can open an app or a page (1.9.6): "__media", "__system", "__connections"
static uint8_t quickPage(const String& id) {
  return id == "__media" ? K_MEDIA : id == "__system" ? K_SYS : id == "__connections" ? K_CONN : 0;
}
static String quickPageName(uint8_t k) { return k == K_MEDIA ? "Medya" : k == K_SYS ? "Ses ve parlaklık" : "Bağlantılar"; }
// 1.14.0: A / B can also toggle the microphone ("__mic") or the sound output, e.g. headphones ("__mute")
enum : uint8_t { QA_NONE = 0, QA_MIC, QA_MUTE, QA_WAKE, QA_SCREEN, QA_OFF, QA_RESTART, QA_HOME, QA_QUICK,
  QA_PLAY, QA_NEXT, QA_PREV, QA_PLAYER, QA_GAME, QA_HOST, QA_LOCK, QA_SHOT, QA_CLIP, QA_DESK, QA_OUT };   // 1.20.0   // QA_WAKE 1.17.0, device actions 1.18.0
static uint8_t quickToggle(const String& id) { return id == "__mic" ? QA_MIC : id == "__mute" ? QA_MUTE : id == "__wake" ? QA_WAKE : id == "__screen" ? QA_SCREEN : id == "__off" ? QA_OFF : id == "__restart" ? QA_RESTART : id == "__home" ? QA_HOME : id == "__quick" ? QA_QUICK
  : id == "__play" ? QA_PLAY : id == "__next" ? QA_NEXT : id == "__prev" ? QA_PREV : id == "__player" ? QA_PLAYER : id == "__game" ? QA_GAME : id == "__host" ? QA_HOST
  : id == "__lock" ? QA_LOCK : id == "__shot" ? QA_SHOT : id == "__clip" ? QA_CLIP : id == "__desk" ? QA_DESK : id == "__out" ? QA_OUT : QA_NONE; }
static bool quickToggleOff(uint8_t t) { return t == QA_MIC ? sysSt.mic == 1 : t == QA_MUTE ? sysSt.mute : false; }
static String quickToggleName(uint8_t t) {
  bool off = quickToggleOff(t);
  if (t == QA_WAKE) return "Bilgisayarı aç";
  if (t == QA_SCREEN) return "Ekranı kapat";
  if (t == QA_OFF) return "Cihazı kapat";
  if (t == QA_RESTART) return "Yeniden başlat";
  if (t == QA_HOME) return "Ana sayfa";
  if (t == QA_QUICK) return "Hızlı panel";
  static const char* NEW[] = { "Oynat / duraklat", "Sonraki şarkı", "Önceki şarkı", "Oynatıcı değiştir", "Oyun modu", "Bilgisayar değiştir", "Kilitle", "Ekran görüntüsü", "Son anı kaydet", "Masaüstü", "Ses çıkışı" };
  if (t >= QA_PLAY) return NEW[t - QA_PLAY];
  return t == QA_MIC ? (off ? "Mikrofon kapalı" : "Mikrofon") : (off ? "Ses kapalı" : "Sesi kapat");
}
static String itemName(const Item& i) {
  switch (i.kind) { case K_HOME: return "Ana sayfa"; case K_MEDIA: return "Medya"; case K_SYS: return "Ses ve parlaklık"; case K_WIDGETS: return "Widgetlar"; case K_CONN: return "Bağlantılar"; default: return i.app->name; }
}
static void drawKeyStrip(uint8_t page);
static void drawAppView() {
  int n = items.size();
  Item& it = items[sel];
  Item* prev = nullptr; Item* next = nullptr;
  if (n > 1) {
    int p = wheelStep(sel, -1), q = wheelStep(sel, 1);
    prev = p != sel ? &items[p] : nullptr;
    next = q != sel ? &items[q] : nullptr;
  }
  auto nm = [](Item* i) { return itemName(*i); };
  if (prev && prev != &it) { bubble(prev->home, prev->app, 52, 58, 21, .42f, prev->kind); text(fit(nm(prev), 92, FM10), 52, 92, FM10, SC_DIM, textdatum_t::middle_center); text("‹", 10, 58, FM16, SC_SUB, textdatum_t::middle_center); }
  if (next && next != &it) { bubble(next->home, next->app, 268, 58, 21, .42f, next->kind); text(fit(nm(next), 92, FM10), 268, 92, FM10, SC_DIM, textdatum_t::middle_center); text("›", 310, 58, FM16, SC_SUB, textdatum_t::middle_center); }
  bubble(false, it.app, 160, 56, 33, 1);
  uint16_t col = it.app->color;
  if (launchP >= 0) spr.fillArc(160, 56, 37, 40, -90, -90 + 360 * launchP, col);
  text(fit(it.app->name, 296, FB18), 160, 107, FB18, SC_TEXT, textdatum_t::middle_center);   // below the side names, so it can use the full width
  text(launchP >= 0 ? String("Açılıyor…") : String(S.keyN[KEY_KNOB_DBL] && S.keys[KEY_KNOB_DBL][0] == "__quick" ? "bas: aç  ·  çift bas: ses ve parlaklık" : "çevir: gez  ·  bas: aç"), 160, 126, FM10, launchP >= 0 ? col : SC_SUB, textdatum_t::middle_center);
  drawKeyStrip(K_APP);
}

/* ---------- small 14 px app icon (box-filtered from the 64 / 40 px image) ---------- */
static void miniIcon(App* a, int cx, int cy, uint16_t bg = SC_PANEL) {
  const int N = 14; int x0 = cx - N / 2, y0 = cy - N / 2;
  uint16_t* px = appPix(a); const int S = a->pixN;
  if (px) {                                       // round, the whole 14 px circle (1.14.2); partly covered pixels blend into bg
    for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) {
      int sx0 = x * S / N, sx1 = (x + 1) * S / N, sy0 = y * S / N, sy1 = (y + 1) * S / N, r = 0, g = 0, b = 0, n = 0, all = 0;
      for (int yy = sy0; yy < sy1; yy++) for (int xx = sx0; xx < sx1; xx++) {
        all++;
        int dx = 2 * xx + 1 - S, dy = 2 * yy + 1 - S; if (dx * dx + dy * dy > S * S) continue;   // the inscribed circle, as drawPix
        uint16_t c = px[yy * S + xx]; if (pixClear(c)) continue;
        r += c >> 11; g += (c >> 5) & 63; b += c & 31; n++;
      }
      if (!n) continue;
      uint16_t c = ((r / n) << 11) | ((g / n) << 5) | (b / n);
      spr.drawPixel(x0 + x, y0 + y, n == all ? c : mix(c, bg, (float)n / all));
    }
  } else {
    spr.fillSmoothCircle(cx, cy, 7, a->color);
    blendMask(lineIcon(a->icon)->a11, 15, cx, cy, onColor(a->color), a->color);
  }
}

/* ---------- 1.20.0: quick panel (volume, brightness, now playing) and the level note ---------- */
uint8_t panelOn = 0; uint32_t panelAt = 0;         // 0 closed, 1 knob sets the volume, 2 brightness
enum : uint8_t { HUD_NONE = 0, HUD_VOL, HUD_BRIGHT, HUD_DECK, HUD_NEXT, HUD_PREV, HUD_MUSIC, HUD_MIC, HUD_OUT };   // the last three 1.21.0
uint8_t hudKind = HUD_NONE; uint32_t hudAt = 0; String hudText; bool outDirty = false;
static bool hudActive() { return hudKind && millis() - hudAt < (hudKind >= HUD_MIC ? 2000u : 1400u); }
static void hudShow(uint8_t k) { hudKind = k; hudAt = millis(); }

/* ---------- home: two widget slots ---------- */
static bool companionOn();
static const char* DAY_TR[7] = { "Paz", "Pzt", "Sal", "Çar", "Per", "Cum", "Cmt" };
static const char* MON_TR[12] = { "Oca", "Şub", "Mar", "Nis", "May", "Haz", "Tem", "Ağu", "Eyl", "Eki", "Kas", "Ara" };

static uint16_t tempColor(float v, int warn, int crit) { return v >= crit ? SC_RED : v >= warn ? SC_HL : SC_TEXT; }
static String fmtNum(float v, int dec) {          // Turkish decimal comma
  char b[16]; snprintf(b, sizeof b, "%.*f", dec, v);
  for (char* p = b; *p; p++) if (*p == '.') *p = ',';
  return b;
}
static String waitText() { return companionOn() ? "Veri bekleniyor…" : "Masaüstü uygulaması kapalı"; }
static void tri(int cx, int cy, bool up, uint16_t c) {   // small ▲ / ▼
  if (up) spr.fillTriangle(cx - 4, cy + 2, cx + 4, cy + 2, cx, cy - 3, c);
  else spr.fillTriangle(cx - 4, cy - 2, cx + 4, cy - 2, cx, cy + 3, c);
}
// big value (36 px) with a small unit raised beside it, like "54 °C"
// compact value for the three-card home layout (cards 49 px high, 1.15.1)
static void midValue(const String& v, const String& unit, int x, int y, uint16_t col) {
  text(v, x, y, FB26, col);
  if (unit.length()) text(unit, x + 2 + textW(v, FB26), y - 4, FSB12, col);
}
static void bigValue(const String& v, const String& unit, int x, int y, uint16_t col) {
  text(v, x, y, FN36, col);
  if (unit.length()) text(unit, x + 2 + textW(v, FN36), y - 8, FSB12, col);
}
// trend line, newest sample at the right; NAN samples leave a gap. zero: scale from 0 (rates), else around the values
static void trend(const Hist& h, int sx, int sy, int sw, int sh, uint16_t col, bool zero) {
  float mn = 1e9, mx = -1e9; int n = 0;
  for (int i = 0; i < h.n; i++) if (!isnan(h.v[i])) { mn = min(mn, h.v[i]); mx = max(mx, h.v[i]); n++; }
  if (n < 2) return;
  if (zero) { mn = 0; mx = max(mx * 1.15f, 1.0f); } else { mn -= 2; mx += 2; }
  float step = sw / 39.0f, x0 = sx + (40 - h.n) * step;
  for (int i = 1; i < h.n; i++) {
    if (isnan(h.v[i - 1]) || isnan(h.v[i])) continue;
    spr.drawWideLine(x0 + (i - 1) * step, sy + sh - (h.v[i - 1] - mn) / (mx - mn) * sh,
                     x0 + i * step, sy + sh - (h.v[i] - mn) / (mx - mn) * sh, 0.7f, col);
  }
}

// cpu / gpu: big temperature, name, load %, power, trend, 0–110 °C bar; no temperature (no driver) → load big
static void drawPcCard(int x, int y, int w, int h, bool gpu) {
  const PcStat& p = gpu ? st.gpu : st.cpu;
  bool ok = gpu ? gpuFresh() : cpuFresh();
  bool hasT = ok && !isnan(p.temp), hasL = ok && !isnan(p.load);
  int warn = gpu ? S.gpuWarn : S.cpuWarn, crit = gpu ? S.gpuCrit : S.cpuCrit;
  uint16_t col = hasT ? tempColor(p.temp, warn, crit) : hasL ? SC_TEXT : SC_DIM;
  uint16_t lineCol = col == SC_TEXT || col == SC_DIM ? SC_ACC : col;
  spr.fillRoundRect(x, y, w, h, 8, SC_PANEL);
  String right;
  if (ok && !isnan(p.power)) right = String((int)roundf(p.power)) + " W";
  if (S.showLoad && hasT && hasL) right += (right.length() ? "  ·  %" : "%") + String((int)roundf(p.load));
  text(gpu ? "GPU" : "CPU", x + 8, y + 9, FB10, SC_TEXT);
  if (right.length()) text(right, x + w - 8, y + 9, FSB11, SC_TEXT, textdatum_t::middle_right);
  // second line: name on the left, details on the right (gpu fan + VRAM, cpu clock)
  String extra;
  if (ok) {
    if (gpu) {
      if (!isnan(p.fan)) extra = "fan %" + String((int)roundf(p.fan));
      if (!isnan(p.vram)) extra += (extra.length() ? " · " : "") + fmtNum(p.vram, 1) + (!isnan(p.vramTotal) ? "/" + String((int)roundf(p.vramTotal)) : String("")) + " GB";
    } else if (!isnan(p.clock)) extra = fmtNum(p.clock, 1) + " GHz";
  }
  if (h < 60) {                                    // compact (three cards on home): value, trend, bar
    if (hasT) midValue(String((int)roundf(p.temp)), "°C", x + 8, y + 30, col);
    else if (hasL) midValue(String((int)roundf(p.load)), "%", x + 8, y + 30, col);
    else midValue("--", "°C", x + 8, y + 30, SC_DIM);
    if (hasT) trend(gpu ? st.gpuT : st.cpuT, x + w - 78, y + 21, 70, 16, lineCol, false);
    else if (!ok) text(fit(waitText(), w - 90, FM9), x + w - 8, y + 30, FM9, SC_DIM, textdatum_t::middle_right);
    int bx = x + 8, bw = w - 16, by = y + h - 6;
    spr.fillRoundRect(bx, by, bw, 3, 1, SC_LINE);
    float frac = hasT ? p.temp / 110.0f : hasL ? p.load / 100.0f : -1;
    if (frac >= 0) spr.fillRoundRect(bx, by, max(3, (int)(bw * min(1.0f, frac))), 3, 1, lineCol);
    return;
  }
  String name = gpu ? S.gpuLabel : S.cpuLabel;
  if (!name.length()) name = p.name;
  if (!ok) name = waitText();
  int ew = extra.length() ? textW(extra, FM9) + 8 : 0;
  if (extra.length()) text(extra, x + w - 8, y + 20, FM9, SC_DIM, textdatum_t::middle_right);
  text(fit(name, w - 16 - ew, FM9), x + 8, y + 20, FM9, SC_DIM);
  if (hasT) bigValue(String((int)roundf(p.temp)), "°C", x + 7, y + 45, col);
  else if (hasL) { bigValue(String((int)roundf(p.load)), "%", x + 7, y + 45, col); text("sıcaklık okunamıyor", x + w - 8, y + 45, FM9, SC_DIM, textdatum_t::middle_right); }
  else bigValue("--", "°C", x + 7, y + 45, SC_DIM);
  if (hasT) trend(gpu ? st.gpuT : st.cpuT, x + w - 78, y + 30, 70, 26, lineCol, false);
  int bx = x + 8, bw = w - 16, by = y + h - 9;
  spr.fillRoundRect(bx, by, bw, 4, 2, SC_LINE);
  float frac = hasT ? p.temp / 110.0f : hasL ? p.load / 100.0f : -1;
  if (frac >= 0) spr.fillRoundRect(bx, by, max(4, (int)(bw * min(1.0f, frac))), 4, 2, lineCol);
}

// clock: HH:MM (24 h) centred, Turkish date below ("Pzt 5 Eki")
static void drawClockCard(int x, int y, int w, int h) {
  spr.fillRoundRect(x, y, w, h, 8, SC_PANEL);
  struct tm t;
  if (h < 60) {                                    // compact: time left, date right
    if (localTime(t)) {
      char b[8]; snprintf(b, sizeof b, "%02d:%02d", t.tm_hour, t.tm_min);
      text(b, x + 10, y + h / 2, FB26, SC_TEXT);
      text(String(DAY_TR[t.tm_wday]) + " " + String(t.tm_mday) + " " + MON_TR[t.tm_mon], x + w - 10, y + h / 2, FSB12, SC_SUB, textdatum_t::middle_right);
    } else { text("--:--", x + 10, y + h / 2, FB26, SC_DIM); text(fit(waitText(), w - 90, FM9), x + w - 10, y + h / 2, FM9, SC_DIM, textdatum_t::middle_right); }
    return;
  }
  if (localTime(t)) {
    char b[8]; snprintf(b, sizeof b, "%02d:%02d", t.tm_hour, t.tm_min);
    text(b, x + w / 2, y + 31, FN36, SC_TEXT, textdatum_t::middle_center);
    text(String(DAY_TR[t.tm_wday]) + " " + String(t.tm_mday) + " " + MON_TR[t.tm_mon], x + w / 2, y + 60, FSB12, SC_SUB, textdatum_t::middle_center);
  } else {
    text("--:--", x + w / 2, y + 31, FN36, SC_DIM, textdatum_t::middle_center);
    text(fit(waitText(), w - 16, FM9), x + w / 2, y + 60, FM9, SC_DIM, textdatum_t::middle_center);
  }
}

/* weather icon from the WMO code (Open-Meteo), about 30 x 30 centred at (cx, cy) */
enum WxKind : uint8_t { WX_CLEAR, WX_PARTLY, WX_CLOUDY, WX_FOG, WX_RAIN, WX_SNOW, WX_THUNDER, WX_NONE };
static uint8_t wxKind(int code) {
  if (code < 0) return WX_NONE;
  if (code == 0) return WX_CLEAR;
  if (code <= 2) return WX_PARTLY;
  if (code == 3) return WX_CLOUDY;
  if (code == 45 || code == 48) return WX_FOG;
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) return WX_SNOW;
  if (code >= 95) return WX_THUNDER;
  if (code >= 51 && code <= 82) return WX_RAIN;
  return WX_CLOUDY;
}
static const char* WX_NAME[8] = { "Açık", "Parçalı bulutlu", "Bulutlu", "Sisli", "Yağmurlu", "Karlı", "Gök gürültülü", "" };
static void cloud(int cx, int cy, uint16_t c) {   // about 26 x 17 around (cx, cy)
  spr.fillSmoothCircle(cx - 6, cy + 1, 6, c);
  spr.fillSmoothCircle(cx + 2, cy - 3, 8, c);
  spr.fillSmoothCircle(cx + 8, cy + 2, 5, c);
  spr.fillSmoothRoundRect(cx - 12, cy + 1, 25, 7, 3, c);
}
static void sun(int cx, int cy, int r, uint16_t c) {
  spr.fillSmoothCircle(cx, cy, r, c);
  for (int i = 0; i < 8; i++) { float a = i * PI / 4; spr.drawWideLine(cx + cosf(a) * (r + 3), cy + sinf(a) * (r + 3), cx + cosf(a) * (r + 6), cy + sinf(a) * (r + 6), 1.0f, c); }
}
static void wxIcon(uint8_t k, int cx, int cy) {
  const uint16_t CL = mix(SC_TEXT, SC_SUB, .6f), CD = SC_SUB;
  switch (k) {
    case WX_CLEAR: sun(cx, cy, 7, SC_SUN); break;
    case WX_PARTLY: sun(cx + 5, cy - 6, 5, SC_SUN); cloud(cx - 2, cy + 4, SC_PANEL); cloud(cx - 2, cy + 5, CL); break;
    case WX_CLOUDY: cloud(cx + 5, cy - 5, CD); cloud(cx - 2, cy + 3, CL); break;
    case WX_FOG: cloud(cx, cy - 6, CD); for (int i = 0; i < 3; i++) spr.fillSmoothRoundRect(cx - 12 + (i & 1) * 3, cy + 5 + i * 4, 21, 2, 1, CL); break;
    case WX_RAIN: cloud(cx, cy - 5, CL); for (int i = 0; i < 3; i++) spr.drawWideLine(cx - 5 + i * 6, cy + 6, cx - 8 + i * 6, cy + 13, 1.1f, SC_RAIN); break;
    case WX_SNOW: cloud(cx, cy - 5, CL); for (int i = 0; i < 3; i++) spr.fillSmoothCircle(cx - 7 + i * 7, cy + 9 + (i & 1) * 3, 2, SC_TEXT); break;
    case WX_THUNDER: cloud(cx, cy - 5, CD);
      spr.fillTriangle(cx + 2, cy + 2, cx - 5, cy + 10, cx, cy + 10, SC_SUN); spr.fillTriangle(cx + 2, cy + 8, cx - 2, cy + 8, cx - 4, cy + 16, SC_SUN); break;
    default: cloud(cx, cy, SC_LINE);
  }
}

// weather: icon, big temperature, city, condition, hi / lo, chance of rain
static void drawWeatherCard(int x, int y, int w, int h) {
  bool ok = wxFresh();
  spr.fillRoundRect(x, y, w, h, 8, SC_PANEL);
  String city = st.wx.city.length() ? st.wx.city : S.wxCity.length() ? S.wxCity : String("Hava durumu");
  String rain = ok && !isnan(st.wx.rain) ? "yağış %" + String((int)roundf(st.wx.rain)) : String("yağış -");
  text(rain, x + w - 8, y + 9, FSB11, SC_TEXT, textdatum_t::middle_right);
  text(fit(city, w - 24 - textW(rain, FSB11), FB10), x + 8, y + 9, FB10, SC_TEXT);
  uint8_t k = ok ? wxKind(st.wx.code) : (uint8_t)WX_NONE;
  if (h < 60) {                                    // compact: icon, temperature, hi / lo
    wxIcon(k, x + 22, y + 31);
    bool hasT = ok && !isnan(st.wx.temp);
    midValue(hasT ? String((int)roundf(st.wx.temp)) : String("--"), "°", x + 42, y + 31, hasT ? SC_TEXT : SC_DIM);
    auto deg = [&](float v) { return ok && !isnan(v) ? String((int)roundf(v)) + "°" : String("-"); };
    String hl = deg(st.wx.hi) + " / " + deg(st.wx.lo);
    text(ok ? hl : fit(waitText(), w - 100, FM9), x + w - 8, y + 31, ok ? FSB12 : FM9, ok ? SC_SUB : SC_DIM, textdatum_t::middle_right);
    return;
  }
  text(fit(ok ? String(WX_NAME[k]) : waitText(), w - 16, FM9), x + 8, y + 20, FM9, SC_DIM);
  wxIcon(k, x + 23, y + 47);
  bool hasT = ok && !isnan(st.wx.temp);
  bigValue(hasT ? String((int)roundf(st.wx.temp)) : String("--"), "°", x + 45, y + 47, hasT ? SC_TEXT : SC_DIM);
  auto deg = [&](float v) { return ok && !isnan(v) ? String((int)roundf(v)) + "°" : String("-"); };
  String hi = deg(st.wx.hi), lo = deg(st.wx.lo);
  int cw = max(textW(hi, FSB12), textW(lo, FSB12));
  text(hi, x + w - 8, y + 38, FSB12, SC_TEXT, textdatum_t::middle_right);
  text(lo, x + w - 8, y + 56, FSB12, SC_SUB, textdatum_t::middle_right);
  tri(x + w - 15 - cw, y + 38, true, SC_HL);
  tri(x + w - 15 - cw, y + 56, false, SC_ACC);
}

// fx: USD and EUR in TRY (2 decimals) with the change vs the previous day
static void drawFxCard(int x, int y, int w, int h) {
  bool ok = fxFresh();
  spr.fillRoundRect(x, y, w, h, 8, SC_PANEL);
  for (int i = 0; i < 2; i++) {
    int ry = h < 60 ? (i ? y + h - 13 : y + 14) : (i ? y + h - 20 : y + 20);   // compact: two tight rows
    float v = i ? st.fx.eur : st.fx.usd, chg = i ? st.fx.eurChg : st.fx.usdChg;
    text(i ? "EUR" : "USD", x + 8, ry, FB11, SC_SUB);
    bool has = ok && !isnan(v);
    String vs = has ? fmtNum(v, 2) : String("-");
    bool narrow = w < 180 || h < 60;             // half-width card on the widgets page, or three cards on home
    UFont& vf = narrow ? FB18 : FB26;
    text(vs, x + 42, ry, vf, has ? SC_TEXT : SC_DIM);
    if (has && !narrow) text("TL", x + 45 + textW(vs, vf), ry + 4, FM9, SC_DIM);
    if (ok && !isnan(chg)) {
      bool up = chg > 0.004f, down = chg < -0.004f;
      uint16_t c = up ? SC_GREEN : down ? SC_RED : SC_DIM;
      String cs = "%" + fmtNum(fabsf(chg), 2);
      text(cs, x + w - 8, ry, FSB12, c, textdatum_t::middle_right);
      if (up || down) tri(x + w - 15 - textW(cs, FSB12), ry, up, c);
    } else text("-", x + w - 8, ry, FSB12, SC_DIM, textdatum_t::middle_right);
  }
  if (!ok) text(fit(waitText(), w - 16, FM9), x + w / 2, y + h / 2, FM9, SC_DIM, textdatum_t::middle_center);
}

// net: download big (Mb/s, kB/s when small), upload, ping coloured by quality, download trend
static void rate(float mbps, String& v, String& unit) {
  unit = "Mb/s";
  if (isnan(mbps)) { v = "--"; return; }
  if (mbps < 1) { float kb = mbps * 125; unit = "kB/s"; v = kb < 10 ? fmtNum(kb, 1) : String((int)roundf(kb)); }
  else if (mbps < 10) v = fmtNum(mbps, 1);
  else if (mbps < 1000) v = String((int)roundf(mbps));
  else { v = fmtNum(mbps / 1000, 1); unit = "Gb/s"; }
}
static void drawNetCard(int x, int y, int w, int h) {
  bool ok = netFresh();
  spr.fillRoundRect(x, y, w, h, 8, SC_PANEL);
  text("AĞ", x + 8, y + 9, FB10, SC_TEXT);
  if (ok && !isnan(st.net.ping)) {
    float p = st.net.ping;
    String ps = String((int)roundf(p)) + " ms";
    text(ps, x + w - 8, y + 9, FSB11, p < 40 ? SC_GREEN : p < 100 ? SC_HL : SC_RED, textdatum_t::middle_right);
    text("ping", x + w - 12 - textW(ps, FSB11), y + 9, FM9, SC_DIM, textdatum_t::middle_right);
  } else text("ping -", x + w - 8, y + 9, FSB11, SC_DIM, textdatum_t::middle_right);
  if (h < 60) {                                    // compact: download big, upload right
    String v, u; rate(ok ? st.net.down : NAN, v, u);
    tri(x + 11, y + 30, false, SC_ACC);
    midValue(v, u, x + 18, y + 30, ok && !isnan(st.net.down) ? SC_TEXT : SC_DIM);
    if (!ok) { text(fit(waitText(), w - 110, FM9), x + w - 8, y + 30, FM9, SC_DIM, textdatum_t::middle_right); return; }
    rate(st.net.up, v, u);
    String up = v == "--" ? String("-") : v + " " + u;
    text(up, x + w - 8, y + 30, FSB12, SC_SUB, textdatum_t::middle_right);
    tri(x + w - 15 - textW(up, FSB12), y + 30, true, SC_SUB);
    return;
  }
  if (!ok) text(fit(waitText(), w - 16, FM9), x + 8, y + 20, FM9, SC_DIM);
  else { tri(x + 11, y + 20, false, SC_ACC); text("indirme", x + 18, y + 20, FM9, SC_DIM); }
  String v, u;
  rate(ok ? st.net.down : NAN, v, u);
  bigValue(v, u, x + 7, y + 43, ok && !isnan(st.net.down) ? SC_TEXT : SC_DIM);
  if (ok) trend(st.netD, x + w - 72, y + 28, 64, 28, SC_ACC, true);
  rate(ok ? st.net.up : NAN, v, u);
  String up = v == "--" ? String("-") : v + " " + u;
  tri(x + 11, y + h - 10, true, SC_SUB);
  text(up, x + 18, y + h - 10, FSB12, SC_SUB);
  text("yükleme", x + 22 + textW(up, FSB12), y + h - 10, FM9, SC_DIM);
}

// fps (1.16.0): in-game FPS of the foreground game (Windows, PresentMon), 1 % low, game name, ping, trend
static void pingText(int x, int y, int w) {          // "ping 18 ms" right-aligned, coloured like the network card
  if (netFresh() && !isnan(st.net.ping)) {
    float p = st.net.ping; String ps = String((int)roundf(p)) + " ms";
    text(ps, x + w - 8, y, FSB11, p < 40 ? SC_GREEN : p < 100 ? SC_HL : SC_RED, textdatum_t::middle_right);
    text("ping", x + w - 12 - textW(ps, FSB11), y, FM9, SC_DIM, textdatum_t::middle_right);
  } else text("ping -", x + w - 8, y, FSB11, SC_DIM, textdatum_t::middle_right);
}
static void drawFpsCard(int x, int y, int w, int h) {
  spr.fillRoundRect(x, y, w, h, 8, SC_PANEL);
  bool ok = fpsFresh(), has = ok && !isnan(st.fps.fps);
  text("FPS", x + 8, y + 9, FB10, SC_TEXT);
  pingText(x, y + 9, w);
  uint16_t col = !has ? SC_DIM : st.fps.fps < 30 ? SC_RED : st.fps.fps < 60 ? SC_HL : SC_TEXT;
  String v = has ? String((int)roundf(st.fps.fps)) : String("--");
  String low = has && !isnan(st.fps.low) ? "1% " + String((int)roundf(st.fps.low)) : String("");
  String note = has ? st.fps.app : ok ? String("Oyun yok") : String("FPS verisi yok");
  if (h < 60) {                                   // compact (three cards on home)
    midValue(v, has ? "fps" : "", x + 8, y + 30, col);
    int lx = x + w - 8;
    if (low.length()) { text(low, lx, y + 30, FSB12, SC_SUB, textdatum_t::middle_right); lx -= textW(low, FSB12) + 8; }
    int vx = x + 14 + textW(v, FB26) + (has ? textW("fps", FSB12) + 4 : 0);
    if (lx - vx > 20) text(fit(note, lx - vx, FM9), lx, y + 31, FM9, SC_DIM, textdatum_t::middle_right);
    return;
  }
  text(fit(note, w - 16 - (low.length() ? textW(low, FM9) + 8 : 0), FM9), x + 8, y + 20, FM9, SC_DIM);
  if (low.length()) text(low, x + w - 8, y + 20, FM9, SC_SUB, textdatum_t::middle_right);
  bigValue(v, has ? "fps" : "", x + 7, y + 45, col);
  if (has) trend(st.fpsH, x + w - 72, y + 30, 64, 26, SC_ACC, true);
}
// 1.19.0 memory: used GB big, installed total, free, % in use, trend of % (wide card for the Kartlar page)
static void drawRamCard(int x, int y, int w, int h) {
  spr.fillRoundRect(x, y, w, h, 8, SC_PANEL);
  bool ok = ramFresh() && !isnan(st.ram.used) && st.ram.total > 0;
  float pct = ok ? st.ram.used / st.ram.total * 100 : NAN;
  uint16_t col = !ok ? SC_DIM : pct > 90 ? SC_RED : pct > 75 ? SC_HL : SC_TEXT, lc = col == SC_TEXT || col == SC_DIM ? SC_ACC : col;
  text("RAM", x + 8, y + 9, FB10, SC_TEXT);
  if (ok) text("%" + String((int)roundf(pct)), x + w - 8, y + 9, FSB11, SC_TEXT, textdatum_t::middle_right);
  text(ok ? "boş " + fmtNum(st.ram.total - st.ram.used, 1) + " GB" : waitText(), x + 8, y + 20, FM9, SC_DIM);
  if (ok) text("/ " + String((int)roundf(st.ram.total)) + " GB", x + w - 8, y + 20, FM9, SC_SUB, textdatum_t::middle_right);
  bigValue(ok ? fmtNum(st.ram.used, 1) : String("--"), "GB", x + 7, y + 45, col);
  if (ok) trend(st.ramH, x + w - 72, y + 30, 64, 26, lc, false);
  int bx = x + 8, bw = w - 16, by = y + h - 9;
  spr.fillRoundRect(bx, by, bw, 4, 2, SC_LINE);
  if (ok) spr.fillRoundRect(bx, by, max(4, (int)(bw * min(1.0f, pct / 100))), 4, 2, lc);
}
// 1.19.0 home: four narrow cards (91 px) right of the animation. Label + one detail on top, the value, one line
// under it (CPU / GPU: watts), a bar at the bottom.
static void narrowBar(int x, int y, int w, int h, float frac, uint16_t col) {
  int bx = x + 8, bw = w - 16, by = y + h - 8;
  spr.fillRoundRect(bx, by, bw, 4, 2, SC_LINE);
  if (frac >= 0) spr.fillRoundRect(bx, by, max(4, (int)(bw * min(1.0f, frac))), 4, 2, col);
}
// 1.20.4: small texts on these cards are 14 px bold in the full text colour (black on white, white on black)
static String shortWait() { return companionOn() ? "Bekleniyor" : "Bağlı değil"; }
static void narrowDetail(const String& s, const char* label, int x, int y, int w, uint16_t col) {   // right of the label; a long one in 12 px
  UFont& f = textW(s, FB14) + textW(label, FB14) + 6 > w - 16 ? FSB12 : FB14;
  text(s, x + w - 8, y + 10, f, col, textdatum_t::middle_right);
}
static void drawNarrowCard(uint8_t wdg, int x, int y, int w, int h) {
  spr.fillRoundRect(x, y, w, h, 8, SC_PANEL);
  const int vy = y + 32, sy = y + 57;   // 1.20.5: room for the comma of "18,7" above the line under it
  switch (wdg) {
    case W_CPU: case W_GPU: {
      bool gpu = wdg == W_GPU; const PcStat& p = gpu ? st.gpu : st.cpu; bool ok = gpu ? gpuFresh() : cpuFresh();
      bool hasT = ok && !isnan(p.temp), hasL = ok && !isnan(p.load);
      uint16_t col = hasT ? tempColor(p.temp, gpu ? S.gpuWarn : S.cpuWarn, gpu ? S.gpuCrit : S.cpuCrit) : hasL ? SC_TEXT : SC_DIM;
      uint16_t lc = col == SC_TEXT || col == SC_DIM ? SC_ACC : col;
      text(gpu ? "GPU" : "CPU", x + 8, y + 10, FB14, SC_TEXT);
      if (hasL && (hasT ? S.showLoad : true)) text("%" + String((int)roundf(p.load)), x + w - 8, y + 10, FB14, SC_TEXT, textdatum_t::middle_right);
      if (hasT) midValue(String((int)roundf(p.temp)), "°C", x + 8, vy, col);
      else midValue(hasL ? String((int)roundf(p.load)) : String("--"), hasL ? "%" : "°C", x + 8, vy, col);
      if (ok && !isnan(p.power)) text(String((int)roundf(p.power)) + " W", x + 8, sy, FB14, SC_TEXT);
      else text(fit(ok ? String("- W") : shortWait(), w - 16, FB14), x + 8, sy, FB14, SC_TEXT);
      narrowBar(x, y, w, h, hasT ? p.temp / 110.0f : hasL ? p.load / 100.0f : -1, lc);
      break; }
    case W_FPS: {
      bool ok = fpsFresh(), has = ok && !isnan(st.fps.fps);
      text("FPS", x + 8, y + 10, FB14, SC_TEXT);
      if (netFresh() && !isnan(st.net.ping)) { float pg = st.net.ping; narrowDetail(String((int)roundf(pg)) + " ms", "FPS", x, y, w, pg < 100 ? SC_TEXT : SC_RED); }
      uint16_t col = !has ? SC_DIM : st.fps.fps < 30 ? SC_RED : st.fps.fps < 60 ? SC_HL : SC_TEXT;
      midValue(has ? String((int)roundf(st.fps.fps)) : String("--"), has ? "fps" : "", x + 8, vy, col);
      if (has && !isnan(st.fps.low)) text("1% " + String((int)roundf(st.fps.low)), x + 8, sy, FB14, SC_TEXT);
      else text(fit(ok ? String("Oyun yok") : String("Veri yok"), w - 16, FB14), x + 8, sy, FB14, SC_TEXT);
      narrowBar(x, y, w, h, has ? st.fps.fps / 240.0f : -1, SC_ACC);
      break; }
    case W_RAM: {
      bool ok = ramFresh() && !isnan(st.ram.used) && st.ram.total > 0;
      float pct = ok ? st.ram.used / st.ram.total * 100 : NAN;
      uint16_t col = !ok ? SC_DIM : pct > 90 ? SC_RED : pct > 75 ? SC_HL : SC_TEXT;
      text("RAM", x + 8, y + 10, FB14, SC_TEXT);
      if (ok) text("%" + String((int)roundf(pct)), x + w - 8, y + 10, FB14, SC_TEXT, textdatum_t::middle_right);
      midValue(ok ? fmtNum(st.ram.used, 1) : String("--"), "GB", x + 8, vy, col);
      if (ok) text("/ " + String((int)roundf(st.ram.total)) + " GB", x + 8, sy, FB14, SC_TEXT);
      else text(fit(shortWait(), w - 16, FB14), x + 8, sy, FB14, SC_TEXT);
      narrowBar(x, y, w, h, ok ? pct / 100 : -1, col == SC_TEXT || col == SC_DIM ? SC_ACC : col);
      break; }
    case W_CLOCK: {
      struct tm t;
      if (localTime(t)) {
        char b[8]; snprintf(b, sizeof b, "%02d:%02d", t.tm_hour, t.tm_min);
        text(b, x + w / 2, y + 31, FB26, SC_TEXT, textdatum_t::middle_center);
        text(String(DAY_TR[t.tm_wday]) + " " + String(t.tm_mday) + " " + MON_TR[t.tm_mon], x + w / 2, y + 56, FB14, SC_TEXT, textdatum_t::middle_center);
      } else { text("--:--", x + w / 2, y + 31, FB26, SC_DIM, textdatum_t::middle_center); text(fit(shortWait(), w - 12, FB14), x + w / 2, y + 56, FB14, SC_TEXT, textdatum_t::middle_center); }
      break; }
    case W_WEATHER: {
      bool ok = wxFresh(); String city = st.wx.city.length() ? st.wx.city : S.wxCity;
      text(fit(city.length() ? city : String("Hava"), w - 16, FB14), x + 8, y + 10, FB14, SC_TEXT);
      bool hasT = ok && !isnan(st.wx.temp);
      midValue(hasT ? String((int)roundf(st.wx.temp)) : String("--"), "°", x + 8, vy, hasT ? SC_TEXT : SC_DIM);
      if (ok && !isnan(st.wx.hi) && !isnan(st.wx.lo)) text(String((int)roundf(st.wx.hi)) + "° / " + String((int)roundf(st.wx.lo)) + "°", x + 8, sy, FB14, SC_TEXT);
      else text(fit(ok ? String("-") : shortWait(), w - 16, FB14), x + 8, sy, FB14, SC_TEXT);
      break; }
    case W_FX: {
      bool ok = fxFresh();
      text("USD", x + 8, y + 22, FSB12, SC_TEXT); text(ok && !isnan(st.fx.usd) ? fmtNum(st.fx.usd, 2) : String("-"), x + w - 8, y + 23, FB18, ok ? SC_TEXT : SC_DIM, textdatum_t::middle_right);
      text("EUR", x + 8, y + h - 22, FSB12, SC_TEXT); text(ok && !isnan(st.fx.eur) ? fmtNum(st.fx.eur, 2) : String("-"), x + w - 8, y + h - 21, FB18, ok ? SC_TEXT : SC_DIM, textdatum_t::middle_right);
      break; }
    case W_NET: {
      bool ok = netFresh();
      text("AĞ", x + 8, y + 10, FB14, SC_TEXT);
      if (ok && !isnan(st.net.ping)) { float pg = st.net.ping; narrowDetail(String((int)roundf(pg)) + " ms", "AĞ", x, y, w, pg < 100 ? SC_TEXT : SC_RED); }
      float d = ok ? st.net.down : NAN;
      midValue(isnan(d) ? String("--") : d < 10 ? fmtNum(d, 1) : String((int)roundf(d)), "Mb/s", x + 8, vy, isnan(d) ? SC_DIM : SC_TEXT);
      if (ok && !isnan(st.net.up)) text("yük. " + (st.net.up < 10 ? fmtNum(st.net.up, 1) : String((int)roundf(st.net.up))), x + 8, sy, FB14, SC_TEXT);
      break; }
  }
}
static void drawCard(uint8_t wdg, int x, int y, int w, int h) {
  if (w < 120) { drawNarrowCard(wdg, x, y, w, h); return; }   // 1.19.0 home 2 x 2
  switch (wdg) {
    case W_RAM: drawRamCard(x, y, w, h); break;
    case W_GPU: drawPcCard(x, y, w, h, true); break;
    case W_CLOCK: drawClockCard(x, y, w, h); break;
    case W_WEATHER: drawWeatherCard(x, y, w, h); break;
    case W_FX: drawFxCard(x, y, w, h); break;
    case W_NET: drawNetCard(x, y, w, h); break;
    case W_FPS: drawFpsCard(x, y, w, h); break;
    default: drawPcCard(x, y, w, h, false);
  }
}

// 1.22.0: a custom frame at another size than its square (an older 128 px file on the clock home, a 160 px one beside the
// cards): bilinear, one row at a time. RGB565 is spread to 32 bits so the three channels are blended together.
static void drawScaled(const uint16_t* px, int sw, int x, int y, int w) {
  static uint16_t row[160];
  if (w > 160) return;
  auto ex = [](uint32_t c) { return (c | c << 16) & 0x07E0F81Fu; };
  auto lerp = [](uint32_t a, uint32_t b, uint32_t t) { return ((a * (32 - t) + b * t) >> 5) & 0x07E0F81Fu; };
  auto at = [&](int i, int& a, int& b, uint32_t& t) {
    int f = max(0, ((2 * i + 1) * sw * 32) / (2 * w) - 16); a = min(f >> 5, sw - 1); b = min(a + 1, sw - 1); t = f & 31;
  };
  for (int j = 0; j < w; j++) {
    int y0, y1; uint32_t ty; at(j, y0, y1, ty);
    const uint16_t *r0 = px + y0 * sw, *r1 = px + y1 * sw;
    for (int i = 0; i < w; i++) {
      int x0, x1; uint32_t tx; at(i, x0, x1, tx);
      uint32_t c = lerp(lerp(ex(r0[x0]), ex(r0[x1]), tx), lerp(ex(r1[x0]), ex(r1[x1]), tx), ty);
      row[i] = c | c >> 16;
    }
    spr.pushImage(x, y + j, w, 1, (const lgfx::rgb565_t*)row);
  }
}
int animShown = -1;                                // custom animation: frame last drawn (1.20.0)
static void drawAnim(int x, int y, int w, int h, uint32_t t) {
  if (ecoActive && ecoAnimFps == 0 && homeFrameShown) return;
  if (ecoActive && ecoAnimFps > 0) { uint32_t gap = 1000 / ecoAnimFps; t -= t % gap; }
  uint16_t c = S.animColor;
  spr.fillRoundRect(x, y, w, h, 8, SC_PANEL);
  spr.setClipRect(x, y, w, h);
  int mx = x + w / 2, my = y + h / 2; float s = t / 1000.0f;
  const float k = w / 128.0f;                      // 1.22.0: drawn for 128 px, larger on the clock home
  switch (S.animKind) {
    case A_FAN: {
      float cpu = cpuFresh() && !isnan(st.cpu.temp) ? st.cpu.temp : 45;
      float speed = 0.6f + max(0.0f, cpu - 35) / 25;
      float ang = s * speed * TWO_PI;
      spr.fillArc(mx, my, 50 * k, 52 * k, 0, 360, SC_LINE);
      for (int b = 0; b < 5; b++) {
        float a0 = ang + b * TWO_PI / 5;
        float px[18], py[18]; int n = 0;
        float c1x = mx + cosf(a0 - .5f) * 44 * k, c1y = my + sinf(a0 - .5f) * 44 * k;
        float p2x = mx + cosf(a0 + .35f) * 46 * k, p2y = my + sinf(a0 + .35f) * 46 * k;
        float c2x = mx + cosf(a0 + .2f) * 22 * k, c2y = my + sinf(a0 + .2f) * 22 * k;
        for (int i = 0; i <= 8; i++) { float u = i / 8.0f, v = 1 - u; px[n] = v*v*mx + 2*v*u*c1x + u*u*p2x; py[n++] = v*v*my + 2*v*u*c1y + u*u*p2y; }
        for (int i = 1; i <= 8; i++) { float u = i / 8.0f, v = 1 - u; px[n] = v*v*p2x + 2*v*u*c2x + u*u*mx; py[n++] = v*v*p2y + 2*v*u*c2y + u*u*my; }
        for (int i = 1; i < n - 1; i++) spr.fillTriangle(px[0], py[0], px[i], py[i], px[i + 1], py[i + 1], c);
      }
      spr.fillSmoothCircle(mx, my, 11 * k, SC_BG);
      spr.fillArc(mx, my, 10 * k, 12 * k, 0, 360, c);
      break; }
    case A_RADAR: {
      for (int r : { 18, 34, 50 }) spr.drawCircle(mx, my, r * k, SC_LINE);
      spr.drawFastHLine(mx - 54 * k, my, 108 * k, SC_LINE); spr.drawFastVLine(mx, my - 54 * k, 108 * k, SC_LINE);
      float a = fmodf(s * 1.6f, TWO_PI), deg = a * RAD_TO_DEG;
      for (int i = 17; i >= 0; i--) spr.fillArc(mx, my, 0, 50 * k, deg - (i + 1) * 2.865f, deg - i * 2.865f, mix(c, SC_PANEL, (1 - i / 18.0f) * .5f));
      spr.drawWideLine(mx, my, mx + cosf(a) * 50 * k, my + sinf(a) * 50 * k, 1.0f, c);
      const float bl[3][2] = { { .7f, 24 }, { 2.4f, 40 }, { 4.1f, 30 } };
      for (auto& b : bl) {
        float d = fmodf(a - b[0] + TWO_PI * 2, TWO_PI), al = max(0.0f, 1 - d / 3);
        if (al > 0) spr.fillSmoothCircle(mx + cosf(b[0]) * b[1] * k, my + sinf(b[0]) * b[1] * k, 3 * k, mix(c, SC_PANEL, al));
      }
      break; }
    case A_PULSE: {
      for (int i = 0; i < 3; i++) {
        float p = fmodf(s * .6f + i / 3.0f, 1), r = (10 + p * 48) * k, lw = 3 * (1 - p) + 1;
        spr.fillArc(mx, my, r - lw / 2, r + lw / 2, 0, 360, mix(c, SC_PANEL, 1 - p));
      }
      spr.fillSmoothCircle(mx, my, (9 + 2 * sinf(s * 6)) * k, c);
      break; }
    case A_EQ: {
      float bw = (w - 28) / 9.0f;
      for (int i = 0; i < 9; i++) {
        float v = .25f + .75f * fabsf(sinf(s * (1.3f + i * .37f) + i * 1.7f) * cosf(s * .7f + i));
        int bh = v * (h - 36);
        spr.fillRoundRect(x + 14 + i * bw + 2, y + h - 16 - bh, bw - 4, bh, 2, mix(c, SC_PANEL, .35f + .65f * v));
      }
      break; }
    case A_CUSTOM:
      if (Anim& A = themeAnim(lightTheme); A.frames) {
        int f = animIndex(A, t, &A == &anim ? S.animFps : A.fps);   // the dark slot follows the speed setting
        const uint16_t* px = animFrame(A, f); animShown = f;
        if (px && A.w == w) spr.pushImage(x, y, w, h, (const lgfx::rgb565_t*)px);
        else if (px) drawScaled(px, A.w, x, y, w);
      } else text("Animasyon yüklenmedi", mx, my, FM10, SC_DIM, textdatum_t::middle_center);
      break;
    default:
      text("Animasyon kapalı", mx, my, FM10, SC_DIM, textdatum_t::middle_center);
  }
  spr.clearClipRect();
}

// widgets page: 1 = full screen, 2 = stacked, 3 = wide top + two below, 4 = 2×2 (same rects as the settings preview)
static void drawWidgets() {
  static const int16_t RF[4] = { 2, 15, 316, 153 }, RT[4] = { 2, 15, 316, 76 }, RB[4] = { 2, 93, 316, 75 },
    RTL[4] = { 2, 15, 157, 76 }, RTR[4] = { 161, 15, 157, 76 }, RBL[4] = { 2, 93, 157, 75 }, RBR[4] = { 161, 93, 157, 75 };
  const int16_t* L1[1] = { RF }; const int16_t* L2[2] = { RT, RB }; const int16_t* L3[3] = { RT, RBL, RBR }; const int16_t* L4[4] = { RTL, RTR, RBL, RBR };
  uint8_t n = constrain(S.wcount, 1, 4);
  const int16_t* const* L = n == 1 ? L1 : n == 2 ? L2 : n == 3 ? L3 : L4;
  for (uint8_t i = 0; i < n; i++) {
    const int16_t* r = L[i];
    if (r[3] > 100) { spr.fillRoundRect(r[0], r[1], r[2], r[3], 8, SC_PANEL); drawCard(S.wcards[i], r[0], r[1] + (r[3] - 76) / 2, r[2], 76); }   // single card: centred
    else drawCard(S.wcards[i], r[0], r[1], r[2], r[3]);
  }
}

// 1.19.0 home: the animation full height on the left (its 128 x 128 picture centred), four cards 2 x 2 on the right
// (CPU | GPU over FPS | RAM by default); the A / B shortcut rows are gone
static const int16_t HOME_CARD[4][4] = { { 132, 15, 91, 76 }, { 227, 15, 91, 76 }, { 132, 93, 91, 75 }, { 227, 93, 91, 75 } };
static const int HOME_ANIM_Y = 21;                 // 2 + (166 - 128) / 2
static void homeCardRect(int i, int& y, int& h) { y = HOME_CARD[i][1]; h = HOME_CARD[i][3]; }
// 1.20.0: the usual home is a big clock beside the picture; the 2 x 2 cards are the other layout and the game view
static bool homeCards() { return !S.homeClock || (S.gameCards && gameOn()); }
// 1.22.0: beside the clock the picture is 160 x 160 (128 before); the status row and both keys moved left of it
static int homeAnimX() { return homeCards() ? 2 : 158; }
static int homeAnimY() { return homeCards() ? HOME_ANIM_Y : 5; }
static int homeAnimW() { return homeCards() ? 128 : 160; }
// what A and B do, right above the keys: the press; without one, hold and turn
static String keyLabel(int b, uint8_t page) {
  int k = b ? KEY_B : KEY_A;
  if (S.keyN[k]) {
    const String& id = S.keys[k][0];
    if (App* a = appById(id)) return a->name;
    if (uint8_t pg = quickPage(id)) return quickPageName(pg);
    uint8_t t = quickToggle(id);
    if (t == QA_PLAY) return media.playing ? "Duraklat" : "Oynat";
    if (page == K_HOME && quickToggleOff(t)) return t == QA_MIC ? "Mikrofon" : "Ses";   // 1.22.0: red already says it is off
    if (t) return quickToggleName(t);
  }
  if (page == K_MEDIA) return b ? "Sonraki" : "Önceki";
  const String& id = S.keys[b ? KEY_B_TURN : KEY_A_TURN][0];
  if (!S.keyN[b ? KEY_B_TURN : KEY_A_TURN]) return "";
  if (page == K_HOME) return id == "__tvol" ? "Ses" : id == "__tbright" ? "Parlaklık" : id == "__ttrack" ? "Şarkı" : "tut + çevir";   // 1.22.0: two keys in 152 px
  return id == "__tvol" ? "tut + çevir: ses" : id == "__tbright" ? "tut + çevir: parlaklık" : id == "__ttrack" ? "tut + çevir: şarkı" : "tut + çevir";
}
static void drawKeyStrip(uint8_t page) {
  // 1.22.0: beside the picture B sits right after A; a short label leaves its room to the other one
  const bool side = page == K_HOME; int room[2] = { 132, 132 }, bx = 302;
  if (side) {
    String la = keyLabel(0, page), lb = keyLabel(1, page);
    int wa = la.length() ? textW(la, FSB12) : 0, wb = lb.length() ? textW(lb, FSB12) : 0;
    if (!wa) bx = 2;
    const int all = wa && wb ? 104 : 132;           // 152 - two 20 px badges - 8 px between
    room[0] = min(wa, max(all / 2, all - wb)); room[1] = min(wb, max(all / 2, all - room[0]));
    if (wa) bx = 2 + 20 + room[0] + 8;
  }
  for (int b = 0; b < 2; b++) {
    int k = b ? KEY_B : KEY_A; uint8_t t = S.keyN[k] ? quickToggle(S.keys[k][0]) : 0; bool off = quickToggleOff(t) || (t == QA_GAME && gameOn());
    String l = keyLabel(b, page); if (!l.length()) continue;
    int x = b ? bx : 2; bool right = b && !side;
    spr.fillRoundRect(x, 151, 16, 16, 4, SC_TEXT); text(b ? "B" : "A", x + 8, 159, FB11, SC_BG, textdatum_t::middle_center);
    text(fit(l, room[b], FSB12), right ? 296 : x + (side ? 20 : 22), 159, FSB12, off ? (t == QA_GAME ? SC_GREEN : SC_RED) : SC_TEXT, right ? textdatum_t::middle_right : textdatum_t::middle_left);
  }
}
static void gPlay(int cx, int cy, int s, uint16_t c);
static void drawHomeClock() {                     // x 2..154, y 16..146
  struct tm t; bool ok = localTime(t);
  spr.fillRect(2, 16, 152, 130, SC_BG);
  char b[8] = "--:--"; if (ok) snprintf(b, sizeof b, "%02d:%02d", t.tm_hour, t.tm_min);
  text(b, 3, 56, FN50, ok ? SC_TEXT : SC_DIM);
  if (ok) text(String(t.tm_mday) + " " + MON_TR[t.tm_mon] + " " + DAY_TR[t.tm_wday], 6, 98, FB18, SC_SUB);
  bool song = companionOn() && media.stamp && millis() - media.stamp < 6000 && media.playing && media.title.length();
  if (song) { gPlay(12, 128, 10, SC_ACC); text(fit(media.title, 128, FSB12), 24, 128, FSB12, SC_TEXT); }
  else if (wxFresh() && !isnan(st.wx.temp)) text(fit(String((int)roundf(st.wx.temp)) + "° " + (st.wx.city.length() ? st.wx.city : S.wxCity), 146, FSB12), 6, 128, FSB12, SC_TEXT);
}
static void drawHome() {
  if (!homeCards()) {
    drawHomeClock();
    if (!(ecoActive && ecoAnimFps == 0 && homeFrameShown)) spr.fillRoundRect(homeAnimX(), homeAnimY(), homeAnimW(), homeAnimW(), 8, SC_PANEL);
    drawAnim(homeAnimX(), homeAnimY(), homeAnimW(), homeAnimW(), millis());
    drawKeyStrip(K_HOME);
    return;
  }
  if (!(ecoActive && ecoAnimFps == 0 && homeFrameShown)) spr.fillRoundRect(2, 2, 128, 166, 8, SC_PANEL);
  drawAnim(2, HOME_ANIM_Y, 128, 128, millis());
  for (int i = 0; i < 4; i++) drawCard(S.cards[i], HOME_CARD[i][0], HOME_CARD[i][1], HOME_CARD[i][2], HOME_CARD[i][3]);
}

// Keep periodic eco updates inside their own LCD regions.
static void pushRegion(int x, int y, int w, int h) {
  lcd.setClipRect(x, y, w, h); spr.pushSprite(0, 0); lcd.clearClipRect();
}
static void renderEcoAnim(uint32_t now) {
  if (ecoAnimFps <= 0) return;
  { int ax = homeAnimX(), ay = homeAnimY(), aw = homeAnimW(); drawAnim(ax, ay, aw, aw, now); pushRegion(ax, ay, aw, aw); }
}
// 1.20.0: only the animation is due → draw and send its square, not the whole screen; a GIF frame that is
// still the current one is not sent again
static void renderHomeAnim(uint32_t now) {
  if (S.animKind == A_CUSTOM) {
    Anim& A = themeAnim(lightTheme);
    if (!A.frames || animIndex(A, now, &A == &anim ? S.animFps : A.fps) == animShown) return;
  }
  { int ax = homeAnimX(), ay = homeAnimY(), aw = homeAnimW(); drawAnim(ax, ay, aw, aw, now); pushRegion(ax, ay, aw, aw); }
}
static void renderEcoClock() {
  if (items.empty() || mailActive() || panelOn) return;
  if (homeShown() && !homeCards()) { drawHomeClock(); pushRegion(2, 16, 152, 130); return; }
  { int sx = homeShown() ? 134 : 2; drawStatusClock(sx); pushRegion(sx, 0, 78, 14); }   // the time in the status row (1.15.2: every screen)
  if (homeShown()) {
    for (int i = 0; i < 4; i++) if (S.cards[i] == W_CLOCK) { const int16_t* r = HOME_CARD[i]; drawCard(W_CLOCK, r[0], r[1], r[2], r[3]); pushRegion(r[0], r[1], r[2], r[3]); }
  } else if (shownKind() == K_WIDGETS) {
    // drawWidgets shares the layout; only clock rectangles reach the LCD.
    drawWidgets();
    static const int16_t r[4][4] = { {2,15,157,76}, {161,15,157,76}, {2,93,157,75}, {161,93,157,75} };
    for (int i = 0; i < S.wcount; i++) if (S.wcards[i] == W_CLOCK) {
      if (S.wcount == 1) pushRegion(2, 15, 316, 153);
      else if (S.wcount == 2) pushRegion(2, i ? 93 : 15, 316, i ? 75 : 76);
      else if (S.wcount == 3 && i == 0) pushRegion(2, 15, 316, 76);
      else { int k = S.wcount == 3 ? i + 1 : i; pushRegion(r[k][0], r[k][1], r[k][2], r[k][3]); }
    }
  }
}


/* ---------- media & system pages ---------- */
uint8_t adjust = 0;            // 0 off · media: 1 volume · system: 1 volume, 2 brightness
uint32_t adjustAt = 0;
int8_t keyFlash = 0; uint8_t keyFlashWhat = 0; uint32_t keyFlashAt = 0;   // feedback when only media keys are available
uint32_t mediaFlashAt = 0; const char* mediaFlashAct = "";

static bool mediaLive() { return companionOn() && media.stamp && millis() - media.stamp < 6000; }
static bool sysLive() { return companionOn() && sysSt.stamp && millis() - sysSt.stamp < 12000; }

static const char* PLAYER_IDS[3] = { "spotify", "music", "ytmusic" };
static const char* PLAYER_NAMES[3] = { "Spotify", "Apple Music", "YouTube Music" };
static uint16_t playerColor(const String& p) {
  if (p == "spotify") return C(0x1DB954);
  if (p == "music") return C(0xFA2D48);
  if (p == "ytmusic") return C(0xFF2D2D);
  return MEDIA_COL;
}

static uint16_t itemColor(const Item& it) {
  switch (it.kind) {
    case K_HOME: return HOME_COL;
    case K_MEDIA: return mediaLive() && media.player.length() ? playerColor(media.player) : MEDIA_COL;
    case K_SYS: return SYS_COL;
    case K_WIDGETS: return WIDG_COL;
    case K_CONN: return CONN_COL;
    default: return it.app->color;
  }
}

// --- vector glyphs ---
static void gPlay(int cx, int cy, int s, uint16_t c) { spr.fillTriangle(cx - s * 2 / 5, cy - s / 2, cx - s * 2 / 5, cy + s / 2, cx + s / 2, cy, c); }
static void gPause(int cx, int cy, int s, uint16_t c) { int w = max(2, s / 3); spr.fillRoundRect(cx - s / 2, cy - s / 2, w, s, 1, c); spr.fillRoundRect(cx + s / 2 - w, cy - s / 2, w, s, 1, c); }
static void gSkip(int cx, int cy, int s, uint16_t c, bool fwd) {
  int d = fwd ? 1 : -1, h = s / 2;
  spr.fillTriangle(cx - d * h, cy - h, cx - d * h, cy + h, cx, cy, c);
  spr.fillTriangle(cx, cy - h, cx, cy + h, cx + d * h, cy, c);
  spr.fillRect(fwd ? cx + h : cx - h - 2, cy - h, 2, s, c);
}
static void gSpeaker(int cx, int cy, uint16_t c, bool muted, int level) {
  spr.fillRect(cx - 9, cy - 3, 4, 7, c);
  spr.fillTriangle(cx - 6, cy, cx - 1, cy - 7, cx - 1, cy + 7, c);
  spr.fillRect(cx - 6, cy - 3, 5, 7, c);
  if (muted) { spr.drawWideLine(cx + 2, cy - 4, cx + 9, cy + 4, 1.2f, SC_RED); spr.drawWideLine(cx + 2, cy + 4, cx + 9, cy - 4, 1.2f, SC_RED); return; }
  if (level != 0) spr.drawArc(cx, cy, 5, 4, -45, 45, c);
  if (level > 33 || level < 0) spr.drawArc(cx, cy, 9, 8, -50, 50, c);
}
static void gSun(int cx, int cy, uint16_t c) {
  spr.fillSmoothCircle(cx, cy, 4, c);
  for (int i = 0; i < 8; i++) { float a = i * PI / 4; spr.drawWideLine(cx + cosf(a) * 7, cy + sinf(a) * 7, cx + cosf(a) * 10, cy + sinf(a) * 10, 0.9f, c); }
}
static String mmss(float s) { int t = max(0, (int)s); char b[12]; snprintf(b, sizeof b, "%d:%02d", t / 60, t % 60); return b; }

// 64 x 64 cover enlarged to n x n (bilinear)
static void drawCover(const uint16_t* px, int x0, int y0, int n) {
  for (int y = 0; y < n; y++) {
    int sy = y * 63 * 256 / (n - 1), iy = min(sy >> 8, 62), fy = sy - (iy << 8);
    for (int x = 0; x < n; x++) {
      int sx = x * 63 * 256 / (n - 1), ix = min(sx >> 8, 62), fx = sx - (ix << 8);
      const uint16_t* p = px + iy * 64 + ix; uint32_t r = 0, g = 0, b = 0;
      const uint16_t c[4] = { p[0], p[1], p[64], p[65] };
      const uint32_t w[4] = { (uint32_t)((256 - fx) * (256 - fy)), (uint32_t)(fx * (256 - fy)), (uint32_t)((256 - fx) * fy), (uint32_t)(fx * fy) };
      for (int k = 0; k < 4; k++) { r += (c[k] >> 11) * w[k]; g += ((c[k] >> 5) & 63) * w[k]; b += (c[k] & 31) * w[k]; }
      spr.drawPixel(x0 + x, y0 + y, (uint16_t)((r >> 16) << 11 | (g >> 16) << 5 | (b >> 16)));
    }
  }
}
// 1.20.0: big cover, the song, the progress bar and what A / B do; volume and player come with their own notes
static void drawMedia() {
  bool live = mediaLive(), has = live && media.title.length(), cover = has && media.hasArt;
  uint32_t now = millis();
  int pi = -1; for (int i = 0; i < 3; i++) if (live && media.player == PLAYER_IDS[i]) pi = i;
  uint16_t pc = pi >= 0 ? playerColor(media.player) : MEDIA_COL;
  if (cover) drawCover((const uint16_t*)media.art, 2, 17, 96);
  else { spr.fillRoundRect(2, 17, 96, 96, 8, SC_PANEL); blendMask(lineIcon("music")->a34, 38, 50, 65, pc, SC_PANEL); }
  const int tx = 108, tw = 208;
  String from = pi >= 0 ? String(PLAYER_NAMES[pi]) : live && media.name.length() ? media.name : String("Medya");
  if (mediaTarget != "auto") from += " · sabit";
  text(fit(from, tw, FSB11), tx, 27, FSB11, pc);
  text(fit(has ? media.title : live ? String("Çalan bir şey yok") : String("Medya tuşları"), tw, FB18), tx, 51, FB18, SC_TEXT);
  text(fit(has ? media.artist : live ? String("Bir müzik uygulaması aç") : companionOn() ? String("Bilgi bekleniyor…") : String("Masaüstü uygulaması kapalı"), tw, FSB12), tx, 73, FSB12, SC_SUB);
  bool playing = live && media.playing, fl = now - mediaFlashAt < 250;
  spr.fillSmoothCircle(tx + 11, 99, 11, fl ? SC_TEXT : pc);
  if (playing) gPause(tx + 11, 99, 9, onColor(pc)); else gPlay(tx + 12, 99, 10, onColor(pc));
  text(playing ? "bas: duraklat" : "bas: oynat", tx + 30, 99, FM10, SC_SUB);
  if (live && media.dur > 0) {
    float pos = constrain(media.pos + (media.playing ? (now - media.posAt) / 1000.0f : 0), 0.0f, (float)media.dur);
    spr.fillRoundRect(2, 122, 316, 5, 2, SC_LINE);
    spr.fillRoundRect(2, 122, max(5, (int)(316 * pos / media.dur)), 5, 2, pc);
    text(mmss(pos), 2, 137, FM10, SC_SUB); text(mmss(media.dur), 318, 137, FM10, SC_SUB, textdatum_t::middle_right);
  }
  drawKeyStrip(K_MEDIA);
}

static void gMic(int cx, int cy, uint16_t c, bool muted) {
  spr.fillRoundRect(cx - 3, cy - 9, 7, 11, 3, c);                 // capsule
  spr.drawArc(cx, cy - 2, 7, 6, 0, 180, c);                       // holder
  spr.drawFastVLine(cx, cy + 5, 3, c); spr.drawFastHLine(cx - 3, cy + 8, 7, c);
  if (muted) spr.drawWideLine(cx - 8, cy - 9, cx + 8, cy + 8, 1.3f, SC_RED);
}

static void sysRow(int y, int h, bool vol, bool focus, bool panel = false) {
  bool live = sysLive() && (vol ? sysSt.vol >= 0 : sysSt.bright >= 0);
  int v = vol ? sysSt.vol : sysSt.bright;
  bool muted = vol && live && sysSt.mute;
  int cy = panel ? y + h / 2 + 1 : y + h * 5 / 8;                  // number / bar line; the panel rows are lower: label above the bar
  spr.fillRoundRect(2, y, 316, h, 8, focus ? mix(SC_HL, SC_PANEL, .16f) : SC_PANEL);   // focused row: amber tint, not an outline
  uint16_t ic = focus ? SC_HL : SC_SUB;
  if (vol) gSpeaker(26, cy, ic, muted, live ? v : -1); else gSun(24, cy, ic);
  text(vol ? "SES" : "PARLAKLIK", panel ? 132 : 46, y + (panel ? 12 : 10), FB10, SC_SUB);
  uint32_t now = millis();
  if (live) {
    String t = String(v);
    text(t, 45, cy, FN36, muted ? SC_DIM : SC_TEXT);
    text("%", 47 + textW(t, FN36), cy - 8, FSB12, muted ? SC_DIM : SC_TEXT);
  } else {
    bool fl = keyFlashWhat == (vol ? 1 : 2) && now - keyFlashAt < 700;
    String t = fl ? (keyFlash > 0 ? "+" : "-") : "+/-";
    text(t, 45, cy, FN36, fl ? SC_HL : SC_DIM);
    text(companionOn() ? (vol ? "okunamadı · tuşla" : "bu ekranda yok · tuşla") : "tuşla ayarlanır", 55 + textW("+/-", FN36), cy, FM9, SC_DIM);
  }
  int bx = 132, bw = 178, by = panel ? y + 28 : cy - 4;
  if (live) {
    spr.fillRoundRect(bx, by, bw, 8, 4, SC_LINE);
    spr.fillRoundRect(bx, by, max(6, bw * constrain(v, 0, 100) / 100), 8, 4, muted ? SC_DIM : focus ? SC_HL : (vol ? SC_TEXT : SC_SUN));
  }
  String hint;
  if (vol) hint = muted ? "SESSİZ · A: aç" : "bas: ayarla · A: sessiz";
  if (focus && !muted) hint = vol ? "çevir: ayarla · bas: parlaklık" : "çevir: ayarla · bas: bitti";
  if (panel) hint = muted ? "SESSİZ" : focus ? "çevir: ayarla" : "bas: buraya geç";   // A plays / pauses there
  text(hint, 310, y + (panel ? 12 : 10), FM9, muted ? SC_RED : focus ? SC_HL : SC_DIM, textdatum_t::middle_right);
}

// microphone: on / muted, toggled with B (desktop app only)
static void micRow(int y, int h) {
  bool live = sysLive() && sysSt.mic >= 0, muted = live && sysSt.mic == 1;
  spr.fillRoundRect(2, y, 316, h, 8, muted ? mix(SC_RED, SC_PANEL, .14f) : SC_PANEL);
  gMic(24, y + h / 2 + 1, muted ? SC_RED : SC_SUB, muted);
  text("MİKROFON", 46, y + h / 2, FB10, SC_SUB);
  String st = live ? (muted ? "Kapalı" : "Açık") : (companionOn() ? "bulunamadı" : "masaüstü uygulaması gerekli");
  text(st, 120, y + h / 2, live ? FSB12 : FM9, muted ? SC_RED : live ? SC_TEXT : SC_DIM);
  if (live) text(muted ? "B: aç" : "B: kapat", 310, y + h / 2, FM9, muted ? SC_RED : SC_DIM, textdatum_t::middle_right);
}

static void drawSystem() {
  sysRow(15, 56, true, adjust == 1);      // 1.20.0: turning goes on to the next screen; a press picks volume, then brightness, then neither
  sysRow(73, 56, false, adjust == 2);
  micRow(131, 37);
}

// quick panel: both levels and the player on one screen, over whatever page was open
static void drawPanel() {
  sysRow(15, 49, true, panelOn == 1, true);
  sysRow(67, 49, false, panelOn == 2, true);
  bool live = mediaLive(), playing = live && media.playing, has = live && media.title.length();
  uint16_t pc = live && media.player.length() ? playerColor(media.player) : MEDIA_COL;
  spr.fillRoundRect(2, 119, 316, 49, 8, SC_PANEL);
  spr.fillSmoothCircle(26, 143, 15, pc);
  if (playing) gPause(26, 143, 12, onColor(pc)); else gPlay(27, 143, 14, onColor(pc));
  // 1.20.3: A and B do what is assigned to them, like on Medya
  String b1 = S.keyN[KEY_A] ? "A: " + keyLabel(0, K_MEDIA) : String(playing ? "A: duraklat" : "A: oynat"), b2 = "B: " + (S.keyN[KEY_B] ? keyLabel(1, K_MEDIA) : String("sonraki"));
  b1 = fit(b1, 110, FM9); b2 = fit(b2, 110, FM9);
  int tw = 310 - max(textW(b1, FM9), textW(b2, FM9)) - 10 - 50;
  text(fit(has ? media.title : live ? String("Çalan bir şey yok") : String("Medya tuşları"), tw, FSB12), 50, 135, FSB12, SC_TEXT);
  text(fit(has ? (media.artist.length() ? media.artist : media.name) : String("Çalan uygulamayı yönetir"), tw, FM9), 50, 152, FM9, SC_DIM);
  text(b1, 310, 135, FM9, SC_SUB, textdatum_t::middle_right);
  text(b2, 310, 152, FM9, SC_SUB, textdatum_t::middle_right);
}
// note over any page while a key is held and the knob turned
static void drawHud() {
  if (!hudActive()) return;
  const int x = 40, y = 50, w = 240, h = 70;
  spr.fillRoundRect(x - 3, y - 3, w + 6, h + 6, 14, SC_BG);
  spr.fillRoundRect(x, y, w, h, 12, mix(SC_TEXT, SC_BG, .35f)); spr.fillRoundRect(x + 2, y + 2, w - 4, h - 4, 10, SC_BG);
  if (hudKind >= HUD_MIC) {                       // 1.21.0: big word: microphone off / on, the new sound output
    bool mic = hudKind == HUD_MIC, off = mic && sysSt.mic == 1;
    if (mic) gMic(x + 28, y + 35, off ? SC_RED : SC_GREEN, off); else gSpeaker(x + 26, y + 35, SC_HL, false, 70);
    text(mic ? "Mikrofon" : "Ses çıkışı", x + 54, y + 18, FB14, SC_TEXT);
    String s = mic ? String(off ? "KAPALI" : "AÇIK") : hudText;
    UFont& f = textW(s, FB26) > w - 62 ? FB18 : FB26;
    text(fit(s, w - 62, f), x + 54, y + 46, f, mic ? (off ? SC_RED : SC_GREEN) : SC_TEXT);
    return;
  }
  if (hudKind == HUD_NEXT || hudKind == HUD_PREV) {
    bool nx = hudKind == HUD_NEXT;
    gSkip(x + 30, y + 35, 18, SC_HL, nx);
    text(nx ? "Sonraki şarkı" : "Önceki şarkı", x + 58, y + 26, FB18, SC_TEXT);
    text(fit(mediaLive() && media.title.length() ? media.title : String("Medya tuşu gönderildi"), w - 70, FSB12), x + 58, y + 48, FSB12, SC_SUB);
    return;
  }
  bool mus = hudKind == HUD_MUSIC, vol = hudKind == HUD_VOL, deck = hudKind == HUD_DECK; int v = deck ? S.brightness : mus ? sysSt.music : vol ? sysSt.vol : sysSt.bright;
  bool live = deck || (sysLive() && v >= 0), muted = vol && live && sysSt.mute;
  if (vol || mus) gSpeaker(x + 26, y + 26, SC_HL, muted, live ? v : -1); else gSun(x + 24, y + 26, SC_HL);
  text(mus ? fit(sysSt.musicName, 120, FB18) : String(muted ? "Ses (sessiz)" : vol ? "Ses" : deck ? "Cihaz ışığı" : "Parlaklık"), x + 48, y + 26, FB18, muted ? SC_DIM : SC_TEXT);
  text(live ? "%" + String(v) : String(keyFlash > 0 ? "+" : "-"), x + w - 14, y + 26, FB26, SC_TEXT, textdatum_t::middle_right);
  spr.fillRoundRect(x + 14, y + 49, w - 28, 8, 4, SC_LINE);
  if (live) spr.fillRoundRect(x + 14, y + 49, max(8, (w - 28) * constrain(v, 0, 100) / 100), 8, 4, muted ? SC_DIM : SC_HL);
}

/* ---------- Bağlantılar (1.9.0): Bluetooth computers chosen on the device; Wi-Fi status (set in the app, 1.13.0) ---------- */
enum : uint8_t { CR_ALL = 0, CR_HOST, CR_PAIR, CR_FORGET };
struct ConnRow { uint8_t type; uint8_t a[6]; };
bool connEdit = false; int connCur = 0; uint32_t connAt = 0, connConfirmAt = 0;
// name of a computer the deck talks to: the one its desktop app sent, else the Bluetooth name
static String hostName(uint16_t conn) {
  const HostSeen* h = hostOf(conn);
  if (h && h->name[0]) return h->name;
  if (conn == HOST_USB) return "USB bilgisayar";
  if (bleStarted && conn != BLE_HS_CONN_HANDLE_NONE) {
    NimBLEConnInfo ci = bleServer->getPeerInfoByHandle(conn);
    if (ci.isBonded()) return btName(ci.getIdAddress().getVal());
  }
  return "Bilgisayar";
}
static std::vector<ConnRow> connRows() {
  std::vector<ConnRow> v;
  v.push_back({ CR_ALL, {0} });
  for (auto& h : btHosts()) { ConnRow r{ CR_HOST, {0} }; memcpy(r.a, h.a, 6); v.push_back(r); }
  v.push_back({ CR_PAIR, {0} });
  v.push_back({ CR_FORGET, {0} });
  return v;
}
static int connActiveRow(const std::vector<ConnRow>& rows) {
  if (!bt.hasSel) return 0;
  for (int i = 0; i < (int)rows.size(); i++) if (rows[i].type == CR_HOST && !memcmp(rows[i].a, bt.sel, 6)) return i;
  return 0;
}
static void connRow(int y, const ConnRow& r, bool focus, bool active) {
  const int h = 20;
  spr.fillRoundRect(2, y, 316, h, 6, focus ? mix(SC_HL, SC_PANEL, .16f) : SC_PANEL);
  int cy = y + h / 2;
  uint16_t ic = focus ? SC_HL : SC_SUB;
  String label, right; uint16_t rc = SC_DIM;
  if (r.type == CR_ALL || r.type == CR_HOST) {      // radio: which computers may connect
    if (active) { spr.fillSmoothCircle(14, cy, 5, focus ? SC_HL : CONN_COL); spr.fillSmoothCircle(14, cy, 2, SC_PANEL); }
    else spr.drawCircle(14, cy, 5, SC_DIM);
  }
  if (r.type == CR_ALL) { label = "Aktif bilgisayar · otomatik"; right = String(btHosts().size()) + " cihaz"; }
  else if (r.type == CR_HOST) {
    label = btName(r.a);
    uint16_t c = btConnOf(r.a);
    if (c != BLE_HS_CONN_HANDLE_NONE) { bool act = activeHostConn() == c; right = act ? "aktif" : "bağlı"; rc = act ? SC_HL : SC_GREEN; }
  } else if (r.type == CR_PAIR) {
    spr.drawWideLine(9, cy, 19, cy, 1.6f, ic); spr.drawWideLine(14, cy - 5, 14, cy + 5, 1.6f, ic);
    label = "Yeni cihaz eşleştir";
  } else {
    spr.drawWideLine(10, cy - 4, 18, cy + 4, 1.6f, focus ? SC_RED : SC_SUB); spr.drawWideLine(18, cy - 4, 10, cy + 4, 1.6f, focus ? SC_RED : SC_SUB);
    bool confirm = connConfirmAt && millis() - connConfirmAt < 4000;
    label = confirm ? "Silmek için tekrar bas" : "Eşleşmeleri sil";
    if (confirm) rc = SC_RED;
  }
  text(fit(label, right.length() ? 230 : 280, FSB11), 26, cy, FSB11, r.type == CR_FORGET && focus ? SC_RED : SC_TEXT);
  if (right.length()) text(right, 310, cy, FM9, rc, textdatum_t::middle_right);
}
static void drawConn() {
  // header: Bluetooth state
  spr.fillRoundRect(2, 15, 316, 24, 8, SC_PANEL);
  gBt(16, 27, 14, bt.off ? SC_DIM : CONN_COL);
  text("BLUETOOTH", 28, 27, FB10, SC_SUB);
  String st; uint16_t sc = SC_TEXT;
  if (!bleStarted) { st = "kapalı (Sadece USB)"; sc = SC_DIM; }
  else if (bt.off) { st = "Kapalı"; sc = SC_DIM; }
  else if (btPairing()) { uint32_t left = (bt.pairUntil - millis()) / 1000; st = "Eşleştirme " + String(left / 60) + ":" + (left % 60 < 10 ? "0" : "") + String(left % 60); sc = SC_HL; }
  else {
    uint16_t act = activeHostConn();
    st = act != BLE_HS_CONN_HANDLE_NONE ? "Aktif: " + hostName(act) : bt.hasSel ? "Yalnız seçili" : "Açık";
  }
  text(fit(st, connEdit ? 120 : 110, FSB11), 104, 27, FSB11, sc);
  text(!bleStarted ? "" : connEdit ? "çevir: seç · bas: tamam" : (bt.off ? "A: aç" : "bas: seç · A: kapat"), 310, 27, FM9, SC_DIM, textdatum_t::middle_right);

  if (bleStarted && btPairing()) {           // pairing mode: what to do on the computer
    spr.fillRoundRect(2, 41, 316, 102, 8, mix(CONN_COL, SC_PANEL, .12f));
    text("Bilgisayarda:", 14, 56, FSB11, SC_SUB);
    text("Bluetooth → Cihaz ekle", 14, 76, FSB12, SC_TEXT);
    text(fit("Listeden \"" + S.name + "\" seç", 292, FSB12), 14, 98, FSB12, SC_TEXT);
    text("bas: iptal", 14, 124, FM9, SC_DIM);
    uint32_t left = bt.pairUntil - millis();
    spr.fillRoundRect(100, 121, 206, 4, 2, SC_LINE);
    spr.fillRoundRect(100, 121, max(4, (int)(206.0f * min(1.0f, left / 90000.0f))), 4, 2, CONN_COL);
  } else if (bleStarted && !bt.off) {
    auto rows = connRows();
    int act = connActiveRow(rows);
    if (connCur >= (int)rows.size()) connCur = rows.size() - 1;
    int first = 0; const int vis = 5;
    int focusRow = connEdit ? connCur : act;
    if (focusRow >= vis) first = focusRow - vis + 1;
    for (int i = 0; i < vis && first + i < (int)rows.size(); i++)
      connRow(41 + i * 21, rows[first + i], connEdit && first + i == connCur, first + i == act);
    if ((int)rows.size() > vis) {           // scroll mark
      int th = 100 * vis / rows.size(), ty = 42 + (100 - th) * first / max(1, (int)rows.size() - vis);
      spr.fillRoundRect(316, ty, 2, th, 1, SC_DIM);
    }
  } else {
    spr.fillRoundRect(2, 41, 316, 102, 8, SC_PANEL);
    text(bleStarted ? "Bluetooth kapalı" : "Bluetooth bu ayarda kapalı", 160, 80, FSB12, SC_SUB, textdatum_t::middle_center);
    text(bleStarted ? "A: aç" : "Uygulama → Cihaz → Bağlantı: Otomatik", 160, 104, FM9, SC_DIM, textdatum_t::middle_center);
  }
  // Wi-Fi (1.13.0): status only; networks are chosen in the desktop app (Cihaz ayarları → Wi-Fi)
  spr.fillRoundRect(2, 145, 316, 23, 8, SC_PANEL);
  const char* ws = wifiStateName();
  bool wOn = strcmp(ws, "off"), wOk = !strcmp(ws, "connected");
  gWifi(16, 155, wOk ? SC_GREEN : wOn ? SC_HL : SC_DIM);
  text("WI-FI", 28, 157, FB10, wOn ? SC_SUB : SC_DIM);
  String wt; uint16_t wc = SC_DIM;
  if (!wf.ssid.length()) wt = "Kapalı · uygulamadan seç";
  else if (!wf.on) wt = fit(wf.ssid, 170, FM9) + " · kapalı";
  else if (wOk) { int r = WiFi.RSSI(); wt = fit(wf.ssid, 170, FM9) + (r > -60 ? " · güçlü" : r > -72 ? " · iyi" : " · zayıf"); wc = SC_TEXT; }
  else if (!strcmp(ws, "nomem")) { wt = "Bellek yetmedi"; wc = SC_RED; }
  else if (!strcmp(ws, "failed")) { wt = wf.reason == R_PASS ? "Şifre yanlış olabilir" : wf.reason == R_NOAP ? "Ağ bulunamadı · yeniden deneniyor" : "Bağlanamadı · yeniden deneniyor"; wc = SC_RED; }
  else { wt = "Bağlanıyor…"; wc = SC_HL; }
  text(wt, 310, 157, FM9, wc, textdatum_t::middle_right);
}

/* ---------- new mail note (1.8.0): full screen, A / B / press opens Outlook on the computer ---------- */
const uint16_t OUTLOOK_COL = C(0x0F6CBD);
// two lines at most, broken between words; a word wider than a line is cut, the rest ends with …
static void wrap2(const String& s, int max, UFont& f, String& a, String& b) {
  a = s; b = "";
  if (textW(s, f) <= max) return;
  int cut = -1;
  for (int i = 1; i < (int)s.length(); i++) {
    if (s[i] != ' ') continue;
    if (textW(s.substring(0, i), f) > max) break;
    cut = i;
  }
  if (cut > 0) { a = s.substring(0, cut); b = s.substring(cut + 1); }
  else {
    cut = s.length();
    while (cut > 1 && textW(s.substring(0, cut), f) > max) { cut--; while (cut > 1 && ((uint8_t)s[cut] & 0xC0) == 0x80) cut--; }
    a = s.substring(0, cut); b = s.substring(cut);
  }
  a.trim(); b.trim(); b = fit(b, max, f);
}
static void gMail(int cx, int cy, uint16_t c, uint16_t bg) {   // envelope, about 24 x 17
  spr.fillRoundRect(cx - 12, cy - 8, 24, 17, 3, c);
  spr.drawWideLine(cx - 10, cy - 6, cx, cy + 2, 1.3f, bg);
  spr.drawWideLine(cx + 10, cy - 6, cx, cy + 2, 1.3f, bg);
}
static void drawMail() {
  uint16_t acc = lightTheme ? OUTLOOK_COL : C(0x479EF5);
  spr.fillRoundRect(2, 2, 316, 166, 10, SC_PANEL);
  spr.fillSmoothCircle(34, 36, 24, OUTLOOK_COL);
  gMail(34, 36, WHITE, OUTLOOK_COL);
  text("Yeni posta", 70, 26, FB18, SC_TEXT);
  String sub = "Outlook";
  if (mailNote.unread >= 0) sub += "  ·  " + String(mailNote.unread) + " okunmamış";
  text(fit(sub, 240, FSB12), 70, 48, FSB12, SC_SUB);
  if (mailNote.subject.length()) {
    if (!mailNote.wrapped) { wrap2(mailNote.subject, 292, FB18, mailNote.l1, mailNote.l2); mailNote.wrapped = true; }
    text(mailNote.l1, 14, mailNote.l2.length() ? 84 : 96, FB18, SC_TEXT);
    if (mailNote.l2.length()) text(mailNote.l2, 14, 108, FB18, SC_TEXT);
  } else text(mailNote.fresh > 1 ? String(mailNote.fresh) + " yeni posta geldi" : String("Gelen kutusuna posta geldi"), 14, 96, FSB12, SC_SUB);
  text("A · B · bas: Outlook'u aç", 14, 138, FSB11, SC_SUB);
  text("çevir: kapat", 306, 138, FSB11, SC_DIM, textdatum_t::middle_right);
  // time left on screen
  uint32_t left = mailActive() ? mailNote.until - millis() : 0;
  spr.fillRoundRect(14, 154, 292, 4, 2, SC_LINE);
  spr.fillRoundRect(14, 154, max(4, (int)(292.0f * min(1.0f, (float)left / (float)(mailNote.ms ? mailNote.ms : 1)))), 4, 2, acc);
}

static void drawToast() {
  if (millis() > toastUntil) return;
  int w = min(316, textW(toastMsg, FSB11) + 24);
  spr.fillRoundRect(160 - w / 2, 142, w, 26, 8, mix(SC_HL, SC_BG, .3f));   // filled amber pill, no outline
  text(fit(toastMsg, w - 12, FSB11), 160, 155, FSB11, SC_TEXT, textdatum_t::middle_center);
}

static void render(const char* link) {
  if (mailActive()) {                      // the note covers every page; the next normal render redraws them whole
    spr.fillSprite(SC_BG); drawMail(); drawToast(); spr.pushSprite(0, 0);
    homeFrameShown = false;
    return;
  }
  spr.fillSprite(SC_BG);
  if (items.empty()) {
    drawStatus(SC_DIM, link);
    text("Döndürgeç listesi boş", 160, 91, FSB12, SC_SUB, textdatum_t::middle_center);
  } else {
    if (sel >= (int)items.size()) sel = items.size() - 1;
    Item& it = items[sel];
    uint8_t k = shownKind();
    drawStatus(itemColor(subPage ? Item{ false, nullptr, subPage } : it), link, k == K_HOME && !panelOn ? (homeCards() ? 134 : -1) : 2, k == K_HOME && !panelOn);
    if (panelOn) drawPanel();
    else switch (k) { case K_HOME: drawHome(); break; case K_MEDIA: drawMedia(); break; case K_SYS: drawSystem(); break; case K_WIDGETS: drawWidgets(); break; case K_CONN: drawConn(); break; default: drawAppView(); }
  }
  drawHud(); drawToast();
  if (ecoActive && ecoAnimFps == 0 && homeFrameShown && !panelOn && homeShown()) {
    // Preserve the complete LCD frame, even when stats/theme/link dirty the rest.
    const int ax = homeAnimX(), ay = homeAnimY(), aw = homeAnimW();
    pushRegion(0, 0, 320, ay); pushRegion(0, ay, ax, aw);
    pushRegion(ax + aw, ay, 320 - aw - ax, aw); pushRegion(0, ay + aw, 320, 170 - aw - ay);
  } else spr.pushSprite(0, 0);
  homeFrameShown = homeShown();
  if (panelOn) homeFrameShown = false;
}

static void uiBegin() {
  lcd.init();
  lcd.setRotation(S.flip ? 3 : 1);
  lcd.setBrightness(0);
  spr.setColorDepth(16);
  // Internal RAM first: PSRAM is slower to push to the panel. With PSRAM up the other big buffers move there.
  // Wi-Fi on (1.13.0): the radio needs internal RAM, so the screen buffer starts in PSRAM.
  spr.setPsram(psramOk() && wifiWanted());
  if (!spr.createSprite(320, 170) && psramOk()) { spr.setPsram(true); spr.createSprite(320, 170); }
  wifiMakeRoom = [] {                              // Wi-Fi switched on later: move the buffer now
    if (!psramOk() || spr.getBuffer() == nullptr || esp_ptr_external_ram(spr.getBuffer())) return;
    spr.deleteSprite(); spr.setPsram(true);
    if (!spr.createSprite(320, 170)) { spr.setPsram(false); spr.createSprite(320, 170); }
  };
  fontsBegin();
}
