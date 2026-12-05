#pragma once
// BLEOODTUNE engine: detector -> corrector -> peak-aligned PSOLA shifter.
// Header-only, no JUCE dependency, no allocation inside process() (except when a test grain log is attached).
// Latency is fixed: latencySamples().
#include <vector>
#include <cmath>
#include <algorithm>
#include "Params.h"
#include "PitchDetector.h"
#include "Corrector.h"

namespace bleood {

struct GrainLog { long long S; float Tout, ratio, T0; };   // test/diagnostic only

class Engine {
public:
    void prepare(double sampleRate) {
        sr = sampleRate;
        lat = (int)std::lround(1792.0 * sr / 44100.0);
        det.prepare(sr, kMinHz, kMaxHz);
        inL.assign(RING, 0.f); inR.assign(RING, 0.f);
        accL.assign(ACC, 0.f); accR.assign(ACC, 0.f);
        smoothCoef = 1.0f - std::exp(-1.0f / (0.010f * (float)sr));
        vmCoef = 1.0f - std::exp(-1.0f / (0.006f * (float)sr));
        reset();
    }
    void reset() {
        det.reset(); cor.reset();
        std::fill(inL.begin(), inL.end(), 0.f); std::fill(inR.begin(), inR.end(), 0.f);
        std::fill(accL.begin(), accL.end(), 0.f); std::fill(accR.begin(), accR.end(), 0.f);
        wc = 0; cfN = 0; grainActive = false; S = 0.0; vm = 0.0f; pol = 1;
        mixS = params.mix; activeS = params.bypass ? 0.f : 1.f; refSm = params.tuneRefCents;
        for (auto& c : cf) c = ControlFrame();
    }
    // Safe to call from the audio thread at the start of every block (no allocation).
    void setParams(const Params& p) { params = p; }
    const Params& getParams() const { return params; }
    int latencySamples() const { return lat; }
    void setGrainLog(std::vector<GrainLog>* l) { glog = l; }
    const ControlFrame& lastControl() const { return cf[(cfN - 1) & 63]; }

    // In-place. R may be nullptr for mono.
    void process(float* L, float* R, int n) {
        for (int i = 0; i < n; ++i) {
            const float xl = L[i], xr = R ? R[i] : xl;
            inL[wc & RM] = xl; inR[wc & RM] = xr; ++wc;
            mixS += (params.mix - mixS) * smoothCoef;
            activeS += ((params.bypass ? 0.f : 1.f) - activeS) * smoothCoef;
            PitchFrame fr;
            if (det.push(0.5f * (xl + xr), fr)) {
                const double dt = (double)det.hopSamples() / sr;
                refSm += ((double)params.tuneRefCents - refSm) * (1.0 - std::exp(-dt / 0.03));
                Params pc = params; pc.tuneRefCents = (float)refSm;
                cf[cfN & 63] = cor.process(fr, pc, sr, det.hopSamples()); ++cfN;
            }
            const long long t = wc - 1 - lat;
            float oL = 0.f, oR = 0.f;
            if (t >= 0) render(t, oL, oR);
            L[i] = oL; if (R) R[i] = oR;
        }
    }

private:
    static constexpr int RING = 1 << 15, RM = RING - 1, ACC = 1 << 13, AM = ACC - 1;
    double sr = 44100.0; int lat = 1792;
    Params params;
    PitchDetector det; Corrector cor;
    std::vector<float> inL, inR, accL, accR;
    long long wc = 0;
    ControlFrame cf[64]; long long cfN = 0;
    bool haveLastGrain = false; float lastT0g = 0.f, lastOutS = 69.f; int gJump = 0;
    bool grainActive = false; double S = 0.0; float vm = 0.0f, vmCoef = 0.01f, smoothCoef = 0.01f, mixS = 1.f, activeS = 1.f; int pol = 1;
    double refSm = 0.0;
    std::vector<GrainLog>* glog = nullptr;

    // Control value for time t. If the voice has not been detected yet at t but is detected within the
    // next few ms (we have look-ahead), use that frame so note onsets are corrected from their first grain.
    bool lookup(long long t, ControlFrame& out) const {
        const long long lim = t + det.hopSamples() / 2;
        const long long ahead = (long long)(0.013 * sr);
        long long k0 = -1;
        for (long long k = cfN - 1; k >= 0 && k >= cfN - 64; --k) { if (cf[k & 63].t <= lim) { k0 = k; break; } }
        if (k0 >= 0 && cf[k0 & 63].voiced) { out = cf[k0 & 63]; return true; }
        for (long long k = (k0 >= 0 ? k0 + 1 : std::max<long long>(0, cfN - 64)); k < cfN; ++k) {
            const ControlFrame& c = cf[k & 63];
            if (c.t > lim + ahead) break;
            if (c.voiced) { out = c; return true; }
        }
        if (k0 >= 0) { out = cf[k0 & 63]; return true; }
        return false;
    }
    float mono(long long idx) const { return 0.5f * (inL[idx & RM] + inR[idx & RM]); }

