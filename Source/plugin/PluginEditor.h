#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

namespace pragui
{
// Palette taken from the reference photograph (painted steel panel, slate label plates,
// black bakelite knobs, dark displays, cream pads, red indicator lamps).
const juce::Colour kPanel       { 0xff7e9599 };
const juce::Colour kPanelDark   { 0xff738c90 };
const juce::Colour kPanelLight  { 0xff8ca3a7 };
const juce::Colour kPlate       { 0xff47646a };
const juce::Colour kPlateText   { 0xffe4eff1 };
const juce::Colour kDisplay     { 0xff232323 };
const juce::Colour kDisplayText { 0xffe4eff1 };
const juce::Colour kInk         { 0xff1b2b30 };  // labels, values, title, logo
const juce::Colour kKnob        { 0xff2f2f2f };
const juce::Colour kPad         { 0xfffdf59a };
const juce::Colour kRed         { 0xff870f1b };
const juce::Colour kLedOn       { 0xffc51110 };
const juce::Colour kLedOff      { 0xff5c0f10 };
const juce::Colour kScrew       { 0xff444b4a };

inline juce::Font font(float h, bool bold = true) { return juce::Font(juce::FontOptions(h, bold ? juce::Font::bold : juce::Font::plain)); }

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawComboBox(juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override { return font(13.f); }
    juce::Font getPopupMenuFont() override { return font(15.f, false); }
    void positionComboBoxText(juce::ComboBox&, juce::Label&) override;
    void drawToggleButton(juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    juce::Font getTextButtonFont(juce::TextButton&, int) override { return font(13.f); }
    juce::Label* createSliderTextBox(juce::Slider&) override;
    void drawTooltip(juce::Graphics&, const juce::String&, int w, int h) override;
};

class Knob : public juce::Component, public juce::SettableTooltipClient
{
public:
    Knob(PragProcessor& p, int paramIndex, const juce::String& title, bool small);
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    juce::Slider slider;
    int index;
private:
    PragProcessor& proc; juce::String title; bool small;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

class Choice : public juce::Component
{
public:
    Choice(PragProcessor& p, int paramIndex, const juce::String& title);
    void paint(juce::Graphics&) override;
    void resized() override;
    juce::ComboBox box;
private:
    juce::String title;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
};

class Switch : public juce::Component
{
public:
    Switch(PragProcessor& p, int paramIndex, const juce::String& title);
    void resized() override { btn.setBounds(getLocalBounds()); }
    juce::ToggleButton btn;
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
};

class StepLed : public juce::Component
{
public:
    void setOn(bool b) { if (b != on) { on = b; repaint(); } }
    void paint(juce::Graphics&) override;
private:
    bool on = false;
};

class Meter : public juce::Component
{
public:
    void setLevels(float l, float r) { if (std::abs(l - lv) > 1e-4f || std::abs(r - rv) > 1e-4f) { lv = l; rv = r; repaint(); } }
    void paint(juce::Graphics&) override;
private:
    float lv = 0, rv = 0;
};

// Tempo readout. Double-click to type a BPM value: Enter confirms, Escape cancels.
class TempoDisplay : public juce::Label
{
public:
    TempoDisplay();
    void setReadout(const juce::String& mode, float bpm);
    void flashError(const juce::String& msg);
    void paint(juce::Graphics&) override;
    std::function<void(float)> onTempoEntered;
    float shownBpm = 120.f;
private:
    juce::String modeText;
    juce::String errorText; juce::uint32 errorUntil = 0;
};

class Panel : public juce::Component
{
public:
    Panel();
    void paint(juce::Graphics&) override;
    struct Section { juce::Rectangle<int> r; juce::String title; bool inset; };
    std::vector<Section> sections;
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> labels;
    juce::Image logo;
    juce::Image texture;
};
} // namespace pragui

class PragEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int kW = 1776, kH = 1152;   // 1.2x the previous 1480 x 960 layout
    explicit PragEditor(PragProcessor&);
    ~PragEditor() override;
    void paint(juce::Graphics& g) override { g.fillAll(pragui::kPanel); }
    void resized() override {}

    void applyScale(float s);
    bool commitTempoText(const juce::String& text);   // used by the tempo display (and the tests)

private:
    void timerCallback() override;
    void refreshPresetBox();
    void savePreset();
    void tap();

    pragui::Knob*   addKnob(int pid, const juce::String& t, int x, int y, bool small = false);
    pragui::Choice* addChoice(int pid, const juce::String& t, int x, int y, int w, int h = 48);
    pragui::Switch* addSwitch(int pid, const juce::String& t, int x, int y, int w);
    void section(int x, int y, int w, int h, const juce::String& t, bool inset = false) { panel.sections.push_back({ { x, y, w, h }, t, inset }); }
    void label(int x, int y, int w, int h, const juce::String& t) { panel.labels.push_back({ { x, y, w, h }, t }); }

    PragProcessor& proc;
    pragui::LookAndFeel lnf;
    pragui::Panel panel;
    std::vector<std::unique_ptr<juce::Component>> controls;
    std::vector<pragui::Knob*> knobs;
    std::array<pragui::StepLed, 8> leds;
    pragui::Meter meter;
    pragui::TempoDisplay tempoDisplay;
    juce::TextButton trigBtn { "TRIGGER" }, advBtn { "ADVANCE" }, prevBtn { "<" }, nextBtn { ">" },
                     saveBtn { "SAVE" }, delBtn { "DELETE" }, randBtn { "RANDOM" }, tapBtn { "TAP" };
    juce::ComboBox presetBox, sizeBox;
    juce::Label learnLabel;
    juce::TooltipWindow tooltips { this, 600 };
    std::unique_ptr<juce::AlertWindow> saveWindow;
    std::vector<double> taps;
    int shownPreset = -1; size_t shownCount = 0; int lastLearn = -2;
};
