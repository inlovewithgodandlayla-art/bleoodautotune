"""Synthetic 'sung' test vocal: glottal-pulse source + 3 formants, off-pitch notes with vibrato,
drift and short glides, plus noise bursts (consonants). Deterministic (seeded)."""
import numpy as np, sys
from scipy.io import wavfile
from scipy import signal

def make(path, sr=44100, dur=24.0, ref_cents=0.0, seed=7, vib=0.25, err=45.0, drift_c=0.08, glide_ms=25):
    rng = np.random.default_rng(seed)
    n = int(sr * dur); t = np.arange(n) / sr
    scale = [0, 2, 3, 5, 7, 8, 10]            # C natural minor, notes above A3
    notes = []; pos = 0.5
    f0c = np.zeros(n); amp = np.zeros(n); noise = np.zeros(n); truth = np.full(n, np.nan)
    prev_m = None
    while pos < dur - 1.0:
        L = rng.uniform(0.25, 0.7)
        deg = rng.choice(scale); octv = rng.choice([57, 69]) ; k = octv + deg  # MIDI note numbers
        off = rng.uniform(-err, err) if err > 0 else 0.0                                              # singer error, cents
        i0, i1 = int(pos * sr), int(min(pos + L, dur) * sr)
        grid_m = k + ref_cents / 100.0
        m = np.full(i1 - i0, grid_m + off / 100.0)
        tt = np.arange(i1 - i0) / sr
        vibr = np.clip((tt - 0.12) / 0.15, 0, 1) * vib * np.sin(2 * np.pi * rng.uniform(5, 6.2) * tt)
        m = m + vibr
        if prev_m is not None:                                                  # 25 ms glide from previous note
            g = int(glide_ms / 1000.0 * sr); g = min(g, len(m))
            m[:g] = prev_m + (m[:g] - prev_m) * (0.5 - 0.5 * np.cos(np.pi * np.arange(g) / g))
        prev_m = m[-1]
        f0c[i0:i1] = 440 * 2 ** ((m - 69) / 12)
        truth[i0:i1] = grid_m
        env = np.minimum(1, np.minimum(tt / 0.02, (L - tt) / 0.04)).clip(0, 1)
        amp[i0:i1] = env
        pos += L
        if rng.random() < 0.5:                                                  # consonant burst
            gap = rng.uniform(0.06, 0.12); j0, j1 = int(pos * sr), int(min(pos + gap, dur) * sr)
            noise[j0:j1] = 1.0; pos += gap; prev_m = None
        else:
            pos += 0.0
    drift = np.cumsum(rng.normal(0, 1, n)); drift = signal.sosfiltfilt(signal.butter(2, 1.5, 'low', fs=sr, output='sos'), drift)
    drift = drift / (np.abs(drift).max() + 1e-9) * drift_c                         # drift, semitones
    f0 = f0c * 2 ** (drift / 12)
    phase = np.cumsum(f0) / sr
    # glottal-like pulse: derivative of a skewed pulse train via additive harmonics (band-limited)
    src = np.zeros(n)
    for h in range(1, 40):
        fh = f0 * h
        a = (1.0 / h ** 1.6) * (fh < sr * 0.45)
        src += a * np.sin(2 * np.pi * h * phase)
    voiced = src * amp
    # formants (vowel-ish)
    y = voiced
    for fc, bw, g in [(700, 90, 1.0), (1500, 110, 0.7), (2600, 160, 0.4)]:
        sos = signal.butter(2, [fc - bw, fc + bw], 'band', fs=sr, output='sos'); y = y + g * signal.sosfilt(sos, voiced)
    y = y / (np.abs(y).max() + 1e-9) * 0.5
    nz = signal.sosfilt(signal.butter(2, 3000, 'high', fs=sr, output='sos'), rng.normal(0, 1, n)) * noise * 0.12
    out = (y + nz).astype(np.float32)
    wavfile.write(path, sr, np.stack([out, out], 1))
    np.save(path.replace('.wav', '_truth.npy'), truth)
    np.save(path.replace('.wav', '_f0true.npy'), f0 * (amp > 0.5))
    np.save(path.replace('.wav', '_amp.npy'), amp)
    return path

if __name__ == '__main__':
    a = sys.argv
    make(a[1] if len(a) > 1 else 'test_in.wav', ref_cents=float(a[2]) if len(a) > 2 else 0.0,
         **({'vib': 0.0, 'err': 0.0, 'drift_c': 0.0} if (len(a) > 3 and a[3] == 'clean') else {}))
