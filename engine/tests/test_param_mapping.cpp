// Verifies the plugin-control -> engine-parameter mapping without JUCE.
#include <cstdio>
#include <string>
#include <cmath>
#include "bleoodtune/PluginParams.h"
using namespace bleood;
static int fails = 0;
#define CHECK(c, msg) do { bool ok_ = (c); printf("%s  %s\n", ok_ ? "PASS" : "FAIL", msg); if (!ok_) ++fails; } while (0)
static bool same(const Params& a, const Params& b) {
    return a.retuneMs == b.retuneMs && a.strength == b.strength && a.humanize == b.humanize && a.glideMs == b.glideMs && a.flexCents == b.flexCents &&
           a.tuneRefCents == b.tuneRefCents && a.rootNote == b.rootNote && a.scale == b.scale && a.mix == b.mix && a.gateDb == b.gateDb && a.bypass == b.bypass;
}
int main() {
    PluginValues d; Params def, m = toEngine(d);
    CHECK(same(m, def), "plugin defaults map to the engine defaults");
    const FloatSpec* all[] = {&spec::kRetune, &spec::kStrength, &spec::kHumanize, &spec::kFlex, &spec::kGlide, &spec::kTuneRef, &spec::kMix, &spec::kGate};
    for (auto* s : all) CHECK(s->min <= s->def && s->def <= s->max && s->max > s->min, (std::string("range sane: ") + s->id).c_str());
    auto differsOnly = [&](PluginValues v, const char* field) {
        Params a = toEngine(v), b = def; int diff = 0;
        diff += a.retuneMs != b.retuneMs; diff += a.strength != b.strength; diff += a.humanize != b.humanize; diff += a.glideMs != b.glideMs;
        diff += a.flexCents != b.flexCents; diff += a.tuneRefCents != b.tuneRefCents; diff += a.rootNote != b.rootNote; diff += a.scale != b.scale;
        diff += a.mix != b.mix; diff += a.gateDb != b.gateDb; diff += a.bypass != b.bypass;
        CHECK(diff == 1, (std::string("control drives exactly one engine parameter: ") + field).c_str());
    };
    { auto v = d; v.retune = 40;   differsOnly(v, "retune"); }
    { auto v = d; v.strength = 50; differsOnly(v, "strength"); }
    { auto v = d; v.humanize = 30; differsOnly(v, "humanize"); }
    { auto v = d; v.flex = 12;     differsOnly(v, "flex"); }
    { auto v = d; v.glide = 70;    differsOnly(v, "glide"); }
    { auto v = d; v.tuneRef = -20; differsOnly(v, "tuneRef"); }
    { auto v = d; v.mix = 60;      differsOnly(v, "mix"); }
    { auto v = d; v.gate = -40;    differsOnly(v, "gate"); }
    { auto v = d; v.key = 7;       differsOnly(v, "key"); }
    { auto v = d; v.scale = 2;     differsOnly(v, "scale"); }
    { auto v = d; v.bypass = true; differsOnly(v, "bypass"); }
    { auto v = d; v.strength = 50; v.mix = 25; Params p = toEngine(v); CHECK(std::fabs(p.strength - 0.5f) < 1e-6f && std::fabs(p.mix - 0.25f) < 1e-6f, "percent controls convert to 0..1"); }
    printf(fails ? "\n%d failed\n" : "\nALL CHECKS PASSED\n", fails); return fails ? 1 : 0;
}
