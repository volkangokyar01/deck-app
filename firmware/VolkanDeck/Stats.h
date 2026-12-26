#pragma once
#include <time.h>
#include <sys/time.h>
#include <Preferences.h>

/* ---------- home-screen widget data, pushed by the desktop app ({"cmd":"stats"}, firmware 1.4.0) ----------
   Each group replaces its previous values; every field may be null (NAN / "" here = unknown, drawn as "-").
   Staleness: cpu / gpu / net older than 5 s, weather / fx older than 2 h; the clock needs one "time" first. */
struct Hist {                                   // last 40 samples for the trend lines
  float v[40]; uint8_t n = 0;
  void push(float x) { if (n < 40) v[n++] = x; else { memmove(v, v + 1, 39 * sizeof(float)); v[39] = x; } }
};
struct PcStat { String name; float temp = NAN, load = NAN, power = NAN, clock = NAN, fan = NAN, vram = NAN, vramTotal = NAN; uint32_t at = 0; };
struct Stats {
  PcStat cpu, gpu;
  struct { float down = NAN, up = NAN, ping = NAN; uint32_t at = 0; } net;
  struct { String city; float temp = NAN, hi = NAN, lo = NAN, rain = NAN; int code = -1; uint32_t at = 0; } wx;
  struct { float usd = NAN, eur = NAN, usdChg = NAN, eurChg = NAN; uint32_t at = 0; } fx;
  struct { float fps = NAN, low = NAN; String app; uint32_t at = 0; } fps;   // 1.16.0: in-game FPS (Windows, PresentMon)
  struct { float used = NAN, total = NAN; uint32_t at = 0; } ram;            // 1.19.0: memory in use / installed, GB
  struct { bool on = false; String app; uint32_t at = 0; } game;             // 1.20.0: the desktop app sees a game in front
  int64_t epoch = 0; int32_t tz = 0; uint32_t timeAt = 0;   // UTC seconds + local offset, at millis() timeAt
  Hist cpuT, gpuT, netD, fpsH, ramH;
} st;
bool statsDirty = false;

static bool fresh(uint32_t at, uint32_t ms) { return at && millis() - at < ms; }
static bool cpuFresh() { return fresh(st.cpu.at, 5000); }
static bool gpuFresh() { return fresh(st.gpu.at, 5000); }
static bool netFresh() { return fresh(st.net.at, 5000); }
static bool wxFresh() { return fresh(st.wx.at, 2 * 3600000UL); }
static bool fxFresh() { return fresh(st.fx.at, 2 * 3600000UL); }
static bool fpsFresh() { return fresh(st.fps.at, 15000); }   // 1.16.1: a late stats packet must not blank the card
// Game mode: follows the desktop app; __game turns it over by hand until the app's own answer changes
static int8_t gameForce = -1;                               // -1 automatic, 0 off, 1 on
static bool gameAuto() { return fresh(st.game.at, 20000) && st.game.on; }
static bool gameOn() { return gameForce >= 0 ? gameForce : gameAuto(); }
static bool ramFresh() { return fresh(st.ram.at, 10000); }

// Local time (1.11.0, no Wi-Fi): every "time" from the desktop app also sets the chip's own clock
// (settimeofday). That clock keeps running through restarts, crashes and deep sleep ("Kapanıyor"),
// so the deck shows the time before the app connects again; only a fully empty battery loses it.
// The time zone is saved in NVS (vdclk/tz) when it changes; Türkiye (+3 h) until the app sends one.
static int32_t clockTz = 10800;
static bool clockLoaded = false;
static void clockLoad() {
  if (clockLoaded) return; clockLoaded = true;
  Preferences pr; if (pr.begin("vdclk", true)) { clockTz = pr.getInt("tz", 10800); pr.end(); }
}
static void clockSet(int64_t epoch, int32_t tz) {
  struct timeval tv = { (time_t)epoch, 0 }; settimeofday(&tv, nullptr);
  clockLoad();
  if (tz != clockTz) { clockTz = tz; Preferences pr; if (pr.begin("vdclk", false)) { pr.putInt("tz", tz); pr.end(); } }
}
static bool localTime(struct tm& t) {
  time_t s;
  if (st.timeAt) s = (time_t)(st.epoch + st.tz + (int64_t)((millis() - st.timeAt) / 1000));
  else {                                          // no app yet: the chip's clock, if it was ever set
    time_t now = time(nullptr);
    if (now < 1700000000) return false;
    clockLoad(); s = now + clockTz;
  }
  gmtime_r(&s, &t);
  return true;
}

