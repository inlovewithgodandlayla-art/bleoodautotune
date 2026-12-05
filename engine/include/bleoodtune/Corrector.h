#pragma once
// Control stage: picks the target note and produces the absolute pitch the output should have.
#include <cmath>
#include <algorithm>
#include "Params.h"
#include "Scales.h"
#include "PitchDetector.h"

namespace bleood {

struct ControlFrame {
    long long t = 0;          // absolute sample time this frame applies to
    float T0 = 0.0f;          // source period in samples
    float outSemis = 69.0f;   // absolute MIDI-style pitch the output should have
    float inSemis = 69.0f;    // detected input pitch (absolute)
    float centsCorr = 0.0f;   // outSemis - inSemis, in cents
    int   targetNote = 0;     // target note (MIDI number, grid-relative)
    bool  voiced = false;     // true only when the estimate is stable AND the needed shift is plausible
};

class Corrector {
public:
    Corrector() { reset(); }
    void reset() {
        haveLast = false; pendCount = 0; holdCount = 0; voicedState = false; haveTarget = false;
        pSm = 69.0; lastM = 0.0; tpSlew = 0.0; lastT0 = 0.0f; xMean = 0.0; lastIn = 69.0; prevTarget = 0; nHist = 0; reliable = false;
    }

    ControlFrame process(const PitchFrame& f, const Params& p, double sr, int hopSamples) {
        const double dt = (double)hopSamples / sr;
        ControlFrame o; o.t = f.centerTime;
        const float gate = std::pow(10.0f, p.gateDb / 20.0f);
        bool ok = f.voiced && f.f0 >= kMinHz && f.f0 <= kMaxHz && f.rms >= gate;
        double m = 0.0;
        if (ok) {
            m = 69.0 + 12.0 * std::log2((double)f.f0 / 440.0) - p.tuneRefCents / 100.0;
            if (haveLast && holdCount < 4 && std::fabs(m - lastM) > 2.5) {
                // jump guard: a big jump must be confirmed by a second, agreeing frame
                if (pendCount > 0 && std::fabs(m - pendM) < 1.0) { ++pendCount; hist[0] = pendM; hist[1] = m; nHist = 2; }
                else { pendM = m; pendCount = 1; }
                if (pendCount < 2) ok = false;
            } else pendCount = 0;
        }
        if (ok) {
            holdCount = 0; voicedState = true; pendCount = 0;
            lastM = m; haveLast = true; lastT0 = (float)(sr / f.f0);
            // stability gate: the last two accepted estimates must agree within 1.2 semitones
            if (nHist == 0 || std::fabs(m - hist[nHist - 1]) > 1.2) { hist[0] = m; nHist = 1; }
            else if (nHist == 1) { hist[1] = m; nHist = 2; }
            else { hist[0] = hist[1]; hist[1] = m; }
            const bool stable = (nHist >= 2);

            // nearest allowed note, with hysteresis against flicker at the boundary
            const int base = (int)std::floor(m);
            int best = base; double bd = 1e9;
            for (int k = base - 2; k <= base + 3; ++k) {
                if (!scaleAllows(p.scale, ((k + 120) - p.rootNote) % 12)) continue;
                const double dd = std::fabs(m - k);
                if (dd < bd) { bd = dd; best = k; }
            }
            if (haveTarget && prevTarget != best && scaleAllows(p.scale, ((prevTarget + 120) - p.rootNote) % 12)) {
                if (std::fabs(m - prevTarget) <= bd + 0.12) best = prevTarget;
            }
            const bool first = !haveTarget;
            if (first) { tpSlew = best; haveTarget = true; xMean = m; }
            else if (best != prevTarget) xMean = m;          // new note: restart the "natural movement" reference
            prevTarget = best;
            if (p.glideMs > 0.5f) tpSlew += (best - tpSlew) * (1.0 - std::exp(-dt / (p.glideMs * 0.001)));
            else tpSlew = best;

            double dev = tpSlew - m;
            const double flex = p.flexCents / 100.0;
            if (flex > 0.0) { const double a = std::fabs(dev); dev = (a <= flex) ? 0.0 : (dev > 0 ? a - flex : -(a - flex)); }
            const double xAbs = m + p.tuneRefCents / 100.0;
            xMean += (m - xMean) * (1.0 - std::exp(-dt / 0.15));
            const double xHp = std::max(-0.5, std::min(0.5, m - xMean));        // fast movement around the note
            const double pDes = xAbs + p.strength * dev + p.humanize * xHp;
            const double a = (p.retuneMs <= 0.2f) ? 1.0 : 1.0 - std::exp(-dt / (p.retuneMs * 0.001));
            if (first) pSm = pDes; else pSm += a * (pDes - pSm);
            lastIn = xAbs;
            reliable = stable && std::fabs(pSm - xAbs) <= 4.0;   // 4 semitones max shift; otherwise stay dry
        } else {
            ++holdCount;
            reliable = false;
            if (holdCount > 14) { voicedState = false; haveLast = false; haveTarget = false; nHist = 0; }
        }
        o.voiced = voicedState && reliable;
        o.T0 = lastT0;
        o.outSemis = (float)pSm;
        o.inSemis = (float)lastIn;
        o.centsCorr = (float)((pSm - lastIn) * 100.0);
        o.targetNote = prevTarget;
        return o;
    }

private:
    bool haveLast = false, voicedState = false, haveTarget = false, reliable = false;
    double hist[2] = {0, 0}; int nHist = 0;
    int pendCount = 0, holdCount = 0, prevTarget = 0;
    double lastM = 0, pendM = 0, tpSlew = 0, pSm = 69, xMean = 0, lastIn = 69; float lastT0 = 0;
};

} // namespace bleood
