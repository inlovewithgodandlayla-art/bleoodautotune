#pragma once
// YIN-style monophonic pitch detector, run on a 2x/4x-decimated copy of the signal and
// refined at the native rate. Real-time safe: all memory is allocated in prepare().
#include <vector>
#include <cmath>
#include <algorithm>

namespace bleood {

struct PitchFrame {
    long long centerTime = 0;  // absolute native-sample index the estimate refers to
    float f0 = 0.0f;
    float conf = 0.0f;
    float rms = 0.0f;
    bool  voiced = false;
};

class PitchDetector {
public:
    void prepare(double sampleRate, float minHz, float maxHz) {
        sr = sampleRate;
        D = std::max(1, (int)std::floor(sr / 20000.0));
        srd = sr / D;
        wd = (int)std::lround(0.0218 * srd);
        tauMin = std::max(2, (int)std::floor(srd / maxHz));
        tauMax = (int)std::ceil(srd / minHz) + 1;
        hopDec = 64;
        hopNative = hopDec * D;
        nat.assign(NAT, 0.0f);
        dec.assign(DEC, 0.0f);
        ntaps = 31;
        h.assign(ntaps, 0.0f);
        const double fc = 0.45 / D, pi = 3.14159265358979323846;
        double sum = 0;
        for (int k = 0; k < ntaps; ++k) {
            double x = k - (ntaps - 1) * 0.5;
            double s = (x == 0.0) ? 2.0 * fc : std::sin(2.0 * pi * fc * x) / (pi * x);
            double w = 0.5 - 0.5 * std::cos(2.0 * pi * k / (ntaps - 1));
            h[k] = (float)(s * w); sum += h[k];
        }
        for (auto& v : h) v = (float)(v / sum);
        L = wd + tauMax;
        scratch.assign(L + 4, 0.0f);
        d.assign(tauMax + 2, 0.0f);
        cmnd.assign(tauMax + 2, 1.0f);
        reset();
    }
    void reset() {
        std::fill(nat.begin(), nat.end(), 0.0f);
        std::fill(dec.begin(), dec.end(), 0.0f);
        nPos = 0; dPos = 0; sinceFrame = 0; prevF0 = 0.0; prevAge = 99; overrideCount = 0;
    }
    int hopSamples() const { return hopNative; }

    // Feed one native-rate mono sample. Returns true when a new frame is available in `out`.
    bool push(float m, PitchFrame& out) {
        nat[nPos & NM] = m; ++nPos;
        if (nPos % D != 0) return false;
        float y = 0.0f;
        for (int k = 0; k < ntaps; ++k) y += h[k] * nat[(nPos - 1 - k) & NM];
        dec[dPos & DM] = y; ++dPos;
        if (++sinceFrame < hopDec) return false;
        sinceFrame = 0;
        if (dPos < L + ntaps || nPos < (long long)(wd * D + (tauMax + 4) * D)) return false;
        compute(out);
        return true;
    }

private:
    static constexpr int NAT = 8192, NM = NAT - 1, DEC = 2048, DM = DEC - 1;
    double sr = 44100, srd = 22050;
    int D = 2, wd = 480, tauMin = 24, tauMax = 316, hopDec = 64, hopNative = 128, ntaps = 31, L = 796;
    long long nPos = 0, dPos = 0; int sinceFrame = 0; double prevF0 = 0.0; int prevAge = 99, overrideCount = 0;
    std::vector<float> nat, dec, h, scratch, d, cmnd;