    static inline float cubic(const std::vector<float>& v, long long base, float f) {
        const float y0 = v[(base - 1) & RM], y1 = v[base & RM], y2 = v[(base + 1) & RM], y3 = v[(base + 2) & RM];
        return y1 + 0.5f * f * (y2 - y0 + f * (2.f * y0 - 5.f * y1 + 4.f * y2 - y3 + f * (3.f * (y1 - y2) + y3 - y0)));
    }

    void schedule(double Sd, int Tg, float r, long long t) {
        const long long Sg = (long long)std::llround(Sd);
        long long lo = Sg - Tg / 2, hi = Sg + Tg / 2;
        const long long maxC = wc - 3 - Tg;
        if (hi > maxC) hi = maxC;
        if (lo > hi) lo = hi;
        long long c = std::min(std::max(Sg, lo), hi);
        float bestV = -1e30f;
        for (long long k = lo; k <= hi; ++k) {
            const float v = pol * (mono(k - 1) + 2.f * mono(k) + mono(k + 1));
            if (v > bestV) { bestV = v; c = k; }
        }
        double delta = 0.0;
        {
            auto sm = [&](long long k) { return pol * (mono(k - 1) + 2.f * mono(k) + mono(k + 1)); };
            const double y0 = sm(c - 1), y1 = sm(c), y2 = sm(c + 1), den = y0 - 2 * y1 + y2;
            if (c > lo && c < hi && std::fabs(den) > 1e-9) delta = std::max(-0.5, std::min(0.5, 0.5 * (y0 - y2) / den));
        }
        const double shiftSrc = delta + ((double)Sg - Sd);
        const double fl = std::floor(shiftSrc);
        const float frac = (float)(shiftSrc - fl);
        const long long off = (long long)fl;
        const float g = 1.0f / r;
        const float pi = 3.14159265358979f;
        const float wShift = (float)((double)Sg - Sd);
        for (int i = -Tg; i < Tg; ++i) {
            const long long pos = Sg + i;
            if (pos < t) continue;
            const float x = ((float)i + wShift) / (float)Tg;
            if (x <= -1.f || x >= 1.f) continue;
            const float w = 0.5f * (1.0f + std::cos(pi * x)) * g;
            accL[pos & AM] += w * cubic(inL, c + i + off, frac);
            accR[pos & AM] += w * cubic(inR, c + i + off, frac);
        }
    }

    void render(long long t, float& oL, float& oR) {
        ControlFrame c; const bool have = lookup(t, c);
        const bool voiced = have && c.voiced && c.T0 > 8.0f;
        if (voiced) {
            int Tg = (int)std::lround(c.T0);
            Tg = std::min(Tg, (int)(lat / 2.7));
            if (!grainActive) {
                grainActive = true; S = (double)t; haveLastGrain = false; gJump = 0;
                float mx = -1e30f, mn = 1e30f;
                for (long long k = t - Tg; k <= t + Tg && k < wc; ++k) { const float v = mono(k); mx = std::max(mx, v); mn = std::min(mn, v); }
                pol = (mx >= -mn) ? 1 : -1;
            }
            int guard = 0;
            while (S - Tg <= (double)t && guard++ < 4) {
                ControlFrame cs = c; lookup((long long)std::llround(S), cs);
                float T0s = (cs.T0 > 8.0f) ? cs.T0 : c.T0;
                float outS = cs.outSemis;
                // grain-level sanity: a voice does not jump more than ~2 semitones in one grain; hold the previous
                // grain's values for up to 2 grains, then accept (real leaps get through ~10 ms later)
                if (haveLastGrain && std::fabs(std::log2(T0s / lastT0g)) > 0.17) {
                    if (++gJump < 3) { T0s = lastT0g; outS = lastOutS; } else gJump = 0;
                } else gJump = 0;
                lastT0g = T0s; lastOutS = outS; haveLastGrain = true;
                double Tout = (double)sr / (440.0 * std::pow(2.0, ((double)outS - 69.0) / 12.0));
                double r = (double)T0s / Tout;
                r = std::min(1.30, std::max(0.77, r)); Tout = (double)T0s / r;
                const int Tgs = std::min((int)std::lround(T0s), (int)(lat / 2.7));
                if (glog) glog->push_back({(long long)std::llround(S), (float)Tout, (float)r, T0s});
                schedule(S, Tgs, (float)r, t);
                S += Tout;
            }
        } else grainActive = false;

        const float wl = accL[t & AM], wr = accR[t & AM];
        accL[t & AM] = 0.f; accR[t & AM] = 0.f;
        const float dl = inL[t & RM], dr = inR[t & RM];
        vm += ((voiced ? 1.0f : 0.0f) - vm) * vmCoef;
        const float m = mixS * activeS;
        const float pl = dl * (1.f - vm) + wl * vm, pr = dr * (1.f - vm) + wr * vm;
        oL = dl * (1.f - m) + pl * m;
        oR = dr * (1.f - m) + pr * m;
    }
};

} // namespace bleood
