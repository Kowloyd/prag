#include "PluginEditor.h"
#include "LogoData.h"

using namespace pragui;

// ============================================================================ LookAndFeel
LookAndFeel::LookAndFeel()
{
    setColour(juce::Slider::textBoxTextColourId, kInk);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::ComboBox::textColourId, kDisplayText);
    setColour(juce::ComboBox::backgroundColourId, kDisplay);
    setColour(juce::ComboBox::outlineColourId, juce::Colours::black);
    setColour(juce::ComboBox::arrowColourId, kPad);
    setColour(juce::PopupMenu::backgroundColourId, kDisplay);
    setColour(juce::PopupMenu::textColourId, kDisplayText);
    setColour(juce::PopupMenu::headerTextColourId, kPad);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, kPlate);
    setColour(juce::PopupMenu::highlightedTextColourId, kPlateText);
    setColour(juce::TextButton::buttonColourId, kPad);
    setColour(juce::TextButton::buttonOnColourId, kPad);
    setColour(juce::TextButton::textColourOffId, kInk);
    setColour(juce::TextButton::textColourOnId, kInk);
    setColour(juce::ToggleButton::textColourId, kInk);
    setColour(juce::Label::textColourId, kInk);
    setColour(juce::AlertWindow::backgroundColourId, kPanel);
    setColour(juce::AlertWindow::textColourId, kInk);
    setColour(juce::AlertWindow::outlineColourId, kPlate);
    setColour(juce::TextEditor::backgroundColourId, kDisplay);
    setColour(juce::TextEditor::textColourId, kPad);
    setColour(juce::TextEditor::highlightColourId, kPlate);
    setColour(juce::TextEditor::highlightedTextColourId, kPlateText);
    setColour(juce::TextEditor::outlineColourId, juce::Colours::black);
    setColour(juce::TextEditor::focusedOutlineColourId, kPad);
    setColour(juce::CaretComponent::caretColourId, kPad);
    setColour(juce::TooltipWindow::backgroundColourId, kDisplay);
    setColour(juce::TooltipWindow::textColourId, kDisplayText);
}

void LookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const float r = (float)juce::jmin(w, h) * 0.5f - 1.f;
    const float cx = (float)x + (float)w * 0.5f, cy = (float)y + (float)h * 0.5f;
    const float ang = a0 + pos * (a1 - a0);
    const bool bip = (bool)s.getProperties().getWithDefault("bipolar", false);

    // dial scale: dots, the ones covered by the current value are filled in
    const int nDots = 21;
    const float lo = bip ? juce::jmin(pos, 0.5f) : 0.f, hi = bip ? juce::jmax(pos, 0.5f) : pos;
    for (int i = 0; i < nDots; ++i)
    {
        const float t = (float)i / (float)(nDots - 1);
        const float a = a0 + t * (a1 - a0);
        const bool major = (i % 5 == 0);
        const float dr = major ? 2.1f : 1.5f;
        const float px = cx + std::sin(a) * r * 0.93f, py = cy - std::cos(a) * r * 0.93f;
        const bool lit = t >= lo - 1e-4f && t <= hi + 1e-4f;
        g.setColour(lit ? kInk : kInk.withAlpha(0.28f));
        g.fillEllipse(px - dr, py - dr, dr * 2.f, dr * 2.f);
    }

    // knob: shadow, knurled bakelite skirt, flat cap, light indicator line
    const float kr = r * 0.74f;
    g.setColour(juce::Colours::black.withAlpha(0.28f));
    g.fillEllipse(cx - kr + 1.5f, cy - kr + 2.5f, kr * 2.f, kr * 2.f);

    juce::Path knurl;
    const int teeth = 28;
    for (int i = 0; i <= teeth * 2; ++i)
    {
        const float a = juce::MathConstants<float>::twoPi * (float)i / (float)(teeth * 2) + ang;
        const float rr = (i % 2 == 0) ? kr : kr * 0.95f;
        const float px = cx + std::sin(a) * rr, py = cy - std::cos(a) * rr;
        if (i == 0) knurl.startNewSubPath(px, py); else knurl.lineTo(px, py);
    }
    knurl.closeSubPath();
    g.setColour(juce::Colour(0xff222222)); g.fillPath(knurl);

    const float cr = kr * 0.80f;
    juce::ColourGradient cap(juce::Colour(0xff444444), cx - cr * 0.5f, cy - cr * 0.7f, juce::Colour(0xff1d1d1d), cx + cr * 0.4f, cy + cr * 0.9f, false);
    g.setGradientFill(cap); g.fillEllipse(cx - cr, cy - cr, cr * 2.f, cr * 2.f);
    g.setColour(juce::Colours::white.withAlpha(0.10f));
    juce::Path rim; rim.addCentredArc(cx, cy, cr - 0.8f, cr - 0.8f, 0.f, -2.4f, -0.5f, true);
    g.strokePath(rim, juce::PathStrokeType(1.2f));
    g.setColour(juce::Colours::black.withAlpha(0.6f)); g.drawEllipse(cx - cr, cy - cr, cr * 2.f, cr * 2.f, 0.8f);

    const juce::Point<float> p0(cx + std::sin(ang) * cr * 0.18f, cy - std::cos(ang) * cr * 0.18f);
    const juce::Point<float> p1(cx + std::sin(ang) * kr * 0.97f, cy - std::cos(ang) * kr * 0.97f);
    g.setColour(juce::Colour(0xffeceee8));
    g.drawLine({ p0, p1 }, juce::jmax(2.f, kr * 0.09f));
}