static float num(JsonVariantConst v) { return v.is<float>() ? v.as<float>() : NAN; }

static void parsePc(JsonObjectConst o, PcStat& p, Hist& h) {
  p.name = (const char*)(o["name"] | "");
  p.temp = num(o["temp"]); p.load = num(o["load"]); p.power = num(o["power"]); p.clock = num(o["clock"]);
  p.fan = num(o["fan"]); p.vram = num(o["vram"]); p.vramTotal = num(o["vramTotal"]);
  p.at = millis() | 1;
  h.push(p.temp);
}

static void parseStats(JsonObjectConst d) {
  if (d["cpu"].is<JsonObjectConst>()) parsePc(d["cpu"], st.cpu, st.cpuT);
  if (d["gpu"].is<JsonObjectConst>()) parsePc(d["gpu"], st.gpu, st.gpuT);
  if (d["net"].is<JsonObjectConst>()) {
    JsonObjectConst o = d["net"];
    st.net.down = num(o["down"]); st.net.up = num(o["up"]); st.net.ping = num(o["ping"]); st.net.at = millis() | 1;
    st.netD.push(st.net.down);
  }
  if (d["weather"].is<JsonObjectConst>()) {
    JsonObjectConst o = d["weather"];
    st.wx.city = (const char*)(o["city"] | "");
    st.wx.temp = num(o["temp"]); st.wx.hi = num(o["hi"]); st.wx.lo = num(o["lo"]); st.wx.rain = num(o["rain"]);
    st.wx.code = o["code"].is<int>() ? o["code"].as<int>() : -1;
    st.wx.at = millis() | 1;
  }
  if (d["fx"].is<JsonObjectConst>()) {
    JsonObjectConst o = d["fx"];
    st.fx.usd = num(o["usd"]); st.fx.eur = num(o["eur"]); st.fx.usdChg = num(o["usdChg"]); st.fx.eurChg = num(o["eurChg"]);
    st.fx.at = millis() | 1;
  }
  if (d["fps"].is<JsonObjectConst>()) {
    JsonObjectConst o = d["fps"];
    float f = num(o["fps"]);
    // 1.16.1: one empty packet right after a value keeps the value (the card never blinks "--")
    if (isnan(f) && !isnan(st.fps.fps) && st.fps.at && millis() - st.fps.at < 3000) { /* keep */ }
    else { st.fps.fps = f; st.fps.low = num(o["low"]); st.fps.app = (const char*)(o["app"] | ""); st.fps.at = millis() | 1; }
    if (!isnan(f)) st.fpsH.push(f);
  }
  if (d["game"].is<JsonObjectConst>()) {                // 1.20.0
    JsonObjectConst o = d["game"];
    st.game.on = o["on"] | false; st.game.app = (const char*)(o["app"] | ""); st.game.at = millis() | 1;
  }
  if (d["ram"].is<JsonObjectConst>()) {                 // 1.19.0
    JsonObjectConst o = d["ram"];
    st.ram.used = num(o["used"]); st.ram.total = num(o["total"]); st.ram.at = millis() | 1;
    if (!isnan(st.ram.used) && st.ram.total > 0) st.ramH.push(st.ram.used / st.ram.total * 100);
  }
  if (d["time"].is<JsonObjectConst>() && d["time"]["epoch"].is<double>()) {
    st.epoch = (int64_t)d["time"]["epoch"].as<double>(); st.tz = (int32_t)(d["time"]["tz"] | 0.0); st.timeAt = millis() | 1;
    clockSet(st.epoch, st.tz);
  }
  statsDirty = true;
}
