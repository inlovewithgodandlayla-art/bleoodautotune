# Build and install

## Build on GitHub (no local compiler needed)
1. Create an empty GitHub repository and upload the contents of this folder (keep the `.github` folder).
2. Open the repository's **Actions** tab. The workflow "BLEOODTUNE - tests and Windows x64 VST3" runs on every push
   (or press "Run workflow").
3. When it is green, open the run and download the artifact **BLEOODTUNE-win64-vst3** (a zip containing `BLEOODTUNE.vst3`).
4. If it fails, open the failing step and send me the log text; the first build of the JUCE shell may need a fix-up.

## Build locally (optional, Windows + Visual Studio 2022 + CMake 3.22+)
    cmake -S . -B build -G "Visual Studio 17 2022" -A x64
    cmake --build build --config Release --target BLEOODTUNE_VST3
The bundle is created under `build/plugin/BLEOODTUNE_artefacts/Release/VST3/BLEOODTUNE.vst3`.

## Install in FL Studio
1. Unzip and copy the whole `BLEOODTUNE.vst3` folder to `C:\Program Files\Common Files\VST3\`.
2. FL Studio: Options > Manage plugins > Find installed plugins (start scan).
3. Load BLEOODTUNE as an effect on a mixer insert.

## Test checklist (please report what fails)
- [ ] Plugin appears in the list and opens without crashing
- [ ] Vocal passes through; the pitch read-out shows a note while singing
- [ ] Every knob, Key, Scale and Bypass changes the sound
- [ ] Save the project, close FL Studio, reopen: all settings are restored
- [ ] Change the buffer size (64/256/1024) and sample rate (44.1/48 kHz): no clicks, no crash
- [ ] Rendering the project sounds the same as playback (delay compensation works; plugin reports ~40 ms latency)
- [ ] Automating a knob does not click

## JUCE licensing
JUCE is downloaded at build time (version 7.0.12). Check JUCE's current license terms before selling or publicly distributing the plugin.