void LookAndFeel::drawComboBox(juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    auto b = juce::Rectangle<float>(0, 0, (float)w, (float)h);
    g.setColour(kPanelLight.withAlpha(0.7f)); g.drawRoundedRectangle(b.reduced(0.5f).translated(0, 1.f), 3.f, 1.f); // bevel highlight
    g.setColour(kDisplay); g.fillRoundedRectangle(b.reduced(0.5f), 3.f);
    g.setColour(juce::Colours::black); g.drawRoundedRectangle(b.reduced(0.5f), 3.f, 1.f);
    juce::Path arrow;
    const float ax = (float)w - 12.f, ay = (float)h * 0.5f;
    arrow.addTriangle(ax - 4.5f, ay - 2.f, ax + 4.5f, ay - 2.f, ax, ay + 3.5f);
    g.setColour(kPad); g.fillPath(arrow);
}

void LookAndFeel::positionComboBoxText(juce::ComboBox& box, juce::Label& l)
{
    l.setBounds(5, 1, box.getWidth() - 24, box.getHeight() - 2);
    l.setFont(getComboBoxFont(box));
}

void LookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool hi, bool)
{
    // pill switch like the reference hardware: slate track, cream lever
    const bool on = b.getToggleState();
    const float th = 15.f, tw = 30.f, ty = ((float)b.getHeight() - th) * 0.5f;
    juce::Rectangle<float> track(1.f, ty, tw, th);
    g.setColour(on ? kPlate : juce::Colour(0xff5d7176)); g.fillRoundedRectangle(track, th * 0.5f);
    g.setColour(kInk.withAlpha(0.8f)); g.drawRoundedRectangle(track, th * 0.5f, 1.f);
    const float kx = on ? track.getRight() - th + 1.f : track.getX() + 1.f;
    g.setColour(on ? kPad : juce::Colour(0xffc9d3d5)); g.fillEllipse(kx, ty + 1.f, th - 2.f, th - 2.f);
    g.setColour(kInk.withAlpha(0.7f)); g.drawEllipse(kx, ty + 1.f, th - 2.f, th - 2.f, 0.8f);
    g.setColour(hi ? kInk.brighter(0.3f) : kInk);
    g.setFont(font(12.f));
    g.drawText(b.getButtonText(), (int)tw + 8, 0, b.getWidth() - (int)tw - 8, b.getHeight(), juce::Justification::centredLeft, true);
}

void LookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour& c, bool hi, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced(1.f);
    g.setColour(juce::Colours::black.withAlpha(0.25f)); g.fillRoundedRectangle(r.translated(0, 1.5f), 3.f);
    auto col = down ? c.darker(0.15f) : (hi ? c.brighter(0.06f) : c);
    juce::ColourGradient gr(col.brighter(0.08f), r.getX(), r.getY(), col.darker(0.08f), r.getX(), r.getBottom(), false);
    g.setGradientFill(gr); g.fillRoundedRectangle(r, 3.f);
    g.setColour(col.darker(0.55f)); g.drawRoundedRectangle(r, 3.f, 1.f);
}

juce::Label* LookAndFeel::createSliderTextBox(juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox(s);
    l->setFont(font(12.f));
    l->setColour(juce::Label::textColourId, kInk);
    l->setColour(juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setJustificationType(juce::Justification::centred);
    return l;
}

void LookAndFeel::drawTooltip(juce::Graphics& g, const juce::String& text, int w, int h)
{
    g.fillAll(kDisplay);
    g.setColour(kDisplayText); g.setFont(font(13.f, false));
    g.drawFittedText(text, 6, 2, w - 12, h - 4, juce::Justification::centredLeft, 3);
}

// ============================================================================ widgets
Knob::Knob(PragProcessor& p, int paramIndex, const juce::String& t, bool sm) : index(paramIndex), proc(p), title(t), small(sm)
{
    const auto& d = prag::kParams[paramIndex];
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, true, 100, 20);
    slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.22f, juce::MathConstants<float>::pi * 2.78f, true);
    slider.setMouseDragSensitivity(260);
    slider.setPopupMenuEnabled(false);
    slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    slider.setColour(juce::Slider::textBoxTextColourId, kInk);
    slider.getProperties().set("bipolar", d.min < 0.f && d.max > 0.f);
    addAndMakeVisible(slider);
    att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, d.id, slider);
    slider.setDoubleClickReturnValue(true, d.def);
    slider.addMouseListener(this, false);
    const auto tip = juce::String(d.name) + "\nDouble-click: default   Right-click: MIDI learn";
    setTooltip(tip); slider.setTooltip(tip);
}

void Knob::resized()
{
    const int th = small ? 15 : 18;
    slider.setBounds(0, th, getWidth(), getHeight() - th);
}

void Knob::paint(juce::Graphics& g)
{
    if (proc.learningParam() == index)
    {
        g.setColour(kPad.withAlpha(0.35f)); g.fillRoundedRectangle(getLocalBounds().toFloat(), 5.f);
        g.setColour(kRed); g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.75f), 5.f, 1.5f);
    }
    g.setColour(kInk);
    g.setFont(font(small ? 11.f : 12.5f));
    g.drawFittedText(title, 0, 0, getWidth(), small ? 15 : 18, juce::Justification::centred, 1, 0.75f);
    if (proc.ccForParam(index) >= 0)
    {
        g.setColour(kLedOn); g.fillEllipse((float)getWidth() - 8.f, small ? 17.f : 20.f, 5.f, 5.f);
    }
}

