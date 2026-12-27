// lfsim: runs one controller on seeded tracks and prints one JSON object per run.
//   lfsim --controller new|left|right --family curves --trouble none --seeds 1000:1040 [--trace]
//         [--set kp=62 ...]
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "world.h"
#ifdef WITH_BASELINE
#include "run.h"
#endif

using namespace sim;

static void print(const Result& r, const Track& track, bool trace) {
  std::printf("{\"controller\":\"%s\",\"family\":\"%s\",\"trouble\":\"%s\",\"seed\":%llu,"
              "\"completed\":%s,\"stopped\":%s,\"progress\":%.4f,\"time\":%.3f,\"rms_mm\":%.3f,\"max_mm\":%.3f,"
              "\"junctions\":%d,\"recognised\":%d,\"named\":%d,\"false_junctions\":%d,"
              "\"searches\":%d,\"found_again\":%d,\"search_ms\":%.0f,\"stop_ms\":%.0f,\"run_on_mm\":%.1f,"
              "\"bad_pwm\":%d,\"hard_reversals\":%d,\"state\":\"%s\",\"fault\":\"%s\"",
              r.controller.c_str(), r.family.c_str(), r.trouble.c_str(),
              static_cast<unsigned long long>(r.seed), r.completed ? "true" : "false",
              r.stopped ? "true" : "false", r.progress, r.time, r.rms_mm, r.max_mm, r.junctions,
              r.recognised, r.named, r.false_junctions, r.searches, r.found_again, r.search_ms, r.stop_ms,
              r.run_on_mm, r.bad_pwm, r.hard_reversals, r.state.c_str(), r.fault.c_str());
  if (trace) {
    std::printf(",\"ink\":[");
    for (size_t i = 0; i < track.ink.size(); ++i) {
      const Segment& s = track.ink[i];
      std::printf("%s[%.4f,%.4f,%.4f,%.4f]", i ? "," : "", s.a.x, s.a.y, s.b.x, s.b.y);
    }
    std::printf("],\"dirt\":[");
    for (size_t i = 0; i < track.dirt.size(); ++i)
      std::printf("%s[%.4f,%.4f]", i ? "," : "", track.dirt[i].x, track.dirt[i].y);
    std::printf("],\"trace\":[");
    for (size_t i = 0; i < r.trace.size(); ++i) {
      const Sample& s = r.trace[i];
      std::printf("%s[%.2f,%.4f,%.4f,%.3f,%d,%d,%d,%d]", i ? "," : "", s.t, s.x, s.y, s.heading, s.left,
                  s.right, s.pattern, s.state);
    }
    std::printf("]");
  }
  std::printf("}\n");
}

static bool set(lf::Config& c, const std::string& text) {
  const size_t eq = text.find('=');
  if (eq == std::string::npos) return false;
  const std::string key = text.substr(0, eq);
  const int v = std::atoi(text.c_str() + eq + 1);
#define FIELD(f) \
  if (key == #f) return c.f = static_cast<decltype(c.f)>(v), true
  FIELD(period_ms); FIELD(debounce); FIELD(cruise); FIELD(slow_down); FIELD(junction_speed);
  FIELD(turn_speed); FIELD(search_speed); FIELD(degraded_speed); FIELD(kp); FIELD(kd); FIELD(d_filter);
  FIELD(settle_ms); FIELD(rearm_ms); FIELD(advance_ms); FIELD(turn_min_ms); FIELD(turn_max_ms);
  FIELD(gap_ms); FIELD(search_ms); FIELD(stuck_ms); FIELD(dark_ms); FIELD(slew); FIELD(max_searches);
  FIELD(off_centre_ms); FIELD(still_ms); FIELD(probe_ms); FIELD(probe); FIELD(wide_min_ms); FIELD(fresh_ms);
  FIELD(stale_ms); FIELD(stale_fault_ms); FIELD(late_limit); FIELD(deadline_ms); FIELD(stable_ms);
#undef FIELD
  return false;
}

int main(int argc, char** argv) {
  std::string controller = "new", family = "mixed", trouble = "none";
  unsigned long long from = 1, to = 2;
  bool trace = false;
  lf::Config config;
  for (int i = 1; i < argc; ++i) {
    const std::string a = argv[i];
    const char* v = i + 1 < argc ? argv[i + 1] : "";
    if (a == "--trace") { trace = true; continue; }
    ++i;
    if (a == "--controller") controller = v;
    else if (a == "--family") family = v;
    else if (a == "--trouble") trouble = v;
    else if (a == "--seeds") {
      if (std::sscanf(v, "%llu:%llu", &from, &to) != 2) return 2;
    } else if (a == "--set") {
      if (!set(config, v)) { std::fprintf(stderr, "unknown setting %s\n", v); return 2; }
    } else { std::fprintf(stderr, "unknown option %s\n", a.c_str()); return 2; }
  }
  if (lf::check(config) != lf::ConfigError::None) {
    std::fprintf(stderr, "settings out of range\n");
    return 2;
  }
  int f = 0, t = 0;
  while (f < kFamilies && family != name(static_cast<Family>(f))) ++f;
  while (t < kTroubles && trouble != name(static_cast<Trouble>(t))) ++t;
  if (f == kFamilies || t == kTroubles) { std::fprintf(stderr, "unknown family or trouble\n"); return 2; }
  const Trouble tr = static_cast<Trouble>(t);
  for (unsigned long long seed = from; seed < to; ++seed) {
    const Track track = make_track(static_cast<Family>(f), seed, tr == Trouble::Gaps, tr == Trouble::LineEnds,
                                   tr == Trouble::Dirt);
    Result r;
    if (controller == "new") r = run_new(track, tr, seed, config, trace);
#ifdef WITH_BASELINE
    else if (controller == "left" || controller == "right")
      r = baseline::run(controller == "left", track, tr, seed, trace);
#endif
    else { std::fprintf(stderr, "unknown controller\n"); return 2; }
    r.controller = controller;
    r.family = family;
    r.trouble = trouble;
    r.seed = seed;
    print(r, track, trace);
  }
  return 0;
}
