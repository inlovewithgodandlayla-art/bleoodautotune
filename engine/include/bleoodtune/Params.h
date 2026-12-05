#pragma once
// BLEOODTUNE engine parameters. Defaults come from references/profile.json
// (estimated settings; see "status"/"confidence" there).
namespace bleood {

constexpr float kMinHz = 70.0f;   // detector range (fixed at prepare())
constexpr float kMaxHz = 900.0f;

enum class Scale : int {
    Chromatic = 0, Major, NaturalMinor, HarmonicMinor, MinorPentatonic, MajorPentatonic, NumScales
};

struct Params {
    float retuneMs     = 2.0f;   // 0..400   how fast the output pitch moves to the target note (profile: 0-10 ms)
    float strength     = 0.97f;  // 0..1     how far the pitch is pulled toward the note
    float humanize     = 0.0f;   // 0..1     amount of the singer's natural vibrato/drift put back
    float glideMs      = 0.0f;   // 0..200   portamento between notes
    float flexCents    = 0.0f;   // 0..50    dead-zone around the singer's pitch that is left alone
    float tuneRefCents = 0.0f;   // -50..50  note-grid offset from A=440 (per song)
    int   rootNote     = 0;      // 0=C ... 11=B
    Scale scale        = Scale::Chromatic;
    float mix          = 1.0f;   // 0..1 dry/wet
    float gateDb       = -50.0f; // below this level the voice is treated as unvoiced (dry)
    bool  bypass       = false;
};

} // namespace bleood