void Knob::mouseDown(const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) return;
    juce::PopupMenu m;
    const int cc = proc.ccForParam(index);
    m.addSectionHeader(prag::kParams[index].name);
    m.addItem(1, proc.learningParam() == index ? "Cancel MIDI Learn" : "MIDI Learn");
    m.addItem(2, cc >= 0 ? "Clear MIDI (CC " + juce::String(cc) + ")" : juce::String("Clear MIDI"), cc >= 0);
    m.addItem(3, "Reset to Default");
    juce::Component::SafePointer<Knob> safe(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&slider), [safe](int r)
    {
        if (safe == nullptr) return;
        auto& k = *safe;
        if (r == 1) { if (k.proc.learningParam() == k.index) k.proc.cancelMidiLearn(); else k.proc.startMidiLearn(k.index); }
        else if (r == 2) k.proc.clearMidiLearn(k.index);
        else if (r == 3) k.slider.setValue(prag::kParams[k.index].def, juce::sendNotificationSync);
        k.repaint();
    });
}

Choice::Choice(PragProcessor& p, int paramIndex, const juce::String& t) : title(t)
{
    const auto& d = prag::kParams[paramIndex];
    if (auto* cp = dynamic_cast<juce::AudioParameterChoice*>(p.apvts.getParameter(d.id)))
        box.addItemList(cp->choices, 1);
    box.setTooltip(d.name);
    addAndMakeVisible(box);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.apvts, d.id, box);
}

void Choice::resized() { const int th = getHeight() >= 46 ? 18 : 16; box.setBounds(0, th, getWidth(), getHeight() - th); }

void Choice::paint(juce::Graphics& g)
{
    const int th = getHeight() >= 46 ? 18 : 16;
    g.setColour(kInk); g.setFont(font(th == 18 ? 12.f : 11.f));
    g.drawFittedText(title, 0, 0, getWidth(), th, juce::Justification::centred, 1, 0.75f);
}

Switch::Switch(PragProcessor& p, int paramIndex, const juce::String& t)
{
    btn.setButtonText(t);
    btn.setTooltip(prag::kParams[paramIndex].name);
    addAndMakeVisible(btn);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.apvts, prag::kParams[paramIndex].id, btn);
}

void StepLed::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced(4.f);
    g.setColour(juce::Colours::black.withAlpha(0.55f)); g.fillEllipse(b.expanded(2.f));   // bezel
    if (on)
    {
        g.setColour(kLedOn.withAlpha(0.35f)); g.fillEllipse(b.expanded(4.f));
        juce::ColourGradient gr(juce::Colour(0xffff6a5a), b.getCentreX() - 2.f, b.getCentreY() - 2.f, kLedOn, b.getRight(), b.getBottom(), true);
        g.setGradientFill(gr);
    }
    else g.setColour(kLedOff);
    g.fillEllipse(b);
}

void Meter::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour(kDisplay); g.fillRoundedRectangle(b, 3.f);
    g.setColour(juce::Colours::black); g.drawRoundedRectangle(b.reduced(0.5f), 3.f, 1.f);
    auto inner = b.reduced(5.f);
    const float bw = (inner.getWidth() - 4.f) * 0.5f;
    auto bar = [&](float x, float v)
    {
        juce::Rectangle<float> r(x, inner.getY(), bw, inner.getHeight());
        const float db = juce::Decibels::gainToDecibels(v, -60.f);
        const float f = juce::jlimit(0.f, 1.f, (db + 60.f) / 66.f);
        const int segs = 24;
        const float sh = r.getHeight() / (float)segs;
        for (int s = 0; s < segs; ++s)
        {
            const float t = (float)(s + 1) / (float)segs;
            auto seg = juce::Rectangle<float>(r.getX(), r.getBottom() - sh * (float)(s + 1) + 1.f, bw, sh - 2.f);
            const bool lit = t <= f + 1e-3f;
            const juce::Colour c = t > 0.9f ? kLedOn : kPad;
            g.setColour(lit ? c : c.withAlpha(0.10f));
            g.fillRect(seg);
        }
    };
    bar(inner.getX(), lv); bar(inner.getX() + bw + 4.f, rv);
}

TempoDisplay::TempoDisplay()
{
    setEditable(false, true, true);   // double-click edits, losing focus cancels (only Enter confirms)
    setJustificationType(juce::Justification::centred);
    setTooltip("Tempo. Double-click to type a BPM value (20 - 300), Enter to confirm, Esc to cancel");
    onEditorShow = [this]
    {
        if (auto* ed = getCurrentTextEditor())
        {
            ed->setInputRestrictions(6, "0123456789.,");
            ed->setFont(pragui::font(26.f));
            ed->setJustification(juce::Justification::centred);
            ed->setText(juce::String(shownBpm, 1), false);
            ed->selectAll();
        }
    };
    onTextChange = [this]
    {
        if (onTempoEntered) onTempoEntered(0.f);
    };
}

void TempoDisplay::setReadout(const juce::String& mode, float bpm)
{
    if (isBeingEdited()) return;
    if (mode != modeText || std::abs(bpm - shownBpm) > 0.049f || (errorUntil != 0 && juce::Time::getMillisecondCounter() > errorUntil))
    {
        if (errorUntil != 0 && juce::Time::getMillisecondCounter() > errorUntil) { errorUntil = 0; errorText.clear(); }
        modeText = mode; shownBpm = bpm; repaint();
    }
}

void TempoDisplay::flashError(const juce::String& msg)
{
    errorText = msg; errorUntil = juce::Time::getMillisecondCounter() + 1600; repaint();
}

