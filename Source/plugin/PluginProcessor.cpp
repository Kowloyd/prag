#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace prag;

juce::AudioProcessorValueTreeState::ParameterLayout PragProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int i = 0; i < NUM_PARAMS; ++i)
    {
        const auto& d = kParams[i];
        const juce::ParameterID pid { d.id, 1 };
        switch (d.kind)
        {
            case Kind::Lin:
            case Kind::Skew:
            {
                juce::NormalisableRange<float> r(d.min, d.max);
                if (d.kind == Kind::Skew) r.setSkewForCentre(d.skewCentre);
                auto attr = juce::AudioParameterFloatAttributes()
                                .withStringFromValueFunction([i](float v, int) { return juce::String(formatValue(i, v)); });
                layout.add(std::make_unique<juce::AudioParameterFloat>(pid, d.name, r, d.def, attr));
                break;
            }
            case Kind::Bool:
                layout.add(std::make_unique<juce::AudioParameterBool>(pid, d.name, d.def > 0.5f));
                break;
            case Kind::Choice:
            {
                juce::StringArray items;
                for (int k = 0; d.choices[k] != nullptr; ++k) items.add(d.choices[k]);
                layout.add(std::make_unique<juce::AudioParameterChoice>(pid, d.name, items, (int)d.def));
                break;
            }
            case Kind::Int:
                layout.add(std::make_unique<juce::AudioParameterInt>(pid, d.name, (int)d.min, (int)d.max, (int)d.def));
                break;
        }
    }
    return layout;
}

PragProcessor::PragProcessor()
    : AudioProcessor(BusesProperties()
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)
                         .withInput("Ext In", juce::AudioChannelSet::stereo(), false)),
      apvts(*this, nullptr, "PRAG", createLayout()),
      presets(apvts)
{
    for (int i = 0; i < NUM_PARAMS; ++i)
    {
        raw[(size_t)i] = apvts.getRawParameterValue(kParams[i].id);
        params[(size_t)i] = apvts.getParameter(kParams[i].id);
        jassert(raw[(size_t)i] != nullptr);
    }
    for (auto& c : ccMap) c.store(-1);
}

bool PragProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono())
        return false;
    const auto in = layouts.getMainInputChannelSet();
    return in.isDisabled() || in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void PragProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    engine.prepare(sampleRate);
    extL.assign((size_t)juce::jmax(samplesPerBlock, 32), 0.f);
    extR.assign(extL.size(), 0.f);
    monoScratch.assign(extL.size(), 0.f);
    setLatencySamples(0); // all processing is zero-latency (IIR decimation, no look-ahead)
}

const juce::String PragProcessor::getProgramName(int index)
{
    const auto& e = presets.entries();
    return juce::isPositiveAndBelow(index, (int)e.size()) ? e[(size_t)index].category + " / " + e[(size_t)index].name : juce::String();
}

int PragProcessor::ccForParam(int paramIndex) const
{
    for (int c = 0; c < 128; ++c) if (ccMap[(size_t)c].load() == paramIndex) return c;
    return -1;
}

void PragProcessor::clearMidiLearn(int paramIndex)
{
    for (auto& c : ccMap) if (c.load() == paramIndex) c.store(-1);
}

void PragProcessor::handleMidi(const juce::MidiMessage& m)
{
    if (m.isNoteOn())             engine.noteOn(m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())       engine.noteOff(m.getNoteNumber());
    else if (m.isPitchWheel())    engine.pitchBend((float)(m.getPitchWheelValue() - 8192) / 8192.f);
    else if (m.isChannelPressure()) engine.aftertouch((float)m.getChannelPressureValue() / 127.f);
    else if (m.isAftertouch())    engine.aftertouch((float)m.getAfterTouchValue() / 127.f);
    else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
    else if (m.isController())
    {
        const int cc = m.getControllerNumber(), val = m.getControllerValue();
        if (cc == 1) engine.modWheel((float)val / 127.f);

        const int learning = learnParam.load();
        if (learning >= 0)
        {
            for (auto& c : ccMap) if (c.load() == learning) c.store(-1);
            ccMap[(size_t)cc].store(learning);
            learnParam.store(-1);
        }
        const int p = ccMap[(size_t)cc].load();
        if (p >= 0 && p < NUM_PARAMS && params[(size_t)p] != nullptr)
            params[(size_t)p]->setValueNotifyingHost((float)val / 127.f);
    }
}

void PragProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();

    // external audio input (optional side-chain bus) - copy before output overwrites shared channels
    const float* eL = nullptr; const float* eR = nullptr;
    const int numIn = getTotalNumInputChannels();
    if (numIn > 0)
    {
        if ((int)extL.size() < n) { extL.resize((size_t)n); extR.resize((size_t)n); }
        std::copy(buffer.getReadPointer(0), buffer.getReadPointer(0) + n, extL.begin());
        const int rc = numIn > 1 ? 1 : 0;
        std::copy(buffer.getReadPointer(rc), buffer.getReadPointer(rc) + n, extR.begin());
        eL = extL.data(); eR = extR.data();
    }
    buffer.clear();

    for (int i = 0; i < NUM_PARAMS; ++i) vals[i] = raw[(size_t)i]->load();
    engine.setTargets(vals);

    HostInfo hi;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            hi.playing = pos->getIsPlaying();
            if (auto bpm = pos->getBpm()) { hi.bpm = *bpm; hi.bpmValid = true; }
            if (auto ppq = pos->getPpqPosition()) { hi.ppq = *ppq; hi.valid = true; }
        }
    engine.beginBlock(hi);
    if (trigRequest.exchange(false)) engine.manualTrigger();
    if (advRequest.exchange(false))  engine.manualAdvance();

    float* L = buffer.getWritePointer(0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    bool monoOut = false;
    if (R == nullptr) { if ((int)monoScratch.size() < n) monoScratch.resize((size_t)n); R = monoScratch.data(); monoOut = true; }

    // sample-accurate MIDI
    int pos = 0;
    for (const auto meta : midi)
    {
        const int s = juce::jlimit(0, n, meta.samplePosition);
        if (s > pos) { engine.render(L, R, eL, eR, pos, s - pos); pos = s; }
        engine.setPosition(s);
        handleMidi(meta.getMessage());
    }
    if (pos < n) engine.render(L, R, eL, eR, pos, n - pos);

    if (monoOut) for (int i = 0; i < n; ++i) L[i] = 0.5f * (L[i] + R[i]);

    // MIDI out (sequencer notes)
    midi.clear();
    if (vals[P_midiOut] > 0.5f)
    {
        const int ch = juce::jlimit(1, 16, (int)vals[P_midiOutCh]);
        for (const auto& e : engine.outEvents)
        {
            const int s = juce::jlimit(0, juce::jmax(0, n - 1), e.sample);
            if (e.type == 1) midi.addEvent(juce::MidiMessage::noteOn(ch, e.note, (juce::uint8)e.vel), s);
            else             midi.addEvent(juce::MidiMessage::noteOff(ch, e.note), s);
        }
    }

    currentStep.store(engine.currentStep());
    effectiveBpm.store(engine.effectiveBpm());
    hostHasTempo.store(hi.bpmValid);
    const float pl = buffer.getMagnitude(0, 0, n);
    const float pr = buffer.getNumChannels() > 1 ? buffer.getMagnitude(1, 0, n) : pl;
    meterL.store(juce::jmax(pl, meterL.load() * 0.85f));
    meterR.store(juce::jmax(pr, meterR.load() * 0.85f));
}

