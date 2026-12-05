#pragma once
// JUCE-free description of the plugin's controls and their mapping to engine parameters.
// The plugin (plugin/Source) builds its parameter tree from these specs and converts host values with toEngine(),
// so this mapping is unit-tested without JUCE (tests/test_param_mapping.cpp).
#include "Params.h"

namespace bleood {

struct FloatSpec { const char* id; const char* name; const char* unit; float min, max, def, step, skew; };

namespace spec {
inline constexpr FloatSpec kRetune   {"retune",   "Retune Speed",   "ms",   0.f, 400.f,   2.f, 0.1f, 0.30f};
inline constexpr FloatSpec kStrength {"strength", "Correction",     "%",    0.f, 100.f,  97.f, 0.1f, 1.00f};
inline constexpr FloatSpec kHumanize {"humanize", "Humanize",       "%",    0.f, 100.f,   0.f, 0.1f, 1.00f};
inline constexpr FloatSpec kFlex     {"flex",     "Flex",           "cents",0.f,  50.f,   0.f, 0.1f, 1.00f};
inline constexpr FloatSpec kGlide    {"glide",    "Glide",          "ms",   0.f, 200.f,   0.f, 0.1f, 0.50f};
inline constexpr FloatSpec kTuneRef  {"tuneref",  "Tune Reference", "cents",-50.f, 50.f,  0.f, 0.1f, 1.00f};
inline constexpr FloatSpec kMix      {"mix",      "Mix",            "%",    0.f, 100.f, 100.f, 0.1f, 1.00f};
inline constexpr FloatSpec kGate     {"gate",     "Gate",           "dB", -80.f, -20.f, -50.f, 0.1f, 1.00f};
inline constexpr const char* kKeyId = "key";
inline constexpr const char* kScaleId = "scale";
inline constexpr const char* kBypassId = "bypass";
inline constexpr const char* kKeyNames[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
inline constexpr const char* kScaleNames[6] = {"Chromatic", "Major", "Natural Minor", "Harmonic Minor", "Minor Pentatonic", "Major Pentatonic"};
} // namespace spec

// Host-side values in the units shown to the user.
struct PluginValues {
    float retune = spec::kRetune.def, strength = spec::kStrength.def, humanize = spec::kHumanize.def, flex = spec::kFlex.def,
          glide = spec::kGlide.def, tuneRef = spec::kTuneRef.def, mix = spec::kMix.def, gate = spec::kGate.def;
    int key = 0, scale = 0; bool bypass = false;
};

inline Params toEngine(const PluginValues& v) {
    Params p;
    p.retuneMs = v.retune; p.strength = v.strength / 100.f; p.humanize = v.humanize / 100.f;
    p.flexCents = v.flex; p.glideMs = v.glide; p.tuneRefCents = v.tuneRef; p.mix = v.mix / 100.f; p.gateDb = v.gate;
    p.rootNote = v.key; p.scale = (Scale)v.scale; p.bypass = v.bypass;
    return p;
}

} // namespace bleood