void TempoDisplay::paint(juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour(kPanelLight.withAlpha(0.7f)); g.drawRoundedRectangle(b.reduced(0.5f).translated(0, 1.f), 4.f, 1.f);
    g.setColour(kDisplay); g.fillRoundedRectangle(b.reduced(0.5f), 4.f);
    g.setColour(juce::Colours::black); g.drawRoundedRectangle(b.reduced(0.5f), 4.f, 1.f);
    if (isBeingEdited()) return;
    g.setColour(kDisplayText.withAlpha(0.75f)); g.setFont(pragui::font(11.f));
    g.drawText(errorText.isNotEmpty() ? errorText : modeText, b.removeFromTop(20.f).reduced(8.f, 0), juce::Justification::centred);
    g.setColour(errorText.isNotEmpty() ? kLedOn : kPad); g.setFont(pragui::font(26.f));
    g.drawText(juce::String(shownBpm, 1) + " BPM", b.reduced(6.f, 0).translated(0, -2.f), juce::Justification::centred);
}

Panel::Panel()
{
    // painted-steel texture: fine speckle, worn patches, faint brushing. Generated once, deterministic.
    texture = juce::Image(juce::Image::ARGB, PragEditor::kW, PragEditor::kH, true);
    juce::Graphics g(texture);
    juce::Random rnd(0x5EED);
    for (int i = 0; i < 26; ++i)
    {
        const float x = rnd.nextFloat() * PragEditor::kW, y = rnd.nextFloat() * PragEditor::kH, rr = 60.f + rnd.nextFloat() * 220.f;
        const bool light = rnd.nextBool();
        juce::ColourGradient gr((light ? juce::Colours::white : juce::Colours::black).withAlpha(light ? 0.035f : 0.03f), x, y,
                                juce::Colours::transparentBlack, x + rr, y, true);
        g.setGradientFill(gr); g.fillEllipse(x - rr, y - rr, rr * 2.f, rr * 2.f);
    }
    for (int y = 0; y < PragEditor::kH; y += 2)
    {
        g.setColour(juce::Colours::white.withAlpha(0.006f + 0.01f * rnd.nextFloat()));
        g.drawHorizontalLine(y, 0.f, (float)PragEditor::kW);
    }
    for (int i = 0; i < 9000; ++i)
    {
        const float x = rnd.nextFloat() * PragEditor::kW, y = rnd.nextFloat() * PragEditor::kH;
        g.setColour((rnd.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha(0.04f + 0.05f * rnd.nextFloat()));
        g.fillRect(x, y, 1.f + rnd.nextFloat(), 1.f);
    }
}

static void drawScrew(juce::Graphics& g, float x, float y)
{
    g.setColour(juce::Colours::black.withAlpha(0.3f)); g.fillEllipse(x - 6.f, y - 5.f, 13.f, 13.f);
    juce::ColourGradient gr(juce::Colour(0xff6b7473), x - 3.f, y - 3.f, kScrew.darker(0.4f), x + 4.f, y + 5.f, false);
    g.setGradientFill(gr); g.fillEllipse(x - 6.f, y - 6.f, 12.f, 12.f);
    g.setColour(juce::Colours::black.withAlpha(0.75f));
    g.drawLine(x - 3.8f, y - 1.6f, x + 3.8f, y + 1.6f, 1.6f);
}

void Panel::paint(juce::Graphics& g)
{
    g.fillAll(kPanel);
    g.drawImageAt(texture, 0, 0);

    // header band
    g.setColour(kPanelDark); g.fillRect(0, 0, getWidth(), 64);
    g.setColour(juce::Colours::black.withAlpha(0.25f)); g.drawHorizontalLine(64, 0.f, (float)getWidth());
    g.setColour(kPanelLight.withAlpha(0.8f)); g.drawHorizontalLine(65, 0.f, (float)getWidth());

    // [LOGO] [PRAG] [Percussion machine]
    float x = 22.f;
    if (logo.isValid())
    {
        const float lh = 34.f, lw = lh * (float)logo.getWidth() / (float)logo.getHeight();
        g.setOpacity(1.f);
        g.drawImage(logo, juce::Rectangle<float>(x, 15.f, lw, lh), juce::RectanglePlacement::centred);
        x += lw + 14.f;
    }
    {
        // title weight +10 %: the bold face plus a hairline outline of the glyphs
        const auto titleFont = font(36.f).withExtraKerningFactor(0.16f);
        juce::GlyphArrangement ga; ga.addLineOfText(titleFont, "PRAG", x, 45.f);
        juce::Path p; ga.createPath(p);
        g.setColour(kInk); g.fillPath(p);
        g.strokePath(p, juce::PathStrokeType(0.7f, juce::PathStrokeType::mitered));
        x = p.getBounds().getRight() + 16.f;
        g.setFont(font(19.f, false));
        g.drawText("Percussion machine", (int)x, 22, 240, 28, juce::Justification::centredLeft);
    }
    g.setColour(kInk); g.setFont(font(11.5f));
    g.drawText("ZOOM", 1640, 20, 44, 24, juce::Justification::centredRight);
    drawScrew(g, 10.f, 32.f); drawScrew(g, (float)getWidth() - 10.f, 32.f);

    for (const auto& s : sections)
    {
        auto r = s.r.toFloat();
        if (s.inset)
        {
            g.setColour(juce::Colours::black.withAlpha(0.06f)); g.fillRoundedRectangle(r, 5.f);
        }
        // engraved frame: dark line, light line offset by one pixel
        g.setColour(kPanelLight.withAlpha(0.9f)); g.drawRoundedRectangle(r.translated(1.f, 1.f), 5.f, 1.f);
        g.setColour(kInk.withAlpha(0.45f)); g.drawRoundedRectangle(r, 5.f, 1.f);
        if (! s.inset)
        {
            drawScrew(g, r.getX() + 10.f, r.getY() + 10.f); drawScrew(g, r.getRight() - 10.f, r.getY() + 10.f);
            drawScrew(g, r.getX() + 10.f, r.getBottom() - 10.f); drawScrew(g, r.getRight() - 10.f, r.getBottom() - 10.f);
        }
        if (s.title.isNotEmpty())
        {
            // slate label plate centred on the top edge
            const auto f = font(12.5f).withExtraKerningFactor(0.08f);
            const float tw = juce::GlyphArrangement::getStringWidth(f, s.title) + 34.f;
            juce::Rectangle<float> plate(r.getCentreX() - tw * 0.5f, r.getY() - 1.f, tw, 22.f);
            g.setColour(juce::Colours::black.withAlpha(0.25f)); g.fillRoundedRectangle(plate.translated(0, 1.5f), 3.f);
            g.setColour(kPlate); g.fillRoundedRectangle(plate, 3.f);
            g.setColour(kPlateText); g.setFont(f);
            g.drawText(s.title, plate, juce::Justification::centred);
        }
    }
    g.setFont(font(12.f));
    for (auto& l : labels) { g.setColour(kInk); g.drawFittedText(l.second, l.first, juce::Justification::centred, 2, 0.8f); }
}

// ============================================================================ Editor
pragui::Knob* PragEditor::addKnob(int pid, const juce::String& t, int x, int y, bool small)
{
    auto k = std::make_unique<pragui::Knob>(proc, pid, t, small);
    k->setBounds(x, y, small ? 68 : 100, small ? 92 : 124);
    panel.addAndMakeVisible(*k);
    auto* raw = k.get(); knobs.push_back(raw); controls.push_back(std::move(k));
    return raw;
}

pragui::Choice* PragEditor::addChoice(int pid, const juce::String& t, int x, int y, int w, int h)
{
    auto c = std::make_unique<pragui::Choice>(proc, pid, t);
    c->setBounds(x, y, w, h);
    panel.addAndMakeVisible(*c);
    auto* raw = c.get(); controls.push_back(std::move(c));
    return raw;
}

pragui::Switch* PragEditor::addSwitch(int pid, const juce::String& t, int x, int y, int w)
{
    auto s = std::make_unique<pragui::Switch>(proc, pid, t);
    s->setBounds(x, y, w, 26);
    panel.addAndMakeVisible(*s);
    auto* raw = s.get(); controls.push_back(std::move(s));
    return raw;
}

PragEditor::PragEditor(PragProcessor& p) : AudioProcessorEditor(&p), proc(p)
{
    using namespace prag;
    setLookAndFeel(&lnf);
    panel.logo = juce::ImageCache::getFromMemory(pragui::kLogoPng, (int)pragui::kLogoPngSize);
    addAndMakeVisible(panel);
    panel.setBounds(0, 0, kW, kH);

    // ================================================================ main instrument panel
    section(12, 76, 1752, 600, "");
    auto cx = [](int c) { return 26 + c * 106; };
    const int r1 = 92, r2 = 224;
    addKnob(P_vcoDecay, "VCO DECAY", cx(0), r1);
    addChoice(P_seqPitchMod, "SEQ PITCH MOD", cx(1) + 3, r1 + 34, 98);
    addKnob(P_vco1EgAmt, "VCO 1 EG AMT", cx(2), r1);
    addKnob(P_vco1Freq, "VCO 1 FREQ", cx(3), r1);
    addChoice(P_vco1Wave, "VCO 1 WAVE", cx(4) + 3, r1 + 18, 98);
    addSwitch(P_vco1On, "VCO 1", cx(4) + 10, r1 + 76, 86);
    addKnob(P_vco1Level, "VCO 1 LEVEL", cx(5), r1);
    addChoice(P_vcfMode, "VCF", cx(6) + 3, r1 + 34, 98);
    addKnob(P_cutoff, "CUTOFF", cx(7), r1);
    addKnob(P_resonance, "RESONANCE", cx(8), r1);
    addChoice(P_vcaAttack, "VCA EG", cx(9) + 3, r1 + 34, 98);
    addKnob(P_volume, "VOLUME", cx(10), r1);
    addKnob(P_voices, "VOICES", cx(11), r1);

    addKnob(P_fmAmount, "1-2 FM AMT", cx(0), r2);
    addSwitch(P_hardSync, "HARD SYNC", cx(1) - 2, r2 + 16, 110);
    addChoice(P_fmRoute, "FM ROUTE", cx(1) + 3, r2 + 52, 98);
    addKnob(P_vco2EgAmt, "VCO 2 EG AMT", cx(2), r2);
    addKnob(P_vco2Freq, "VCO 2 FREQ", cx(3), r2);
    addChoice(P_vco2Wave, "VCO 2 WAVE", cx(4) + 3, r2 + 18, 98);
    addSwitch(P_vco2On, "VCO 2", cx(4) + 10, r2 + 76, 86);
    addKnob(P_vco2Level, "VCO 2 LEVEL", cx(5), r2);
    addKnob(P_noiseLevel, "NOISE / EXT", cx(6), r2);
    addKnob(P_vcfDecay, "VCF DECAY", cx(7), r2);
    addKnob(P_vcfEgAmt, "VCF EG AMT", cx(8), r2);
    addKnob(P_noiseVcfMod, "NOISE / VCF MOD", cx(9), r2);
    addKnob(P_vcaDecay, "VCA DECAY", cx(10), r2);
    addSwitch(P_noiseOn, "NOISE", cx(11) + 12, r2 + 48, 86);

    // ---------------------------------------------------------------- clock
    section(1314, 92, 436, 282, "CLOCK", true);
    addChoice(P_seqClock, "CLOCK", 1328, 120, 136);
    addChoice(P_seqDiv, "DIVISION", 1472, 120, 92);
    addKnob(P_bpm, "BPM", 1580, 110, true);
    addKnob(P_tempo, "FREE TEMPO", 1662, 110, true);
    tempoDisplay.setBounds(1328, 214, 236, 64);
    panel.addAndMakeVisible(tempoDisplay);
    tempoDisplay.onTempoEntered = [this](float)
    {
        const auto typed = tempoDisplay.getText();
        tempoDisplay.setText({}, juce::dontSendNotification);   // so the same value can be typed again
        commitTempoText(typed);
    };
    tapBtn.setBounds(1580, 228, 68, 36); panel.addAndMakeVisible(tapBtn);
    tapBtn.setTooltip("Tap the tempo (2 - 5 taps). Switches the clock to Internal BPM");
    tapBtn.onClick = [this] { tap(); };
    addSwitch(P_swingOn, "SWING", 1328, 314, 100);
    addKnob(P_swing, "SWING %", 1440, 284, true);

    // ---------------------------------------------------------------- sequencer
    trigBtn.setBounds(26, 422, 104, 36); panel.addAndMakeVisible(trigBtn);
    addSwitch(P_seqRun, "RUN / STOP", 26, 472, 120);
    advBtn.setBounds(26, 510, 104, 36); panel.addAndMakeVisible(advBtn);
    trigBtn.onClick = [this] { proc.trigRequest.store(true); };
    advBtn.onClick  = [this] { proc.advRequest.store(true); };
    label(146, 444, 84, 20, "PITCH");
    label(146, 572, 84, 20, "VELOCITY");
    for (int k = 0; k < 8; ++k)
    {
        const int x = 232 + k * 134;
        label(x, 394, 134, 16, juce::String(k + 1));
        addKnob(P_seqPitch1 + k, "", x + 33, 408, true);
        leds[(size_t)k].setBounds(x + 55, 506, 24, 24); panel.addAndMakeVisible(leds[(size_t)k]);
        addKnob(P_seqVel1 + k, "", x + 33, 534, true);
    }
    section(1314, 390, 436, 274, "SEQUENCE", true);
    addChoice(P_seqDirection, "DIRECTION", 1328, 420, 132);
    addChoice(P_seqQuantize, "QUANTIZE", 1470, 420, 132);
    addKnob(P_seqLength, "LENGTH", 1328, 494, true);
    addKnob(P_seqPitchRange, "RANGE", 1408, 494, true);

    // ================================================================ line A
    const int ta = 690, tb = 920;
    {
        const int x0 = 12;
        section(x0, ta, 510, 220, "VCO 3");
        addSwitch(P_vco3On, "ON", x0 + 14, ta + 50, 62);
        addChoice(P_vco3Wave, "WAVE", x0 + 80, ta + 32, 96);
        addChoice(P_vco3Track, "TRACK", x0 + 182, ta + 32, 80);
        addChoice(P_vco3Sync, "SYNC", x0 + 268, ta + 32, 80);
        addChoice(P_vco3FmSrc, "FM SRC", x0 + 354, ta + 32, 80);
        addSwitch(P_vco3Ring, "RING", x0 + 440, ta + 50, 66);
        const int ids[] = { P_vco3Octave, P_vco3Semi, P_vco3Fine, P_vco3Pw, P_vco3Level, P_vco3EgAmt, P_vco3FmAmt };
        const char* nm[] = { "OCTAVE", "SEMI", "FINE", "PW / DETUNE", "LEVEL", "EG AMT", "FM AMT" };
        for (int k = 0; k < 7; ++k) addKnob(ids[k], nm[k], x0 + 14 + k * 70, ta + 104, true);
    }
    {
        const int x0 = 530;
        section(x0, ta, 336, 220, "NOISE 2");
        addSwitch(P_noise2On, "ON", x0 + 14, ta + 50, 62);
        addChoice(P_noise2Type, "TYPE", x0 + 80, ta + 32, 80);
        addChoice(P_noise2Filter, "FILTER", x0 + 166, ta + 32, 76);
        addChoice(P_noise2Route, "ROUTE", x0 + 246, ta + 32, 80);
        addKnob(P_noise2Level, "LEVEL", x0 + 14, ta + 104, true);
        addKnob(P_noise2Decay, "DECAY", x0 + 84, ta + 104, true);
        addKnob(P_noise2Color, "COLOR", x0 + 154, ta + 104, true);
    }
    {
        const int x0 = 874;
        section(x0, ta, 262, 220, "LFO");
        addChoice(P_lfoShape, "SHAPE", x0 + 14, ta + 32, 80);
        addSwitch(P_lfoSync, "SYNC", x0 + 100, ta + 50, 76);
        addChoice(P_lfoDiv, "DIVISION", x0 + 178, ta + 32, 72);
        addKnob(P_lfoRate, "RATE", x0 + 14, ta + 104, true);
    }
    {
        const int x0 = 1144;
        section(x0, ta, 620, 220, "PATCH BAY");
        for (int k = 0; k < 4; ++k)
        {
            const int sx = x0 + 14 + (k % 2) * 304, sy = ta + 28 + (k / 2) * 98;
            label(sx, sy + 30, 20, 30, juce::String(k + 1));
            addChoice(P_patch1Src + k * 3, "SOURCE", sx + 24, sy, 156, 44);
            addChoice(P_patch1Dst + k * 3, "DESTINATION", sx + 24, sy + 46, 156, 44);
            addKnob(P_patch1Amt + k * 3, "AMOUNT", sx + 190, sy - 2, true);
        }
    }

    // ================================================================ line B
    {
        const int x0 = 12;
        section(x0, tb, 380, 220, "DISTORTION");
        addSwitch(P_distOn, "ON", x0 + 14, tb + 50, 62);
        addChoice(P_distType, "TYPE", x0 + 80, tb + 32, 124);
        const int ids[] = { P_distDrive, P_distTone, P_distBias, P_distMix, P_distOut };
        const char* nm[] = { "DRIVE", "TONE", "BIAS", "MIX", "OUTPUT" };
        for (int k = 0; k < 5; ++k) addKnob(ids[k], nm[k], x0 + 14 + k * 72, tb + 104, true);
    }
    {
        const int x0 = 400;
        section(x0, tb, 260, 220, "SATURATION");
        addSwitch(P_satOn, "ON", x0 + 14, tb + 50, 62);
        addChoice(P_satType, "TYPE", x0 + 80, tb + 32, 112);
        addKnob(P_satDrive, "DRIVE", x0 + 14, tb + 104, true);
        addKnob(P_satChar, "CHARACTER", x0 + 92, tb + 104, true);
        addKnob(P_satMix, "MIX", x0 + 170, tb + 104, true);
    }
    {
        const int x0 = 668;
        section(x0, tb, 500, 220, "DELAY");
        addSwitch(P_delayOn, "ON", x0 + 14, tb + 50, 62);
        addChoice(P_delayMode, "MODE", x0 + 80, tb + 32, 140);
        addSwitch(P_delaySync, "SYNC", x0 + 230, tb + 50, 70);
        addChoice(P_delayDiv, "DIVISION", x0 + 306, tb + 32, 90);
        const int ids[] = { P_delayTime, P_delayFeedback, P_delayMix, P_delayTone, P_delayWidth, P_delayMod };
        const char* nm[] = { "TIME", "FEEDBACK", "MIX", "TONE", "WIDTH", "MOD" };
        for (int k = 0; k < 6; ++k) addKnob(ids[k], nm[k], x0 + 14 + k * 78, tb + 104, true);
    }
    {
        const int x0 = 1176;
        section(x0, tb, 330, 220, "VOICE / MIDI");
        addChoice(P_midiMode, "MIDI MODE", x0 + 14, tb + 32, 108);
        addChoice(P_envMode, "ENV MODE", x0 + 128, tb + 32, 100);
        addSwitch(P_midiOut, "MIDI OUT", x0 + 236, tb + 36, 90);
        addSwitch(P_extIn, "EXT IN", x0 + 236, tb + 64, 90);
        addKnob(P_bendRange, "BEND", x0 + 14, tb + 104, true);
        addKnob(P_voiceSpread, "SPREAD", x0 + 88, tb + 104, true);
        addKnob(P_midiOutCh, "OUT CH", x0 + 162, tb + 104, true);
    }
    {
        const int x0 = 1514;
        section(x0, tb, 250, 220, "OUTPUT");
        addChoice(P_quality, "QUALITY", x0 + 14, tb + 32, 112);
        addKnob(P_outGain, "LEVEL", x0 + 20, tb + 88);
        meter.setBounds(x0 + 178, tb + 34, 50, 172); panel.addAndMakeVisible(meter);
    }

    // ================================================================ header
    prevBtn.setBounds(620, 16, 32, 32); nextBtn.setBounds(1062, 16, 32, 32);
    presetBox.setBounds(658, 16, 398, 32);
    saveBtn.setBounds(1102, 16, 70, 32); delBtn.setBounds(1178, 16, 78, 32);
    randBtn.setBounds(1266, 14, 132, 36);
    learnLabel.setBounds(1406, 16, 226, 32);
    sizeBox.setBounds(1690, 18, 74, 28);
    for (auto* b : { &prevBtn, &nextBtn, &saveBtn, &delBtn })
    {
        b->setColour(juce::TextButton::buttonColourId, kDisplay);
        b->setColour(juce::TextButton::textColourOffId, kDisplayText);
    }
    randBtn.setColour(juce::TextButton::buttonColourId, kRed);
    randBtn.setColour(juce::TextButton::textColourOffId, kPlateText);
    randBtn.setTooltip("Randomize every sound parameter");
    learnLabel.setColour(juce::Label::textColourId, kRed);
    learnLabel.setFont(font(12.f));
    learnLabel.setJustificationType(juce::Justification::centredLeft);
    for (juce::Component* c : { (juce::Component*)&prevBtn, (juce::Component*)&nextBtn, (juce::Component*)&presetBox, (juce::Component*)&saveBtn,
                                (juce::Component*)&delBtn, (juce::Component*)&randBtn, (juce::Component*)&learnLabel, (juce::Component*)&sizeBox })
        panel.addAndMakeVisible(c);

    prevBtn.onClick = [this] { proc.presets.loadPrev(); proc.updateHostDisplay(juce::AudioProcessor::ChangeDetails().withProgramChanged(true)); };
    nextBtn.onClick = [this] { proc.presets.loadNext(); proc.updateHostDisplay(juce::AudioProcessor::ChangeDetails().withProgramChanged(true)); };
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0 && id - 1 != proc.presets.getCurrent())
        {
            proc.presets.load(id - 1);
            proc.updateHostDisplay(juce::AudioProcessor::ChangeDetails().withProgramChanged(true));
        }
    };
    saveBtn.onClick = [this] { savePreset(); };
    delBtn.onClick = [this] { proc.presets.deleteUser(proc.presets.getCurrent()); refreshPresetBox(); };
    randBtn.onClick = [this] { proc.randomize(); presetBox.setText("Random", juce::dontSendNotification); };

    for (int pct : { 50, 60, 70, 75, 80, 90, 100, 110, 120, 125, 130, 140, 150 }) sizeBox.addItem(juce::String(pct) + "%", pct);
    sizeBox.setTooltip("Interface zoom");
    sizeBox.onChange = [this] { applyScale((float)sizeBox.getSelectedId() / 100.f); };

    refreshPresetBox();
    applyScale(proc.uiScale.load());
    timerCallback();
    startTimerHz(30);
}