    void compute(PitchFrame& out) {
        for (int i = 0; i < L; ++i) scratch[i] = dec[(dPos - L + i) & DM];
        const float* a = &scratch[L - wd];
        double run = 0.0;
        cmnd[0] = 1.0f;
        for (int tau = 1; tau <= tauMax; ++tau) {
            const float* b = &scratch[L - wd - tau];
            float acc = 0.0f;
            for (int j = 0; j < wd; ++j) { float v = a[j] - b[j]; acc += v * v; }
            run += acc;
            cmnd[tau] = (run > 1e-12) ? (float)(acc * tau / run) : 1.0f;
        }
        // candidate dips (local minima of the normalised difference function)
        struct Cand { int tau; float v; } cands[10]; int nc = 0;
        for (int tau = tauMin; tau < tauMax - 1 && nc < 10; ++tau)
            if (cmnd[tau] < 0.3f && cmnd[tau] <= cmnd[tau - 1] && cmnd[tau] < cmnd[tau + 1]) cands[nc++] = {tau, cmnd[tau]};
        int best = -1; float minv = 1.0f;
        if (nc > 0) {
            int ci = -1;
            for (int i = 0; i < nc; ++i) if (cands[i].v < 0.15f) { ci = i; break; }          // classic "first dip"
            if (ci < 0) { ci = 0; for (int i = 1; i < nc; ++i) if (cands[i].v < cands[ci].v) ci = i; }
            // continuity prior: prefer a dip within 2.5 semitones of the previous voiced pitch
            // The prior may only override the unbiased choice for 2 frames in a row, so real octave leaps still get through.
            if (prevAge <= 8 && prevF0 > 0.0) {
                const double tauPrev = srd / prevF0; int ni = -1;
                for (int i = 0; i < nc; ++i)
                    if (std::fabs(std::log2(cands[i].tau / tauPrev)) <= 2.5 / 12.0 && (ni < 0 || cands[i].v < cands[ni].v)) ni = i;
                if (ni >= 0 && ni != ci && cands[ni].v <= cands[ci].v + 0.15f && overrideCount < 2) { ci = ni; ++overrideCount; }
                else overrideCount = 0;
            } else overrideCount = 0;
            best = cands[ci].tau; minv = cands[ci].v;
        }
        // level
        const int Wn = wd * D;
        double e = 0.0;
        for (int j = 0; j < Wn; ++j) { float v = nat[(nPos - 1 - j) & NM]; e += (double)v * v; }
        out.rms = (float)std::sqrt(e / Wn);

        out.voiced = false; out.f0 = 0; out.conf = 1.0f - minv; out.centerTime = nPos - Wn;
        if (best < 2 || best >= tauMax - 1 || minv > 0.2f) { ++prevAge; return; }

        // sub-sample at decimated rate
        double c0 = cmnd[best - 1], c1 = cmnd[best], c2 = cmnd[best + 1];
        double den = c0 - 2 * c1 + c2;
        double tauD = best + ((std::fabs(den) > 1e-9) ? 0.5 * (c0 - c2) / den : 0.0);

        // refine at native rate
        int t0 = (int)std::lround(tauD * D);
        double bestV = 1e30; int bi = t0; double vals[7];
        for (int k = -3; k <= 3; ++k) {
            int tau = t0 + k; double acc = 0.0;
            for (int j = 0; j < Wn; ++j) { float v = nat[(nPos - 1 - j) & NM] - nat[(nPos - 1 - j - tau) & NM]; acc += (double)v * v; }
            vals[k + 3] = acc;
            if (acc < bestV) { bestV = acc; bi = k; }
        }
        double tauN = t0 + bi;
        if (bi > -3 && bi < 3) {
            double v0 = vals[bi + 2], v1 = vals[bi + 3], v2 = vals[bi + 4];
            double dn = v0 - 2 * v1 + v2;
            if (std::fabs(dn) > 1e-12) tauN += 0.5 * (v0 - v2) / dn;
        }
        out.f0 = (float)(sr / tauN);
        out.voiced = true; prevF0 = out.f0; prevAge = 0;
        out.centerTime = nPos - (long long)((Wn + tauN) * 0.5 + 0.00227 * sr); // 2.3 ms empirical timing bias (measured vs synthetic ground truth)
    }
};

} // namespace bleood
