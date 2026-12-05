#!/usr/bin/env python3
"""BLEOODTUNE engine regression suite.  usage: run_tests.py path/to/bleoodtune_cli
Every check prints PASS/FAIL; exit code 1 if any fails. Thresholds are regression guardrails set from measured results
(see docs/TEST_RESULTS.md); the profile targets are reported separately by check_engine.py."""
import numpy as np, subprocess, sys, os, tempfile, json
from scipy.io import wavfile
sys.path.insert(0, os.path.dirname(__file__))
import make_test_vocal as mk
from grain_metrics import grain_metrics, click_metric

CLI = os.path.abspath(sys.argv[1]); W = tempfile.mkdtemp(prefix='bt_'); fails = []
def run(inp, out, *kv):
    r = subprocess.run([CLI, inp, out, *kv], capture_output=True, text=True)
    assert r.returncode == 0, r.stderr
def check(name, ok, detail=''):
    print(('PASS  ' if ok else 'FAIL  ') + name + (('  ' + detail) if detail else '')); 
    if not ok: fails.append(name)
def rd(p): return wavfile.read(p)

os.chdir(W)
mk.make('a.wav'); mk.make('fast.wav', seed=5, glide_ms=2, err=40); mk.make('clean.wav', ref_cents=0, vib=0, err=0, drift_c=0)
mk.make('v48.wav', sr=48000, dur=10, seed=3); mk.make('v96.wav', sr=96000, dur=10, seed=4)

# 1. block-size independence (bit exact)
run('a.wav', 'ref.wav', 'block=512'); _, ref = rd('ref.wav')
for b in [1, 7, 64, 480, 4096]:
    run('a.wav', 'b.wav', f'block={b}'); _, y = rd('b.wav')
    check(f'block size {b} identical to 512', np.array_equal(ref, y))
# 2. mix=0 and bypass are exact dry
_, x = rd('a.wav')
run('a.wav', 'm0.wav', 'mix=0'); _, y = rd('m0.wav'); check('mix=0 is exact dry', np.array_equal(x, y))
run('a.wav', 'bp.wav', 'bypass=1'); _, y = rd('bp.wav'); check('bypass is exact dry', np.array_equal(x, y))
# 3. accuracy / onsets / note changes at default settings
for name, tag in [('a', 'messy'), ('fast', 'fast changes')]:
    run(name + '.wav', name + '_o.wav', 'grainlog=g.txt')
    r = grain_metrics('g.txt', name + '_truth.npy', name + '_amp.npy', 44100, 0)
    check(f'{tag}: grains within 10 cents >= 95%', r['grains_within10c_pct'] >= 95, f"{r['grains_within10c_pct']:.1f}%")
    check(f'{tag}: steady-state error p95 <= 3 cents', r['steady_err_abs_p95'] <= 3, f"{r['steady_err_abs_p95']:.2f}")
    check(f'{tag}: voiced coverage >= 99%', r['coverage_pct'] >= 99, f"{r['coverage_pct']:.1f}%")
    check(f'{tag}: onset settle p90 <= 12 ms', r['onset_settle_ms']['p90'] <= 12, f"{r['onset_settle_ms']['p90']:.1f} ms")
    if name == 'fast':
        ch = r['note_change_settle_ms']
        check('fast changes: note-change settle p50 <= 10 ms', ch['p50'] <= 10, f"{ch['p50']:.1f} ms")
        check('fast changes: note-change settle p90 <= 20 ms', ch['p90'] <= 20, f"{ch['p90']:.1f} ms")
    c = click_metric(name + '.wav', name + '_o.wav', name + '_truth.npy', name + '_amp.npy')
    check(f'{tag}: no clicks introduced (out max <= 1.6 x in max)', c['output']['max'] <= 1.6 * c['input']['max'], f"{c['input']['max']:.1f} -> {c['output']['max']:.1f}")
# 4. in-tune audio is left alone
run('clean.wav', 'clean_o.wav', 'grainlog=g.txt')
r = grain_metrics('g.txt', 'clean_truth.npy', 'clean_amp.npy', 44100, 0)
check('clean in-tune input: grains within 10 cents >= 99%', r['grains_within10c_pct'] >= 99, f"{r['grains_within10c_pct']:.1f}%")
# 5. sample rates
for sr, f in [(48000, 'v48'), (96000, 'v96')]:
    run(f + '.wav', f + '_o.wav', 'grainlog=g.txt')
    r = grain_metrics('g.txt', f + '_truth.npy', f + '_amp.npy', sr, 0)
    check(f'{sr} Hz: grains within 10 cents >= 95%', r['grains_within10c_pct'] >= 95, f"{r['grains_within10c_pct']:.1f}%")
# 6. parameter automation stress (random params every block incl. bypass/mix)
for seed in [1, 2, 3]:
    run('a.wav', 'fz.wav', f'fuzz={seed}', 'block=256'); _, y = rd('fz.wav')
    c = click_metric('a.wav', 'fz.wav', 'a_truth.npy', 'a_amp.npy')
    check(f'automation stress seed {seed}: finite, peak < 3', bool(np.isfinite(y).all()) and np.abs(y).max() < 3, f"peak {np.abs(y).max():.2f}")
    check(f'automation stress seed {seed}: no clicks (out max <= 2.5 x in max)', c['output']['max'] <= 2.5 * c['input']['max'], f"{c['input']['max']:.1f} -> {c['output']['max']:.1f}")