PragEditor::~PragEditor()
{
    stopTimer();
    saveWindow.reset();
    setLookAndFeel(nullptr);
}

void PragEditor::applyScale(float s)
{
    s = juce::jlimit(0.5f, 1.5f, s);
    proc.uiScale.store(s);
    panel.setTransform(juce::AffineTransform::scale(s));
    setSize(juce::roundToInt((float)kW * s), juce::roundToInt((float)kH * s));
    sizeBox.setSelectedId(juce::roundToInt(s * 100.f), juce::dontSendNotification);
}

bool PragEditor::commitTempoText(const juce::String& text)
{
    const auto t = text.trim().replaceCharacter(',', '.');
    const bool numeric = t.isNotEmpty() && t.containsOnly("0123456789.") && t.indexOfChar('.') == t.lastIndexOfChar('.');
    const double v = numeric ? t.getDoubleValue() : -1.0;
    if (! numeric || v < 20.0 || v > 300.0)
    {
        tempoDisplay.flashError(numeric ? "OUT OF RANGE: 20 - 300 BPM" : "INVALID TEMPO");
        return false;
    }
    if (auto* p = proc.apvts.getParameter("bpm"))
    {
        p->beginChangeGesture(); p->setValueNotifyingHost(p->convertTo0to1((float)v)); p->endChangeGesture();
    }
    // a typed tempo is an explicit choice of the instrument's own clock
    if (auto* c = proc.apvts.getParameter("seqClock"))
    {
        c->beginChangeGesture(); c->setValueNotifyingHost(c->convertTo0to1(2.f)); c->endChangeGesture();
    }
    tempoDisplay.shownBpm = (float)v;
    tempoDisplay.repaint();
    return true;
}

