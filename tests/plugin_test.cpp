// Integration test: drives the real PragProcessor like a DAW would and renders the GUI to PNG.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"

struct FakeHead : juce::AudioPlayHead
{
    double ppq = 0, bpm = 120; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p; p.setIsPlaying(playing); p.setBpm(bpm); p.setPpqPosition(ppq);
        return p;
    }
};

static int fails = 0;
static void check(bool ok, const juce::String& what) { std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what.toRawUTF8()); if (! ok) ++fails; }

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::String outDir = argc > 1 ? argv[1] : ".";
    const int sr = 48000, bs = 512;

    PragProcessor proc;
    FakeHead head; proc.setPlayHead(&head);
    proc.setPlayConfigDetails(0, 2, sr, bs);
    proc.prepareToPlay(sr, bs);
    juce::AudioBuffer<float> buf(2, bs); juce::MidiBuffer midi;

    auto run = [&](int blocks, float& peak, int& notesOut)
    {
        peak = 0; notesOut = 0;
        for (int b = 0; b < blocks; ++b)
        {
            midi.clear();
            proc.processBlock(buf, midi);
            head.ppq += bs * head.bpm / 60.0 / sr;
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < bs; ++i)
                {
                    const float v = buf.getSample(c, i);
                    if (! std::isfinite(v)) peak = 99.f;
                    peak = std::max(peak, std::fabs(v));
                }
            for (const auto m : midi) if (m.getMessage().isNoteOn()) ++notesOut;
        }
    };

    check(proc.getNumPrograms() >= 100, "programs exposed to host: " + juce::String(proc.getNumPrograms()));
    check(proc.getLatencySamples() == 0, "reported latency = 0 samples");

    int bad = 0;
    for (int p = 0; p < proc.getNumPrograms(); ++p)
    {
        proc.setCurrentProgram(p);
        float peak; int notes;
        juce::MidiBuffer keys;
        run(2, peak, notes);                                      // settle
        if (proc.apvts.getRawParameterValue("seqRun")->load() < 0.5f)
        {
            midi.clear(); midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)110), 0);
            midi.addEvent(juce::MidiMessage::noteOn(1, 64, (juce::uint8)110), 0);
            midi.addEvent(juce::MidiMessage::noteOn(1, 67, (juce::uint8)110), 0);
            proc.processBlock(buf, midi);
        }
        run(180, peak, notes);
        if (peak < 0.01f) run(1400, peak, notes);   // slow textures: one hit every ~10 s
        const bool ok = peak > 0.01f && peak < 2.f;
        if (! ok) ++bad;
        std::printf("   %-38s peak %.2f  midi-out notes %d\n", proc.getProgramName(p).toRawUTF8(), peak, notes);
    }
    check(bad == 0, "all " + juce::String(proc.getNumPrograms()) + " presets produce sane audio");

    // MIDI out from sequencer
    proc.setCurrentProgram(0);
    { float pk; int n; run(200, pk, n); check(n > 0, "sequencer sends MIDI notes out (" + juce::String(n) + ")"); }

    // MIDI learn
    {
        const int cut = prag::P_cutoff;
        proc.startMidiLearn(cut);
        midi.clear(); midi.addEvent(juce::MidiMessage::controllerEvent(1, 74, 10), 0);
        proc.processBlock(buf, midi);
        midi.clear(); midi.addEvent(juce::MidiMessage::controllerEvent(1, 74, 127), 0);
        proc.processBlock(buf, midi);
        auto* p = proc.apvts.getParameter("cutoff");
        check(proc.ccForParam(cut) == 74 && p->getValue() > 0.99f, "MIDI learn: CC74 -> Cutoff");
    }

    // state save / restore (DAW project recall), including MIDI learn map
    {
        proc.apvts.getParameter("resonance")->setValueNotifyingHost(0.77f);
        juce::MemoryBlock mb; proc.getStateInformation(mb);
        proc.apvts.getParameter("resonance")->setValueNotifyingHost(0.1f);
        proc.clearMidiLearn(prag::P_cutoff);
        proc.setStateInformation(mb.getData(), (int)mb.getSize());
        check(std::abs(proc.apvts.getParameter("resonance")->getValue() - 0.77f) < 0.01f, "state recall of parameters");
        check(proc.ccForParam(prag::P_cutoff) == 74, "state recall of MIDI learn map");
    }

    // pluginval-style state restore: switches set to in-between normalised values must come back exactly
    {
        static const char* sw[] = { "vco1On", "hardSync", "seqRun", "swingOn", "noise2On", "distOn", "delayOn", "delaySync", "lfoSync" };
        juce::Random r(7);
        for (auto* id : sw) proc.apvts.getParameter(id)->setValueNotifyingHost(r.nextFloat());
        std::vector<float> expected; for (auto* id : sw) expected.push_back(proc.apvts.getParameter(id)->getValue() >= 0.5f ? 1.f : 0.f);
        juce::MemoryBlock mb; proc.getStateInformation(mb);
        for (auto* id : sw) proc.apvts.getParameter(id)->setValueNotifyingHost(r.nextFloat());
        proc.setStateInformation(mb.getData(), (int)mb.getSize());
        bool ok = true; juce::String badSw;
        for (size_t k = 0; k < expected.size(); ++k)
        {
            const float v = proc.apvts.getParameter(sw[k])->getValue();
            if (std::abs(v - expected[k]) > 1e-6f) { ok = false; badSw << sw[k] << "=" << v << " "; }
        }
        check(ok, "State restore of switches with non-0/1 values (pluginval case) " + badSw);
    }

    // user preset save / load
    {
        proc.apvts.getParameter("vco1Freq")->setValueNotifyingHost(0.123f);
        check(proc.presets.saveUser("ZZ Test Preset"), "save user preset");
        proc.presets.load(0);
        int idx = -1; for (int i = 0; i < (int)proc.presets.entries().size(); ++i) if (proc.presets.entries()[(size_t)i].name == "ZZ Test Preset") idx = i;
        proc.presets.load(idx);
        check(std::abs(proc.apvts.getParameter("vco1Freq")->getValue() - 0.123f) < 0.01f, "load user preset");
        check(proc.presets.deleteUser(idx), "delete user preset");
    }

    // random button, 20 times
    {
        float worst = 0; bool silentAll = true;
        for (int k = 0; k < 20; ++k) { proc.randomize(); float pk; int n; run(60, pk, n); worst = std::max(worst, pk); if (pk > 0.01f) silentAll = false; }
        check(worst < 50.f && ! silentAll, "RANDOM x20 stays finite (max peak " + juce::String(worst, 2) + ")");
    }

    // free-running clock with host stopped, and 44.1k / small blocks
    {
        head.playing = false;
        proc.setCurrentProgram(1);
        proc.apvts.getParameter("seqClock")->setValueNotifyingHost(0.f);
        float pk; int n; run(100, pk, n);
        check(n > 0 && pk > 0.01f, "free clock runs without host transport");
        head.playing = true;
        proc.prepareToPlay(44100, 64);
        juce::AudioBuffer<float> small(2, 64); float peak = 0;
        for (int b = 0; b < 2000; ++b) { midi.clear(); proc.processBlock(small, midi); peak = std::max(peak, small.getMagnitude(0, 64)); }
        check(peak > 0.01f && peak < 2.f, "44.1 kHz with 64-sample buffers");
        proc.prepareToPlay(sr, bs);
    }

    // ================================================================ tempo / sync timing (sample accurate)
    {
        int hat = 0; for (int i = 0; i < proc.getNumPrograms(); ++i) if (proc.getProgramName(i).endsWith("Hat Ticks")) hat = i;
        auto setReal = [&](const char* id, float v) { auto* p = proc.apvts.getParameter(id); p->setValueNotifyingHost(p->convertTo0to1(v)); };
        // runs `seconds`, returns absolute sample positions of MIDI note-ons (sequencer MIDI out)
        long long clock = 0;
        auto capture = [&](double seconds, std::function<void(long long)> perBlock = nullptr)
        {
            std::vector<long long> on;
            const int blocks = (int)(seconds * sr / bs);
            for (int b = 0; b < blocks; ++b)
            {
                if (perBlock) perBlock(clock);
                midi.clear(); proc.processBlock(buf, midi);
                if (head.playing) head.ppq += bs * head.bpm / 60.0 / sr;
                for (const auto m : midi) if (m.getMessage().isNoteOn()) on.push_back(clock + m.samplePosition);
                clock += bs;
            }
            return on;
        };
        auto maxGridError = [&](const std::vector<long long>& on, double stepSamples, double offset, double swingDelay = 0)
        {
            double worst = 0;
            for (auto s : on)
            {
                const double k = std::round((double(s) - offset) / stepSamples);
                double expect = offset + k * stepSamples;
                long long ki = (long long)k;
                if (ki % 2 != 0) expect += swingDelay;
                if (std::abs(double(s) - expect) > stepSamples * 0.4) { const double e2 = offset + (k - 1) * stepSamples + swingDelay; if (std::abs(double(s) - e2) < std::abs(double(s) - expect)) expect = e2; }
                worst = std::max(worst, std::abs(double(s) - expect));
            }
            return worst;
        };

        proc.setCurrentProgram(hat);
        setReal("midiOut", 1); setReal("swingOn", 0);

        // DAW sync at several tempos, 30 s each: no drift allowed (<= 1 sample)
        for (double bpm : { 60.0, 97.3, 120.0, 133.0, 174.0, 240.0 })
        {
            head.playing = true; head.bpm = bpm; head.ppq = 0; clock = 0;
            setReal("seqClock", 1);
            proc.processBlock(buf, midi);  // settle parameter
            head.ppq = 0; clock = 0; proc.reset();
            auto on = capture(30.0);
            const double step = 0.25 * 60.0 / bpm * sr;
            const double err = maxGridError(on, step, 0.0);
            const int expected = (int)(30.0 * sr / step);
            check(err <= 1.0 + 1e-6 && std::abs((int)on.size() - expected) <= 2,
                  "DAW sync " + juce::String(bpm, 1) + " BPM, 30 s: " + juce::String((int)on.size()) + " steps, max timing error " + juce::String(err, 2) + " samples");
        }

        // internal clock, 60 s, transport stopped
        {
            head.playing = false; setReal("seqClock", 2); setReal("bpm", 133.f);
            proc.processBlock(buf, midi); clock = 0;
            auto on = capture(60.0);
            const double step = 0.25 * 60.0 / 133.0 * sr;
            const double err = on.empty() ? 1e9 : maxGridError(on, step, (double)on.front());
            check(err <= 1.0 && std::abs((int)on.size() - (int)(60.0 * sr / step)) <= 2,
                  "Internal BPM 133, 60 s free running: " + juce::String((int)on.size()) + " steps, drift " + juce::String(err, 2) + " samples");
        }

        // swing: identical feel in DAW sync and internal clock
        for (float sw : { 0.5f, 1.0f })
        {
            setReal("swingOn", 1); setReal("swing", sw);
            const double step = 0.25 * 60.0 / 120.0 * sr, delay = sw * 0.5 * step;
            head.playing = true; head.bpm = 120; head.ppq = 0; setReal("seqClock", 1); clock = 0;
            auto onH = capture(8.0);
            const double eH = maxGridError(onH, step, 0.0, delay);
            head.playing = false; setReal("seqClock", 2); setReal("bpm", 120.f);
            setReal("seqRun", 0); proc.processBlock(buf, midi); setReal("seqRun", 1); clock = 0;
            auto onI = capture(8.0);
            const double eI = onI.empty() ? 1e9 : maxGridError(onI, step, (double)onI.front(), delay);
            check(eH <= 1.0 && eI <= 1.0, "Swing " + juce::String(juce::roundToInt(sw * 100)) + "%: odd steps late by " + juce::String(delay, 0)
                  + " samples in DAW sync (err " + juce::String(eH, 2) + ") and internal clock (err " + juce::String(eI, 2) + ")");
        }
        setReal("swingOn", 0);

        // musical divisions in DAW sync
        {
            static const char* names[] = { "1/2", "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/1", "1/4D", "1/8D", "1/16D", "1/4T" };
            bool allOk = true; juce::String badList;
            for (int d = 0; d < 12; ++d)
            {
                setReal("seqDiv", (float)d); setReal("seqClock", 1);
                head.playing = true; head.bpm = 120; head.ppq = 0; clock = 0;
                auto on = capture(10.0);
                const double step = prag::SEQDIV_BEATS[d] * 60.0 / 120.0 * sr;
                const double err = maxGridError(on, step, 0.0);
                const int expected = (int)std::floor(10.0 * sr / step) + 1;
                if (err > 1.0 || std::abs((int)on.size() - expected) > 1) { allOk = false; badList << names[d] << "(" << (int)on.size() << "/" << expected << ") "; }
            }
            check(allOk, "All 12 sequencer divisions (1/1 .. 1/32, dotted, triplets) on the DAW grid " + badList);
            setReal("seqDiv", 4);
        }

        // tempo change during playback: 120 -> 150 BPM without jumps
        {
            head.playing = true; head.bpm = 120; head.ppq = 0; clock = 0; setReal("seqClock", 1);
            auto on = capture(6.0, [&](long long c) { if (c >= 3 * sr) head.bpm = 150; });
            double worst = 0;
            for (size_t i = 1; i < on.size(); ++i)
            {
                const double gap = double(on[i] - on[i - 1]);
                const double a = 0.25 * 60.0 / 120.0 * sr, b = 0.25 * 60.0 / 150.0 * sr;
                worst = std::max(worst, std::min(std::abs(gap - a), std::abs(gap - b)));
            }
            check(worst <= (0.25 * 60.0 / 120.0 * sr - 0.25 * 60.0 / 150.0 * sr) + 1.0, "Tempo change 120 -> 150 BPM during playback: no extra/missing steps (max deviation " + juce::String(worst, 1) + " samples)");
        }

        // transport stop / start: silence while stopped, restart on the grid at the new position
        {
            head.playing = true; head.bpm = 120; head.ppq = 0; clock = 0; setReal("seqClock", 1);
            capture(1.0);
            head.playing = false;
            auto stopped = capture(1.0);
            head.playing = true; head.ppq = 8.0; // DAW jumped to bar 3
            const long long restartAt = clock;
            auto after = capture(2.0);
            const double step = 0.25 * 60.0 / 120.0 * sr;
            check(stopped.empty() && ! after.empty() && after.front() == restartAt && proc.currentStep.load() >= 0,
                  "Transport stop -> silence (" + juce::String((int)stopped.size()) + " notes), start at bar 3 -> first step immediately, on grid");
            juce::ignoreUnused(step);
        }

        // delay sync follows the host tempo: measure the echo of a single hit
        {
            for (double bpm : { 120.0, 90.0 })
            {
                proc.setCurrentProgram(0);   // Init Kick
                setReal("seqRun", 0); setReal("delayOn", 1); setReal("delayMode", 0); setReal("delaySync", 1);
                setReal("delayDiv", 7); setReal("delayFeedback", 0); setReal("delayMix", 1); setReal("delayMod", 0); setReal("vcaDecay", 0.15f);
                head.playing = true; head.bpm = bpm; head.ppq = 0;
                for (int b = 0; b < 40; ++b) { midi.clear(); proc.processBlock(buf, midi); }   // settle, flush
                std::vector<float> out;
                for (int b = 0; b < (int)(1.2 * sr / bs); ++b)
                {
                    midi.clear(); if (b == 0) midi.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8)127), 0);
                    proc.processBlock(buf, midi);
                    for (int i = 0; i < bs; ++i) out.push_back(buf.getSample(0, i));
                }
                const int from = (int)(0.25 * sr);
                float pk = 0; for (int i = 0; i < from; ++i) pk = std::max(pk, std::abs(out[(size_t)i]));
                int onset = -1; for (int i = from; i < (int)out.size(); ++i) if (std::abs(out[(size_t)i]) > pk * 0.3f) { onset = i; break; }
                const double expectS = 60.0 / bpm;
                check(onset > 0 && std::abs(onset / (double)sr - expectS) < 0.004,
                      "Delay 1/4 synced at " + juce::String(bpm, 0) + " BPM: echo after " + juce::String(onset * 1000.0 / sr, 1) + " ms (expected " + juce::String(expectS * 1000.0, 1) + ")");
            }
            setReal("delayOn", 0); setReal("seqRun", 1);
        }
        head.bpm = 120; head.playing = true;
    }

    // ================================================================ GUI: zoom levels, tempo keyboard entry
    {
        for (float s : { 1.0f, 0.5f, 0.75f, 1.25f, 1.5f })
        {
            proc.uiScale.store(s);
            std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
            auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.0f);
            juce::File f = juce::File(outDir).getChildFile("gui_" + juce::String(juce::roundToInt(s * 100)) + ".png");
            f.deleteFile();
            { juce::FileOutputStream os(f); juce::PNGImageFormat png; png.writeImageToStream(img, os); }
            check(ed->getWidth() == juce::roundToInt(PragEditor::kW * s) && ed->getHeight() == juce::roundToInt(PragEditor::kH * s),
                  "GUI zoom " + juce::String(juce::roundToInt(s * 100)) + "% -> " + juce::String(ed->getWidth()) + "x" + juce::String(ed->getHeight()));
        }
        proc.uiScale.store(1.0f);

        std::unique_ptr<juce::AudioProcessorEditor> base(proc.createEditor());
        auto* ed = dynamic_cast<PragEditor*>(base.get());
        pragui::TempoDisplay* td = nullptr;
        std::function<void(juce::Component*)> find = [&](juce::Component* c) { for (auto* ch : c->getChildren()) { if (auto* t = dynamic_cast<pragui::TempoDisplay*>(ch)) td = t; find(ch); } };
        find(ed);
        auto bpmNow = [&] { return proc.apvts.getRawParameterValue("bpm")->load(); };
        auto clockNow = [&] { return (int)proc.apvts.getRawParameterValue("seqClock")->load(); };
        auto typeAndPress = [&](const juce::String& txt, int key)
        {
            td->showEditor();
            auto* te = td->getCurrentTextEditor();
            if (te == nullptr) return false;
            te->setText(txt, false);
            te->keyPressed(juce::KeyPress(key));
            // TextEditor posts Enter / Esc as async command messages: deliver them now (no message loop in this test)
            static_cast<juce::Component*>(te)->handleCommandMessage(key == juce::KeyPress::returnKey ? 0x10003002 : 0x10003003);
            return true;
        };
        auto* clk = proc.apvts.getParameter("seqClock"); clk->setValueNotifyingHost(clk->convertTo0to1(1.f));
        check(td != nullptr && typeAndPress("133.5", juce::KeyPress::returnKey) && std::abs(bpmNow() - 133.5f) < 0.01f && clockNow() == 2,
              "Tempo display: double-click, type 133.5, Enter -> 133.5 BPM, clock = Internal");
        check(typeAndPress("77", juce::KeyPress::escapeKey) && std::abs(bpmNow() - 133.5f) < 0.01f, "Tempo display: Escape cancels (stays 133.5)");
        check(typeAndPress("500", juce::KeyPress::returnKey) && std::abs(bpmNow() - 133.5f) < 0.01f, "Tempo display: 500 rejected (out of range)");
        check(typeAndPress("1.2.3", juce::KeyPress::returnKey) && std::abs(bpmNow() - 133.5f) < 0.01f, "Tempo display: '1.2.3' rejected (invalid)");
        check(typeAndPress("133.5", juce::KeyPress::returnKey) && typeAndPress("98", juce::KeyPress::returnKey) && std::abs(bpmNow() - 98.f) < 0.01f,
              "Tempo display: repeated entries work (98 BPM)");
        check(ed->commitTempoText("19.9") == false && ed->commitTempoText("300") == true, "Tempo validation bounds 20..300");
    }

    std::printf("\n%s (%d failures)\n", fails == 0 ? "ALL TESTS PASSED" : "SOME TESTS FAILED", fails);
    return fails ? 1 : 0;
}