void PragProcessor::randomize()
{
    juce::Random r;
    auto set = [this](int idx, float realValue)
    {
        if (auto* p = params[(size_t)idx]) p->setValueNotifyingHost(p->convertTo0to1(realValue));
    };
    // parameters that define the session/routing rather than the sound are kept
    static const int keep[] = { P_seqClock, P_bpm, P_seqRun, P_midiMode, P_midiOut, P_midiOutCh, P_extIn, P_quality, P_outGain, P_bendRange };
    for (int i = 0; i < NUM_PARAMS; ++i)
    {
        if (std::find(std::begin(keep), std::end(keep), i) != std::end(keep)) continue;
        if (auto* p = params[(size_t)i]) p->setValueNotifyingHost(r.nextFloat());
    }
    // keep the result musical and safe
    set(P_volume, 0.55f + 0.3f * r.nextFloat());
    set(P_resonance, 0.75f * r.nextFloat());
    set(P_cutoff, 250.f + 9000.f * r.nextFloat() * r.nextFloat());
    set(P_vcaDecay, 0.2f + 0.55f * r.nextFloat());
    set(P_vco1On, 1.f);
    set(P_vco1Level, 0.4f + 0.6f * r.nextFloat());
    set(P_delayMix, 0.35f * r.nextFloat());
    set(P_delayFeedback, 0.75f * r.nextFloat());
    set(P_distOut, -6.f * r.nextFloat());
    set(P_distOn, r.nextFloat() < 0.35f ? 1.f : 0.f);
    set(P_satOn, r.nextFloat() < 0.45f ? 1.f : 0.f);
    set(P_delayOn, r.nextFloat() < 0.5f ? 1.f : 0.f);
    set(P_envMode, 0.f);
    set(P_swingOn, r.nextFloat() < 0.3f ? 1.f : 0.f);
    set(P_voices, 5.f);
    int active = 0;
    for (int k = 0; k < 8; ++k) if (params[(size_t)(P_seqVel1 + k)]->getValue() > 0.05f) ++active;
    if (active < 3) set(P_seqVel1, 1.f), set(P_seqVel5, 0.8f), set(P_seqVel3, 0.6f);
}

void PragProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    if (xml == nullptr) return;
    xml->deleteAllChildElementsWithTagName("MIDILEARN");
    xml->setAttribute("preset", presets.currentName());
    xml->setAttribute("uiScale", (double)uiScale.load());
    auto* ml = xml->createNewChildElement("MIDILEARN");
    for (int c = 0; c < 128; ++c)
    {
        const int p = ccMap[(size_t)c].load();
        if (p >= 0 && p < NUM_PARAMS)
        {
            auto* e = ml->createNewChildElement("MAP");
            e->setAttribute("cc", c);
            e->setAttribute("param", kParams[p].id);
        }
    }
    copyXmlToBinary(*xml, destData);
}

void PragProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml == nullptr || ! xml->hasTagName(apvts.state.getType())) return;

    for (auto& c : ccMap) c.store(-1);
    if (auto* ml = xml->getChildByName("MIDILEARN"))
        for (auto* e : ml->getChildWithTagNameIterator("MAP"))
        {
            const int cc = e->getIntAttribute("cc", -1);
            const int p = findParam(e->getStringAttribute("param").toRawUTF8());
            if (cc >= 0 && cc < 128 && p >= 0) ccMap[(size_t)cc].store(p);
        }
    uiScale.store((float)juce::jlimit(0.5, 1.5, xml->getDoubleAttribute("uiScale", 1.0)));
    presets.setCurrentByName(xml->getStringAttribute("preset"));
    xml->deleteAllChildElementsWithTagName("MIDILEARN");
    apvts.replaceState(juce::ValueTree::fromXml(*xml));

    // JUCE's AudioParameterBool keeps the raw normalised value it was given (e.g. 0.77) and the
    // value-tree restore skips it when the snapped value already matches. Force every switch to
    // exactly 0 or 1 so hosts read back precisely what was saved (found by pluginval).
    for (int i = 0; i < NUM_PARAMS; ++i)
    {
        if (kParams[i].kind != Kind::Bool || params[(size_t)i] == nullptr) continue;
        const auto child = apvts.state.getChildWithProperty("id", kParams[i].id);
        const float saved = child.isValid() ? (float)child.getProperty("value", kParams[i].def) : kParams[i].def;
        const float target = saved > 0.5f ? 1.f : 0.f;
        if (! juce::approximatelyEqual(params[(size_t)i]->getValue(), target))
            params[(size_t)i]->setValueNotifyingHost(target);
    }
}

juce::AudioProcessorEditor* PragProcessor::createEditor() { return new PragEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PragProcessor(); }
