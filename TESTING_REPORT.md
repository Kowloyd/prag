# PRAG 1.2.1 — Compatibility and testing report

Statuses used in this report:

| Status | Meaning |
|---|---|
| **COMPILED** | The build succeeded. |
| **VALIDATED** | An automated validator or test suite ran against the built binary and passed. |
| **DAW-TESTED** | Loaded and used inside a real DAW. |
| **NOT YET TESTED** | Configured, but not run yet. |

All work was done in a Linux x86_64 build environment. No macOS or Windows machine and no DAW were available. Nothing below is claimed beyond what was actually run.

## Platform / format matrix

| Platform | Arch | Format | Status | Notes |
|---|---|---|---|---|
| Linux | x86_64 | VST3 | **COMPILED**, **VALIDATED** | Built locally and in GitHub Actions (ubuntu-22.04, GCC, JUCE 8.0.4, Release + LTO). Zero compiler warnings in project code. In CI: engine test (100 presets), integration suite (39/39) and **pluginval strictness 10: PASSED**. |
| Linux | x86_64 | LV2 | **COMPILED** | Not separately validated. |
| Linux | x86_64 | Standalone | **COMPILED** | This environment lacked ALSA/JACK headers, so the binary shipped from here has no audio device backend. A normal Linux build (README packages) has one. |
| macOS | arm64 + x86_64 (universal) | AU | **NOT YET TESTED** | Fully configured (`kAudioUnitType_MusicDevice`, manufacturer `Prag`, subtype `Prg1`). The CI job (macos-15, Apple Silicon) builds it, checks with `lipo` that it contains arm64, then runs `auval -strict -v aumu Prg1 Prag` and pluginval. **GitHub did not assign a macOS runner to this repository** (the macos-14 label was rejected as unsupported, and macos-15 jobs stayed queued for more than 25 minutes), so this job has not run yet. |
| macOS | arm64 + x86_64 | VST3 | **NOT YET TESTED** | Built and pluginval-validated by the same CI job. |
| Windows 10/11 | x64 | VST3 | **COMPILED**, **VALIDATED** | Built in GitHub Actions (windows-2022, Visual Studio 2022, x64). Engine test (100 presets), integration suite (39/39) and **pluginval strictness 10: PASSED**. Not yet loaded in a Windows DAW. |

## DAW matrix

| DAW | Status |
|---|---|
| Logic Pro (AU) | **NOT YET TESTED.** Requires a Mac. Run `auval` first (README), then the checklist below. |
| Cubase, Ableton Live, Reaper, Bitwig Studio | **NOT YET TESTED.** |

### Logic Pro checklist (to be run on a Mac)
- [ ] auval passes (`auval -strict -v aumu Prg1 Prag`).
- [ ] PRAG appears under AU Instruments → PRAG Audio.
- [ ] MIDI notes play (Poly Keys mode); the sequencer runs on transport play with CLOCK = Host Sync.
- [ ] Tempo follows the project tempo and tempo automation; loops and locate land on the right step.
- [ ] Parameter automation records and plays back (121 parameters).
- [ ] Project save/reload restores the sound, MIDI learn map and zoom; presets appear in Logic's preset menu.
- [ ] Zoom 50–150 % resizes the plugin window correctly.
- [ ] Load, play and unload with no crash; reopening the editor works.

## Automated test results (Linux x86_64, this build)

### Engine test — `prag_render_test`
- All 100 factory presets rendered.
- No NaN or Inf values, no silent presets, no overload.
- Average CPU is about 3 % of one core with 5 voices at HQ 2x. The heaviest case is the SuperSaw bass at about 11 %.

### Plugin integration test — `prag_plugin_test` (drives the real processor and editor like a host)

**Host / plugin basics**

| Check | Result |
|---|---|
| Programs exposed to the host | 100 |
| Reported latency | 0 samples |
| All 100 presets render sane audio through `processBlock` | PASS |
| Sequencer MIDI out | PASS |
| MIDI learn: CC74 → Cutoff | PASS |
| State recall: parameters and MIDI learn map | PASS |
| User preset save / load / delete | PASS |
| RANDOM ×20 stays finite (max peak 1.05) | PASS |
| Free clock without host transport | PASS |
| 44.1 kHz with 64-sample buffers | PASS |

