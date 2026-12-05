"""Run the CLI on a test vocal and score the result against the BLEOODTUNE profile targets
(BleoodPlugin/1_BLEOODTUNE/profile.json -> validation_targets_for_engine)."""
import numpy as np, subprocess, sys, json
from scipy.io import wavfile
from scipy import signal

def yin(x, sr, fmin=70, fmax=700, hop=441, win=2048, thr=0.15):
    tmin, tmax = int(sr / fmax), int(sr / fmin); f0 = []; conf = []
    for s in range(0, len(x) - win - tmax, hop):
        fr = x[s:s + win + tmax]
        if np.sqrt(np.mean(fr ** 2)) < 0.01: f0.append(np.nan); conf.append(0); continue
        w = fr[:win]; nn = len(fr)
        cc = np.fft.irfft(np.fft.rfft(fr, 2 * nn) * np.conj(np.fft.rfft(w, 2 * nn)))[:tmax + 1]
        e = np.cumsum(fr ** 2); ew = np.sum(w ** 2)
        d = np.array([ew + (e[t + win - 1] - (e[t - 1] if t > 0 else 0)) - 2 * cc[t] for t in range(tmax + 1)])
        cm = np.ones_like(d); cm[1:] = d[1:] * np.arange(1, len(d)) / np.maximum(np.cumsum(d[1:]), 1e-9)
        t = None
        for i in range(tmin, tmax):
            if cm[i] < thr:
                while i + 1 < tmax and cm[i + 1] < cm[i]: i += 1
                t = i; break
        if t is None: f0.append(np.nan); conf.append(0)
        else:
            c0, c1, c2 = cm[t - 1], cm[t], cm[t + 1]; den = c0 - 2 * c1 + c2
            tt = t + (0.5 * (c0 - c2) / den if abs(den) > 1e-9 else 0)
            f0.append(sr / tt); conf.append(1 - c1)
    return np.array(f0), np.array(conf)

def metrics(x, sr, ref_cents=0.0):
    m = x.mean(1) if x.ndim > 1 else x
    b, a = signal.butter(4, [100, 3500], 'band', fs=sr); v = signal.filtfilt(b, a, m)
    f0, c = yin(v, sr, hop=int(sr * 0.01)); ok = (c > 0.8) & ~np.isnan(f0)
    midi = np.where(ok, 69 + 12 * np.log2(np.where(ok, f0, 1) / 440), np.nan)
    dev = ((midi - ref_cents / 100 + 0.5) % 1.0 - 0.5) * 100; dv = dev[ok]
    r = {'voiced_frames': int(ok.sum()), 'within10c_pct': float((abs(dv) < 10).mean() * 100),
         'within5c_pct': float((abs(dv) < 5).mean() * 100), 'median_abs_dev_c': float(np.median(abs(dv)))}
    n = len(midi); i = 0; res = []; widths = []
    while i < n:
        if ok[i]:
            j = i
            while j + 1 < n and ok[j + 1]: j += 1
            seg = midi[i:j + 1]
            if len(seg) >= 10:
                s = 0
                for t in range(1, len(seg) + 1):
                    if t == len(seg) or abs(seg[t] - np.median(seg[s:t])) > 0.5:
                        if t - s >= 8: res.append(np.std(seg[s:t]) * 100)
                        s = t
                ms = signal.medfilt(seg, 3); d = np.diff(ms); k = 0
                while k < len(d):
                    if abs(d[k]) > 0.15:
                        s0 = k; tot = 0
                        while k < len(d) and abs(d[k]) > 0.15 and np.sign(d[k]) == np.sign(d[s0]): tot += d[k]; k += 1
                        if abs(tot) >= 0.8: widths.append((k - s0) * 10)
                    else: k += 1
            i = j + 1
        else: i += 1
    r['plateau_std_c_median'] = float(np.median(res)) if res else None
    w = np.array(widths); r['big_steps'] = len(w)
    r['steps_le10ms_pct'] = float((w <= 10).mean() * 100) if len(w) else None
    r['p90_transition_ms'] = float(np.percentile(w, 90)) if len(w) else None
    return r

if __name__ == '__main__':
    cli, inp, outp = sys.argv[1], sys.argv[2], sys.argv[3]; extra = sys.argv[4:]
    ref = 0.0
    for e in extra:
        if e.startswith('tuneRef='): ref = float(e.split('=')[1])
    print(subprocess.run([cli, inp, outp] + extra, capture_output=True, text=True).stderr.strip())
    sr, xi = wavfile.read(inp); _, xo = wavfile.read(outp)
    a = metrics(xi, sr, ref); b = metrics(xo, sr, ref)
    print(json.dumps({'input': a, 'output': b}, indent=1))
    T = {'within10c_pct': ('>=', 74), 'plateau_std_c_median': ('<=', 5), 'steps_le10ms_pct': ('>=', 78), 'p90_transition_ms': ('<=', 40)}
    for k, (op, v) in T.items():
        val = b[k]; ok = (val is not None) and (val >= v if op == '>=' else val <= v)
        print(f"{'PASS' if ok else 'FAIL'}  {k}: {val if val is None else round(val,1)}  (target {op} {v})")
