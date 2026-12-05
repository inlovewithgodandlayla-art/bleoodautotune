# Test results (engine, v0.2)

Full log: `test_log_engine.txt` (69 checks, 0 failed, run on Linux/g++ -O2).
Run them yourself: `python3 engine/tests/run_tests.py ./bleoodtune_cli` after building `engine/tools/bleoodtune_cli.cpp`.

## What is tested
- Same output for any block size (1 to 4096 samples), bit-exact
- Mix 0 and Bypass return the input exactly; high Gate leaves the voice dry
- Accuracy on synthetic off-pitch vocals (vibrato, drift, consonants, 44.1/48/96 kHz): ~98-99 % of output grains within 10 cents of the target note, steady-state error p95 about 1.3 cents, voiced coverage 100 %
- Note onsets: settle time p90 under 7 ms; instant note changes: settle p50 9.3 ms / p90 18.6 ms
- No clicks added (high-frequency burst metric, also under random parameter automation every block)
- Silence, noise, clipped noise, DC, tiny signals, mono: finite and bounded output
- Every control changes the sound in the expected direction (strength, humanize, flex, glide, retune, tune reference, key, scale, mix, gate)
- Plugin-control to engine-parameter mapping (no JUCE needed): defaults match, each control drives exactly one parameter

## Not met / limits (honest list)
- Profile target "78 % of note changes within 10 ms" as measured with the YIN tracker: 4 % on slow-glide synthetic input, 29 % on fast-glide input. Exact grain-level measurement shows output settles in 1.6-9 ms median when the input note changes instantly; with slow natural glides the output cannot move before the singer crosses the note boundary.
- Real stacked/processed vocal stems (the four reference stems, already tuned): 0.4-2.9 % of grains still get a shift above 1 semitone after the guards (earlier versions: 4-6 %). The engine is designed for a single dry vocal; polyphonic/doubled material makes the pitch estimate unreliable.
- All tests use synthetic vocals except that stem check. Thresholds are regression guardrails chosen after seeing results, not independent acceptance criteria.
- No listening test has been done; objective metrics do not prove it sounds good.
