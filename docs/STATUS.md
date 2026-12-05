# BLEOODTUNE status (v0.2)  -  NOT FINISHED

## Completed and verified here (Linux, offline tests)
- Standalone project layout (no CrimsonTune code). Original references ZIP and profile.json untouched.
- DSP engine: pitch detector (with continuity + stability guards), key/scale note targeting, retune speed, correction strength,
  humanize, flex, glide, tune reference, mix, gate, bypass, fixed 40.6 ms latency.
- Faster note changes and onsets, no added clicks, block-size independent, finite on degenerate input (see TEST_RESULTS.md).
- Control-to-DSP wiring proven at engine level and for the plugin-control mapping (JUCE-free) - 69 automated checks pass.

## Written but NOT compiled or run (needs the first GitHub build)
- JUCE plugin shell: processor, 11 host parameters, state save/restore (getStateInformation/setStateInformation), latency reporting,
  editor with knobs / key / scale / bypass / pitch read-out.
- CMake files and the GitHub Actions workflow for a Windows x64 VST3.
Expect that the first build may need small fixes.

## Remaining
1. Get a green Windows build (send me the Actions log if it fails).
2. Test in FL Studio with the checklist in BUILD_AND_INSTALL.md - especially project save/restore, latency compensation, buffer sizes.
3. Test and tune on a real dry vocal (none tested yet); listen for artifacts.
4. Improve behaviour on doubled/stacked vocals; consider reverb/delay/saturation (the profile has no usable measurements for them).
5. UI polish, presets, then the four album-era profiles.

## Known limits
Mono-pitch only; formants shift slightly with the correction (small for under 1 semitone); latency ~40 ms; synthetic-only validation.