void PragEditor::tap()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (! taps.empty() && now - taps.back() > 2000.0) taps.clear();
    taps.push_back(now);
    if (taps.size() > 5) taps.erase(taps.begin());
    if (taps.size() >= 2)
    {
        const double avg = (taps.back() - taps.front()) / (double)(taps.size() - 1);
        commitTempoText(juce::String(juce::jlimit(20.0, 300.0, 60000.0 / avg), 1));
    }
}

void PragEditor::refreshPresetBox()
{
    presetBox.clear(juce::dontSendNotification);
    const auto& e = proc.presets.entries();
    juce::String cat;
    for (int i = 0; i < (int)e.size(); ++i)
    {
        if (e[(size_t)i].category != cat) { cat = e[(size_t)i].category; presetBox.addSectionHeading(cat); }
        presetBox.addItem(e[(size_t)i].name, i + 1);
    }
    shownPreset = proc.presets.getCurrent();
    shownCount = e.size();
    presetBox.setSelectedId(shownPreset + 1, juce::dontSendNotification);
    delBtn.setEnabled(juce::isPositiveAndBelow(shownPreset, (int)e.size()) && ! e[(size_t)shownPreset].factory);
}

void PragEditor::savePreset()
{
    saveWindow = std::make_unique<juce::AlertWindow>("Save Preset",
                                                     "Preset name (saved to Documents/PRAG/Presets):",
                                                     juce::MessageBoxIconType::NoIcon, this);
    saveWindow->setLookAndFeel(&lnf);
    saveWindow->addTextEditor("name", proc.presets.currentName() + " 2");
    saveWindow->addButton("Save", 1, juce::KeyPress(juce::KeyPress::returnKey));
    saveWindow->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    saveWindow->enterModalState(true, juce::ModalCallbackFunction::create([this](int r)
    {
        if (r == 1 && saveWindow != nullptr)
        {
            proc.presets.saveUser(saveWindow->getTextEditorContents("name"));
            refreshPresetBox();
        }
    }), false);
}

