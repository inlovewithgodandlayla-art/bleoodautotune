// Offline test tool: bleoodtune_cli in.wav out.wav [key=value ...]
// keys: retuneMs strength humanize glideMs flexCents tuneRef root scale mix gateDb bypass block grainlog=path fuzz=seed
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <string>
#include <random>
#include <vector>
#include "bleoodtune/Engine.h"

struct Wav { int sr = 44100, ch = 1; std::vector<float> d; };

static bool readWav(const char* path, Wav& w) {
    FILE* f = fopen(path, "rb"); if (!f) return false;
    char id[4]; uint32_t sz; if (fread(id, 1, 4, f) != 4 || fread(&sz, 4, 1, f) != 1 || fread(id, 1, 4, f) != 4) { fclose(f); return false; }
    int fmt = 0, bits = 0; w.ch = 1;
    while (fread(id, 1, 4, f) == 4 && fread(&sz, 4, 1, f) == 1) {
        if (!memcmp(id, "fmt ", 4)) {
            uint16_t a, c, ba, bp; uint32_t s, br;
            if (fread(&a, 2, 1, f) != 1 || fread(&c, 2, 1, f) != 1 || fread(&s, 4, 1, f) != 1 || fread(&br, 4, 1, f) != 1 || fread(&ba, 2, 1, f) != 1 || fread(&bp, 2, 1, f) != 1) { fclose(f); return false; }
            fmt = a; w.ch = c; w.sr = (int)s; bits = bp;
            if (sz > 16) fseek(f, sz - 16, SEEK_CUR);
            if (a == 0xFFFE) fmt = (bp == 32) ? 3 : 1;
        } else if (!memcmp(id, "data", 4)) {
            std::vector<uint8_t> raw(sz); size_t got = fread(raw.data(), 1, sz, f); raw.resize(got);
            size_t n = got / (bits / 8); w.d.resize(n);
            for (size_t i = 0; i < n; ++i) {
                if (fmt == 3 && bits == 32) { float v; memcpy(&v, &raw[i * 4], 4); w.d[i] = v; }
                else if (bits == 16) { int16_t v; memcpy(&v, &raw[i * 2], 2); w.d[i] = v / 32768.f; }
                else if (bits == 24) { int32_t v = (raw[i*3] << 8) | (raw[i*3+1] << 16) | ((int32_t)raw[i*3+2] << 24); w.d[i] = (v >> 8) / 8388608.f; }
                else if (bits == 32) { int32_t v; memcpy(&v, &raw[i * 4], 4); w.d[i] = v / 2147483648.f; }
            }
            fclose(f); return true;
        } else fseek(f, sz + (sz & 1), SEEK_CUR);
    }
    fclose(f); return false;
}
static void writeWav(const char* path, const Wav& w) {
    FILE* f = fopen(path, "wb"); uint32_t dataSz = (uint32_t)(w.d.size() * 4), riff = 36 + dataSz, v; uint16_t s16;
    fwrite("RIFF", 1, 4, f); fwrite(&riff, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
    v = 16; fwrite(&v, 4, 1, f); s16 = 3; fwrite(&s16, 2, 1, f); s16 = (uint16_t)w.ch; fwrite(&s16, 2, 1, f);
    v = (uint32_t)w.sr; fwrite(&v, 4, 1, f); v = (uint32_t)(w.sr * w.ch * 4); fwrite(&v, 4, 1, f);
    s16 = (uint16_t)(w.ch * 4); fwrite(&s16, 2, 1, f); s16 = 32; fwrite(&s16, 2, 1, f);
    fwrite("data", 1, 4, f); fwrite(&dataSz, 4, 1, f); fwrite(w.d.data(), 4, w.d.size(), f); fclose(f);
}

int main(int argc, char** argv) {
    if (argc < 3) { fprintf(stderr, "usage: %s in.wav out.wav [key=value ...]\n", argv[0]); return 1; }
    Wav w; if (!readWav(argv[1], w)) { fprintf(stderr, "cannot read %s\n", argv[1]); return 1; }
    bleood::Params p; int block = 512; std::string glogPath; int fuzz = 0;
    for (int i = 3; i < argc; ++i) {
        std::string a = argv[i]; size_t e = a.find('='); if (e == std::string::npos) continue;
        std::string k = a.substr(0, e), sv = a.substr(e + 1); double v = atof(sv.c_str());
        if (k == "retuneMs") p.retuneMs = (float)v; else if (k == "strength") p.strength = (float)v;
        else if (k == "humanize") p.humanize = (float)v; else if (k == "glideMs") p.glideMs = (float)v;
        else if (k == "flexCents") p.flexCents = (float)v; else if (k == "tuneRef") p.tuneRefCents = (float)v;
        else if (k == "root") p.rootNote = (int)v; else if (k == "scale") p.scale = (bleood::Scale)(int)v;
        else if (k == "mix") p.mix = (float)v; else if (k == "gateDb") p.gateDb = (float)v;
        else if (k == "bypass") p.bypass = v > 0.5; else if (k == "block") block = std::max(1, (int)v);
        else if (k == "grainlog") glogPath = sv; else if (k == "fuzz") fuzz = (int)v;
    }
    bleood::Engine eng; eng.setParams(p); eng.prepare(w.sr);
    std::vector<bleood::GrainLog> glog; if (!glogPath.empty()) eng.setGrainLog(&glog);
    const int ch = w.ch, n = (int)(w.d.size() / ch), lat = eng.latencySamples();
    std::vector<float> L(n + lat, 0.f), R(n + lat, 0.f);
    for (int i = 0; i < n; ++i) { L[i] = w.d[i * ch]; R[i] = (ch > 1) ? w.d[i * ch + 1] : L[i]; }
    for (int pos = 0; pos < n + lat; pos += block) { int b = std::min(block, n + lat - pos);
        if (fuzz > 0) { // parameter automation stress test: random settings every block
            static std::mt19937 rng(fuzz); auto U = [&](float a, float c) { return std::uniform_real_distribution<float>(a, c)(rng); };
            p.retuneMs = U(0, 50); p.strength = U(0, 1); p.humanize = U(0, 1); p.glideMs = U(0, 100); p.flexCents = U(0, 50);
            p.tuneRefCents = U(-50, 50); p.rootNote = (int)U(0, 11.99f); p.scale = (bleood::Scale)(int)U(0, 5.99f); p.mix = U(0.3f, 1.f); p.bypass = U(0, 1) < 0.1f;
        }
        eng.setParams(p); eng.process(&L[pos], ch > 1 ? &R[pos] : nullptr, b); }
    Wav o; o.sr = w.sr; o.ch = ch; o.d.resize((size_t)n * ch);
    for (int i = 0; i < n; ++i) { o.d[i * ch] = L[i + lat]; if (ch > 1) o.d[i * ch + 1] = R[i + lat]; }
    writeWav(argv[2], o);
    if (!glogPath.empty()) { FILE* f = fopen(glogPath.c_str(), "w"); for (auto& g : glog) fprintf(f, "%lld %.5f %.5f %.3f\n", g.S, g.Tout, g.ratio, g.T0); fclose(f); }
    fprintf(stderr, "ok: %d samples @ %d Hz, latency %d samples (%.1f ms)\n", n, w.sr, lat, 1000.0 * lat / w.sr);
    return 0;
}