# 7. degenerate inputs
rng = np.random.default_rng(1)
cases = {'silence': np.zeros((44100 * 2, 2)), 'noise': rng.normal(0, 0.3, (44100 * 2, 2)), 'clipped': np.clip(rng.normal(0, 2, (44100 * 2, 2)), -1, 1),
         'dc': np.full((44100 * 2, 2), 0.5), 'tiny': rng.normal(0, 1e-7, (44100 * 2, 2)), 'sine_mono': np.sin(2 * np.pi * 440 * np.arange(88200) / 44100) * 0.5}
for n, d in cases.items():
    wavfile.write(n + '.wav', 44100, d.astype(np.float32)); run(n + '.wav', n + '_o.wav'); _, y = rd(n + '_o.wav')
    check(f'degenerate input {n}: finite and bounded', bool(np.isfinite(y).all()) and np.abs(y).max() <= max(1.5 * np.abs(d).max(), 1e-3))

# 8. every control is connected to the DSP and moves the sound in the expected direction
def gm(name, *kv, ref=0):
    run(name + '.wav', name + '_c.wav', 'grainlog=g.txt', *kv)
    return grain_metrics('g.txt', name + '_truth.npy', name + '_amp.npy', 44100, ref)
base = gm('a'); fbase = gm('fast')
r = gm('a', 'strength=0');    check('control strength: 0 leaves the singer uncorrected (within10 < 60%)', r['grains_within10c_pct'] < 60, f"{r['grains_within10c_pct']:.1f}%")
r = gm('a', 'strength=0.6');  check('control strength: 60% corrects only part of the way (50% < within10 < base)', 50 < r['grains_within10c_pct'] < base['grains_within10c_pct'] - 3 or r['steady_err_abs_p95'] > 8, f"{r['grains_within10c_pct']:.1f}% p95 {r['steady_err_abs_p95']:.1f}")
r = gm('a', 'humanize=1');    check('control humanize: 100% puts natural movement back (steady p95 error >= 5 cents)', r['steady_err_abs_p95'] >= 5, f"{r['steady_err_abs_p95']:.1f} vs {base['steady_err_abs_p95']:.1f}")
r = gm('a', 'flexCents=30');  check('control flex: 30 cents leaves small deviations alone (steady p95 >= 8 cents)', r['steady_err_abs_p95'] >= 8, f"{r['steady_err_abs_p95']:.1f}")
r = gm('fast', 'glideMs=80'); check('control glide: 80 ms slows note changes (settle p50 >= 25 ms)', r['note_change_settle_ms']['p50'] >= 25, f"{r['note_change_settle_ms']['p50']:.1f} ms vs {fbase['note_change_settle_ms']['p50']:.1f}")
r = gm('fast', 'retuneMs=40'); check('control retune: 40 ms is slower than 2 ms (settle p50 >= 40 ms)', r['note_change_settle_ms']['p50'] >= 40, f"{r['note_change_settle_ms']['p50']:.1f} ms")
r = gm('a', 'tuneRef=30');    check('control tune reference: +30 cents moves the output grid by +30 cents', abs(r['err_signed_p50'] - 30) <= 3, f"median error {r['err_signed_p50']:.1f}")
r = gm('a', 'tuneRef=-25');   check('control tune reference: -25 cents moves the output grid by -25 cents', abs(r['err_signed_p50'] + 25) <= 3, f"median error {r['err_signed_p50']:.1f}")
# the synthetic vocal sings the notes of A natural minor (= C major)
r = gm('a', 'scale=2', 'root=9'); check('control key/scale: A natural minor matches the sung notes (within10 >= 95%)', r['grains_within10c_pct'] >= 95, f"{r['grains_within10c_pct']:.1f}%")
r = gm('a', 'scale=1', 'root=0'); check('control key/scale: C major (same notes) matches (within10 >= 95%)', r['grains_within10c_pct'] >= 95, f"{r['grains_within10c_pct']:.1f}%")
r = gm('a', 'scale=2', 'root=1'); check('control key: C# natural minor is a different key (within10 < 70%)', r['grains_within10c_pct'] < 70, f"{r['grains_within10c_pct']:.1f}%")
r = gm('a', 'scale=4', 'root=9'); check('control scale: A minor pentatonic leaves two sung notes out (within10 < 90%)', r['grains_within10c_pct'] < 90, f"{r['grains_within10c_pct']:.1f}%")
run('a.wav', 'mx.wav', 'mix=0.5'); _, y = rd('mx.wav'); _, ya = rd('ref.wav'); _, xa = rd('a.wav')
check('control mix: 50% sits between dry and wet', not np.array_equal(y, xa) and not np.array_equal(y, ya) and np.allclose(y, 0.5 * xa + 0.5 * ya, atol=0.02))
run('a.wav', 'gt.wav', 'gateDb=-5'); _, y = rd('gt.wav'); check('control gate: a high gate keeps the voice dry (exact input)', np.array_equal(y, xa))
print('\n%d check(s) failed' % len(fails) if fails else '\nALL CHECKS PASSED'); sys.exit(1 if fails else 0)