void PragEditor::timerCallback()
{
    const int step = proc.currentStep.load();
    const bool running = proc.apvts.getRawParameterValue("seqRun")->load() > 0.5f;
    for (int k = 0; k < 8; ++k) leds[(size_t)k].setOn(running && k == step);
    meter.setLevels(proc.meterL.load(), proc.meterR.load());

    {
        const int clk = (int)proc.apvts.getRawParameterValue("seqClock")->load();
        const bool hostTempo = proc.hostHasTempo.load();
        juce::String mode = clk == 1 ? (hostTempo ? "DAW SYNC" : "DAW SYNC - NO HOST TEMPO")
                                     : (clk == 2 ? "INTERNAL CLOCK" : "FREE RATE (DFAM)");
        tempoDisplay.setReadout(mode, proc.effectiveBpm.load());
    }

    const int learn = proc.learningParam();
    if (learn != lastLearn)
    {
        lastLearn = learn;
        learnLabel.setText(learn >= 0 ? "MIDI LEARN: move a controller for " + juce::String(prag::kParams[learn].name) : juce::String(),
                           juce::dontSendNotification);
        for (auto* k : knobs) k->repaint();
    }

    if (proc.presets.entries().size() != shownCount) refreshPresetBox();
    else if (proc.presets.getCurrent() != shownPreset) refreshPresetBox();
}
