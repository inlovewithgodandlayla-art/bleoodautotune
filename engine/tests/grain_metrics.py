"""Exact engine metrics from the grain log (the engine's actual output pitch per grain) vs the known
target note of a synthetic test vocal. No pitch-tracker smearing is involved."""
import numpy as np

def load(grains, truth_path, amp_path, sr):
    g = np.loadtxt(grains, ndmin=2); S = g[:, 0].astype(int); Tout = g[:, 1]
    truth = np.load(truth_path); amp = np.load(amp_path)
    return S, Tout, truth, amp, sr

def grain_metrics(grains, truth_path, amp_path, sr=44100, ref_cents=0.0):
    S, Tout, truth, amp, sr = load(grains, truth_path, amp_path, sr)
    f0true = np.load(truth_path.replace('_truth.npy', '_f0true.npy'))
    out_midi = 69 + 12 * np.log2((sr / Tout) / 440.0)
    n = len(truth); ok = (S >= 0) & (S < n)
    S, Tout, out_midi = S[ok], Tout[ok], out_midi[ok]
    tr = truth[S]
    # drop grains where the singer's pitch is more than half a semitone from the intended note: the nearest
    # grid note is then a different note and 'error vs intended note' is meaningless (unavoidable ambiguity)
    with np.errstate(divide='ignore', invalid='ignore'):
        in_midi = 69 + 12 * np.log2(np.where(f0true[S] > 0, f0true[S], np.nan) / 440.0)
    amb = np.abs(in_midi - tr) * 100 > 48
    has = ~np.isnan(tr) & (amp[S] > 0.3) & ~amb
    err = (out_midi - tr) * 100.0
    r = {}
    e = err[has]
    r['grains_with_truth'] = int(has.sum())
    r['grains_within10c_pct'] = float((abs(e) < 10).mean() * 100)
    r['grains_within25c_pct'] = float((abs(e) < 25).mean() * 100)
    r['err_signed_p50'] = float(np.median(e)); r['err_abs_p50'] = float(np.percentile(abs(e), 50)); r['err_abs_p95'] = float(np.percentile(abs(e), 95)); r['err_abs_p99'] = float(np.percentile(abs(e), 99))
    # coverage: fraction of audible-voiced samples that are inside some grain's span
    aud = ~np.isnan(truth) & (amp > 0.3); cov = np.zeros(n, bool)
    for s, t in zip(S, Tout): cov[max(0, int(s - t / 2)):min(n, int(s + t / 2) + 1)] = True
    r['coverage_pct'] = float(cov[aud].mean() * 100)
    # segments of defined truth
    valid = ~np.isnan(truth); d = np.diff(valid.astype(int)); starts = list(np.where(d == 1)[0] + 1); ends = list(np.where(d == -1)[0] + 1)
    if valid[0]: starts = [0] + starts
    if valid[-1]: ends = ends + [n]
    # note boundaries inside voiced runs (grid note changes with no gap)
    chg = np.where(valid[1:] & valid[:-1] & (np.abs(np.diff(np.where(valid, truth, 0))) > 0.5))[0] + 1
    def first_good(t0, horizon_ms=600):
        i = np.searchsorted(S, t0); j = i
        while j < len(S) and S[j] < t0 + horizon_ms * sr / 1000:
            if abs(err[j]) < 10: return (S[j] - t0) / sr * 1000, j - i
            j += 1
        return None, j - i
    trans = []; inter = []
    for c in chg:
        dl, k = first_good(c)
        if dl is not None: trans.append(dl); inter.append(k)
    onsets = []
    for s0 in starts:
        a = np.where(amp[s0:s0 + int(0.2 * sr)] >= 0.3)[0]
        if len(a) == 0: continue
        t0 = s0 + a[0]; dl, k = first_good(t0)
        if dl is not None: onsets.append(dl)
    for name, arr in [('note_change_settle_ms', trans), ('onset_settle_ms', onsets)]:
        if len(arr):
            a = np.array(arr); r[name] = {'n': int(len(a)), 'p50': float(np.percentile(a, 50)), 'p90': float(np.percentile(a, 90)), 'max': float(a.max())}
    # steady state (>60 ms after a segment start)
    st = np.zeros(len(S), bool)
    for s0 in starts: st |= (S > s0 + 0.06 * sr) & (S < s0 + 10 * sr)
    es = err[has & st]
    if len(es): r['steady_err_abs_p50'] = float(np.percentile(abs(es), 50)); r['steady_err_abs_p95'] = float(np.percentile(abs(es), 95))
    return r


def click_metric(in_wav, out_wav, truth_path, amp_path):
    """Glitch/click score: ratio of short-time (1.5 ms) high-frequency energy to its local median, voiced parts only.
    Returns p99.9 and max for input and output; clicks show up as a much larger output max."""
    import numpy as np
    from scipy.io import wavfile
    from scipy import signal
    sr, xi = wavfile.read(in_wav); _, xo = wavfile.read(out_wav)
    truth = np.load(truth_path); amp = np.load(amp_path); vox = ~np.isnan(truth) & (amp > 0.3)
    res = {}
    for name, x in [('input', xi), ('output', xo)]:
        m = x.mean(1) if x.ndim > 1 else x
        hp = signal.sosfiltfilt(signal.butter(4, 6000, 'high', fs=sr, output='sos'), m)
        h = int(0.00075 * sr); w = 2 * h
        e = np.array([np.sqrt(np.mean(hp[i:i + w] ** 2)) for i in range(0, len(hp) - w, h)])
        med = signal.medfilt(e, 129) + 1e-6
        ratio = e / med; vm = vox[np.arange(len(e)) * h]
        # keep only frames whose neighbourhood is voiced (avoid consonant bursts)
        vm = np.convolve(vm.astype(float), np.ones(131), 'same') >= 131
        r = ratio[vm]
        res[name] = {'p999': float(np.percentile(r, 99.9)), 'max': float(r.max())}
    return res
