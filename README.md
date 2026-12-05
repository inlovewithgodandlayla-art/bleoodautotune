# BLEOODTUNE

Standalone autotune plugin project (no dependency on any other plugin project). Target: Windows 64-bit VST3 for FL Studio.

    engine/    DSP core, header-only C++17, no JUCE. Offline CLI + tests.
    plugin/    JUCE plugin shell (processor, editor, parameters, state save/restore).
    references/ profile.json and raw_measurements.json (copies; the originals stay in BleoodPlugin_references.zip).
    docs/      STATUS.md (what is done / not done), BUILD_AND_INSTALL.md, TEST_RESULTS.md, test_log_engine.txt
    .github/   CI: engine tests (Linux) + Windows x64 VST3 build

Start with docs/STATUS.md.