**DAW sync, sample-accurate timing**

| Check | Result |
|---|---|
| 60 / 97.3 / 120 / 133 / 174 / 240 BPM, 30 s each | max error ≤ 1 sample, no drift |
| Internal BPM 133, 60 s free running | 0.53 samples total drift |
| Swing 50 % and 100 % | odd steps late by exactly 25 % / 50 % of a step in both DAW sync and the internal clock (≤ 1 sample) |
| All 12 sequencer divisions (1/1 … 1/32, dotted, triplets) | on the DAW grid |
| Tempo change 120 → 150 BPM during playback | no extra or missing steps |
| Transport stop → start at bar 3 | silent while stopped; first step on the grid immediately |
| Delay 1/4 synced | 500.3 ms at 120 BPM (expected 500.0); 667.0 ms at 90 BPM (expected 666.7) |

**GUI**

| Check | Result |
|---|---|
| Zoom 50 % | 888 × 576 |
| Zoom 75 % | 1332 × 864 |
| Zoom 100 % | 1776 × 1152 |
| Zoom 125 % | 2220 × 1440 |
| Zoom 150 % | 2664 × 1728 |
| Visual check of snapshots for clipping and overlap | done at 50 % and 100 % |

**Tempo keyboard entry**

| Check | Result |
|---|---|
| Type 133.5, Enter | applied; clock switches to Internal |
| Esc | cancels |
| 500 | rejected |
| "1.2.3" | rejected |
| Repeated entries | work |
| Bounds 20–300 | enforced |

Total: 39/39 PASS (includes the pluginval-style switch state-restore regression test).

### Code review only (not measured)
- LFO tempo sync. The rate comes from the effective BPM, and in DAW sync while playing the phase is locked to the PPQ position.
- Absence of data races. GUI ↔ audio exchange uses atomics only: parameter values, step, meter, BPM, trigger flags and the CC map.

## 1.2.1 note
1.2.1 changes only the CI pipeline (macOS runner choice, packaging, release, optional signing) and adds a demo tool. Plugin code, DSP, presets and GUI are identical to the 1.2.0 code validated above. As requested, the new pipeline was **not run** when 1.2.1 was pushed (the commit is marked `[skip ci]`). It has been syntax-checked only. Its first run happens on the next push, a manual *Run workflow* or a `v*` tag.

## Remaining limitations / open items
1. **macOS AU/VST3 are unverified.** GitHub did not assign an Apple Silicon runner. Start *Actions → Build and validate PRAG → Run workflow* and choose `mac_runner` (`macos-15-intel` is usually available). Alternatively, run the README build plus `auval -strict -v aumu Prg1 Prag` on any Mac.
2. **pluginval** runs in CI; running the downloaded binary locally was blocked by this environment's safety policy. Its first CI run found one real bug: switch (on/off) parameters set to in-between normalised values were not restored exactly by `setStateInformation`. It was fixed and covered by a regression test, and pluginval now passes on Linux and Windows.
3. **No DAW testing has been done** (Logic, Cubase, Live, Reaper, Bitwig).
4. **Logic Pro and MIDI out.** Logic does not route MIDI output from AU instruments. The sequencer's MIDI OUT works in VST3 hosts that support instrument MIDI out (e.g. Reaper, Bitwig, Cubase); in Logic only the audio is available.
5. **Unsigned binaries.** The macOS builds are not code-signed or notarised. Use `xattr -dr com.apple.quarantine` or add signing in CI before public distribution.
6. **Linux binaries from this environment.** They were built without the Xrandr/Xinerama/Xcursor headers and without ALSA/JACK. VST3/LV2 inside a DAW are unaffected; for distribution use the CI Linux build.
7. **Default window size.** At 100 % the window is 1776 × 1152 (as specified), which is taller than a 1080p screen. Users on such screens should pick 75–90 % zoom, which is remembered per project.
8. **Host program changes on the audio thread.** Some hosts call `setCurrentProgram` from the audio thread. Loading a *user* preset then reads a small XML file on that thread. Factory presets are in memory and unaffected.
