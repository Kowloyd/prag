# PRAG — Changelog

## 1.2.1 — Release pipeline and demo tools
- CI: the macOS runner can be chosen when starting the workflow by hand (Apple Silicon `macos-15` / `macos-26`, or Intel `macos-15-intel`), because Apple Silicon runners were unavailable.
- CI: a newer push cancels queued or running jobs for the same branch; each job has a 120-minute limit.
- CI: platform selection via the *Run workflow* input or a `[windows]` / `[linux]` / `[macos]` tag in the commit message.
- CI: every run packages a ZIP per platform (plugins, Standalone app, documentation).
- CI: pushing a `v*` tag publishes a GitHub Release with the three packages, once all three builds have passed.
- CI: optional macOS code signing (Developer ID, hardened runtime) and notarisation, enabled only when the signing secrets are present.
- Demo tools: `song_render.cpp` (the multi-track demo song "Industrija") added. Both demo renderers can be built with `-DPRAG_BUILD_DEMOS=ON`.
- No changes to the plugin code, DSP, presets or GUI. Version 1.2.1.

## 1.2.0 — Final development, GUI refinement, sync validation

### Audit findings
The audit covered the whole project: the DSP engine, sequencer, MIDI, plugin wrapper, GUI, build and CI. It found the following. Every item is fixed unless stated otherwise.

| # | Area | Finding | Action |
|---|---|---|---|
| 1 | Sequencer / swing | Swing was computed differently in the two clock modes. DAW sync delayed odd steps by `sw/2` steps, the internal clock by `sw` steps. The same SWING % sounded different depending on the clock. | Fixed. One definition everywhere: 100 % = odd steps late by ½ step (3:1). |
| 2 | Internal clock | The step phase was accumulated in `float`, which allows slow drift on long free-running sessions. | Phase is now `double`: 0.53 samples after 60 s at 133 BPM. |
| 3 | Divisions | Indices were clamped with hard-coded upper bounds, and there were no dotted values or whole notes for the sequencer. | Added a bounds-safe `divBeats()` helper. New divisions are appended to the end of each list, so existing presets and automation keep their indices (details below). |
| 4 | Audio thread | Sequencer MIDI-out events used `push_back` on an unreserved vector, which can allocate on the audio thread. | Fixed. 1024 events are reserved in `prepare()`, and the code never grows past that. |
| 5 | Audio thread | The mono-output scratch buffer was a `thread_local` that was resized while processing. | Now a member, allocated in `prepareToPlay()`. |
| 6 | GUI | Leftover explanatory texts in OUTPUT, VOICE / MIDI, LFO and the sequencer row. | Removed. The help moved into tooltips. |
| 7 | GUI | Zoom offered no 75 % or 125 % step. | Zoom now has 13 steps from 50 % to 150 %, including 75 % and 125 %. |
| 8 | Compiler | `-Wswitch-enum` and `-Wfloat-equal` warnings in the engine; a shadowed local in a test. | Fixed. Zero compiler warnings in the project's own code. |
| 9 | Build | The macOS AU had never been validated, and there was no automated plugin validation. | CI now runs `auval -strict`, `pluginval` (strictness 10) and an arm64 check. |
| 10 | State | Found by pluginval: switch parameters set to in-between values (e.g. 0.77) were not restored exactly on `setStateInformation`, because `AudioParameterBool` keeps the raw value and the APVTS restore skips it. | Fixed. Switches are forced to exactly 0/1 after restore; covered by a regression test. |

No architectural changes were needed. The DSP, presets and sound character are unchanged. Only the swing amount is affected: a preset that uses swing now swings identically in every clock mode.

### GUI — final visual design
- Retro-industrial / Eastern-European instrument look:
  - painted-steel panel with a subtle worn and brushed texture
  - engraved section frames with screws
  - slate label plates
  - black knurled bakelite knobs with a light position line and a dot scale (dots fill up to the current value; bipolar controls fill from the centre)
  - dark display windows, cream pads, red indicator lamps, pill switches
- Palette sampled from the reference photograph:
  - panel `#7E9599`, header `#738C90`
  - label plates `#47646A` with `#E4EFF1` text
  - displays `#232323`, knobs `#2F2F2F`
  - pads `#FDF59A`, red `#870F1B`, lamps `#C51110` / `#5C0F10`
  - ink (labels, values, title, logo) `#1B2B30`
- Official logo placed to the left of the title. Original proportions are kept, the background is transparent and the logo uses the title colour. It is embedded in the binary (no external files).
- Header: **[logo] PRAG** *Percussion machine*. The title is the bold face plus a hairline glyph outline (about +10 % weight). The subtitle uses the same family, is smaller and is regular weight.
- Base size increased 1.2x, from 1480 × 960 to 1776 × 1152, and the layout was reorganised rather than scaled:
  - PATCH BAY moved from a full-height side column into a compact 2 × 2 grid in the bottom row.
  - VOICE / MIDI (330 px) and OUTPUT (250 px) are compact.
  - The freed width gives the main instrument panel the full window width.
  - New CLOCK block: clock mode, division, BPM, free tempo, tempo display, TAP, swing.
  - New SEQUENCE block: direction, quantize, length, range.
  - Wider step spacing and larger knobs.
- Zoom: 50 / 60 / 70 / 75 / 80 / 90 / 100 / 110 / 120 / 125 / 130 / 140 / 150 %. It is one vector transform of the whole panel (controls, text, plates, texture and spacing). The zoom is stored in the project.
- Tooltips on every knob, selector and switch (parameter name, double-click resets, right-click gives MIDI learn).

### Tempo
- Keyboard tempo entry. Double-click the tempo display, type a BPM, then press Enter to confirm or Esc to cancel. Focus loss also cancels. Input is restricted to digits and a decimal point. Values outside 20–300 or malformed numbers are rejected with an on-display message, and the old value is kept. A typed tempo, like TAP, uses the existing `bpm` parameter (with host gestures) and switches CLOCK to Internal BPM. A manual BPM therefore never overrides a host tempo while DAW sync is active.
- The tempo display shows the active source (DAW SYNC / INTERNAL CLOCK / FREE RATE) and the tempo in use.

### Synchronisation
- New divisions appended to each list:
  - Sequencer: 1/1, 1/4D, 1/8D, 1/16D, 1/4T
  - LFO: 1/2D, 1/4D, 1/8D, 1/4T, 1/16T, 1/32
  - Delay: 1/16D, 1/2T, 1/2D
- Host sync uses `AudioPlayHead::getPosition()`: BPM, PPQ position and the playing state. The step grid is computed per sample from the PPQ position, so tempo changes, loops and locate jumps land on the right step.

### Previous milestones (1.0–1.1)
- DFAM-style engine with 5 voices, VCO 3, Noise 2, LFO, a 4-slot patch bay and the Distortion, Saturation and Delay effects.
- 100 factory presets, user presets, MIDI learn, MIDI in and out.
- Host Sync, Internal BPM and Free clock modes, TAP, and swing on/off from 0 to 100 %.
