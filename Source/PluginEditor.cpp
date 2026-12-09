#include "PluginEditor.h"

namespace
{
const juce::Colour kBg   { 0xff15130f };
const juce::Colour kTile { 0xff211e18 };
const juce::Colour kGold { 0xffd9b25f };
const juce::Colour kText { 0xfff1ead9 };
const juce::Colour kDim  { 0xff9a9282 };
const juce::Colour kGood { 0xff6fbf73 };
const juce::Colour kWarn { 0xffe0a44a };
const juce::Colour kBad  { 0xffd9604f };

juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }
} // namespace

//==============================================================================
NeoLookAndFeel::NeoLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, kText);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, kText);
    setColour (juce::ComboBox::backgroundColourId, kTile);
    setColour (juce::ComboBox::textColourId, kText);
    setColour (juce::ComboBox::outlineColourId, kGold.withAlpha (0.5f));
    setColour (juce::ComboBox::arrowColourId, kGold);
    setColour (juce::PopupMenu::backgroundColourId, kTile);
    setColour (juce::PopupMenu::textColourId, kText);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, kGold.withAlpha (0.25f));
    setColour (juce::TextEditor::backgroundColourId, kTile);
    setColour (juce::TextEditor::textColourId, kText);
    setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
}

void NeoLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                       float startAngle, float endAngle, juce::Slider&)
{
    const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);

    g.setColour (kTile);
    g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);

    juce::Path track;
    track.addCentredArc (c.x, c.y, r - 4.0f, r - 4.0f, 0.0f, startAngle, endAngle, true);
    g.setColour (kDim.withAlpha (0.35f));
    g.strokePath (track, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path value;
    value.addCentredArc (c.x, c.y, r - 4.0f, r - 4.0f, 0.0f, startAngle, angle, true);
    g.setColour (kGold);
    g.strokePath (value, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path tick;
    tick.addRoundedRectangle (-2.0f, -(r - 14.0f), 4.0f, r * 0.4f, 2.0f);
    g.setColour (kText);
    g.fillPath (tick, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

void NeoLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    g.setColour (on ? kGold : (over ? kTile.brighter (0.15f) : kTile));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (kGold.withAlpha (on ? 1.0f : 0.5f));
    g.drawRoundedRectangle (r, 8.0f, 1.2f);
}

void NeoLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool)
{
    const auto r = b.getLocalBounds().toFloat();
    const auto box = juce::Rectangle<float> (2.0f, r.getCentreY() - 9.0f, 18.0f, 18.0f);
    g.setColour (kGold);
    g.drawRoundedRectangle (box, 4.0f, 1.4f);
    if (b.getToggleState()) g.fillRoundedRectangle (box.reduced (4.0f), 2.0f);
    g.setColour (kText);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (b.getButtonText(), r.withTrimmedLeft (28.0f), juce::Justification::centredLeft);
}

//==============================================================================
void Meter::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    auto labelArea = area.removeFromBottom (16.0f);
    g.setColour (kDim);
    g.setFont (juce::FontOptions (11.5f));
    g.drawText (label, labelArea.toNearestInt(), juce::Justification::centred);

    const auto bar = area.withSizeKeepingCentre (14.0f, area.getHeight()).reduced (0.0f, 2.0f);
    g.setColour (kTile);
    g.fillRoundedRectangle (bar, 4.0f);

    if (mode == Mode::level)
    {
        // escala -48 .. 0 dBFS; zona ideal -24 a -12
        auto yFor = [&] (float db) { return bar.getBottom() - bar.getHeight() * juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f); };
        g.setColour (kGood.withAlpha (0.18f));
        g.fillRect (juce::Rectangle<float> (bar.getX(), yFor (-12.0f), bar.getWidth(), yFor (-24.0f) - yFor (-12.0f)));
        const float top = yFor (value);
        const auto col = value > -6.0f ? kBad : (value > -12.0f ? kWarn : kGood);
        g.setColour (col);
        g.fillRoundedRectangle (juce::Rectangle<float> (bar.getX(), top, bar.getWidth(), bar.getBottom() - top), 4.0f);
    }
    else
    {
        // reduccion de ganancia 0 .. 12 dB, cae desde arriba
        const float h = bar.getHeight() * juce::jlimit (0.0f, 1.0f, value / 12.0f);
        g.setColour (kGold);
        g.fillRoundedRectangle (juce::Rectangle<float> (bar.getX(), bar.getY(), bar.getWidth(), h), 4.0f);
    }
}

//==============================================================================
NeoMixEditor::NeoMixEditor (NeoMixProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);
    setSize (680, 520);

    for (auto& pr : neo::profiles()) perfil.addItem (u8 (pr.name), perfil.getNumItems() + 1);
    perfilAtt = std::make_unique<ComboAtt> (proc.apvts, "perfil", perfil);
    addAndMakeVisible (perfil);

    struct Def { const char* id; const char* name; const char* help; };
    const std::array<Def, 4> defs {{
        { "limpieza", "Limpieza", "Quita graves y barro" },
        { "control",  "Control",  "Parejo, sin aplastar" },
        { "brillo",   "Brillo",   "Presencia y aire" },
        { "espacio",  "Espacio",  "Reverb" } }};

    for (size_t i = 0; i < 4; ++i)
    {
        auto& m = macros[i];
        m.knob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        m.knob.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 20);
        m.knob.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
        m.knob.setTextValueSuffix (" %");
        m.knob.setNumDecimalPlacesToDisplay (0);
        m.att = std::make_unique<SliderAtt> (proc.apvts, defs[i].id, m.knob);
        m.name.setText (defs[i].name, juce::dontSendNotification);
        m.name.setJustificationType (juce::Justification::centred);
        m.name.setFont (juce::FontOptions (17.0f, juce::Font::bold));
        m.help.setText (u8 (defs[i].help), juce::dontSendNotification);
        m.help.setJustificationType (juce::Justification::centred);
        m.help.setFont (juce::FontOptions (12.0f));
        m.help.setColour (juce::Label::textColourId, kDim);
        addAndMakeVisible (m.knob); addAndMakeVisible (m.name); addAndMakeVisible (m.help);
    }

    auto setupSmall = [this] (juce::Slider& s, juce::Label& l, const char* text)
    {
        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 20);
        s.setTextValueSuffix (" dB");
        s.setColour (juce::Slider::trackColourId, kGold);
        s.setColour (juce::Slider::thumbColourId, kText);
        l.setText (text, juce::dontSendNotification);
        l.setFont (juce::FontOptions (13.0f));
        addAndMakeVisible (s); addAndMakeVisible (l);
    };
    setupSmall (entrada, entradaLbl, "Entrada");
    setupSmall (salida, salidaLbl, "Salida");
    entradaAtt = std::make_unique<SliderAtt> (proc.apvts, "entrada", entrada);
    salidaAtt  = std::make_unique<SliderAtt> (proc.apvts, "salida", salida);

    igualar.setButtonText ("Igualar volumen");
    igualarAtt = std::make_unique<ButtonAtt> (proc.apvts, "igualar", igualar);
    addAndMakeVisible (igualar);

    comparar.setButtonText ("Comparar (original)");
    comparar.setClickingTogglesState (true);
    compararAtt = std::make_unique<ButtonAtt> (proc.apvts, "comparar", comparar);
    addAndMakeVisible (comparar);

    verDentro.setButtonText ("Ver por dentro");
    verDentro.setClickingTogglesState (true);
    verDentro.onClick = [this] { showInside (verDentro.getToggleState()); };
    addAndMakeVisible (verDentro);

    tip.setFont (juce::FontOptions (13.0f));
    tip.setColour (juce::Label::textColourId, kDim);
    tip.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (tip);

    inside.setMultiLine (true, true);
    inside.setReadOnly (true);
    inside.setFont (juce::FontOptions (13.5f));
    inside.setVisible (false);
    addAndMakeVisible (inside);

    for (auto* m : { &mIn, &mOut, &grPicos, &grEses, &grNivel }) addAndMakeVisible (*m);

    startTimerHz (15);
}

NeoMixEditor::~NeoMixEditor()
{
    setLookAndFeel (nullptr);
}

void NeoMixEditor::showInside (bool show)
{
    inside.setVisible (show);
    if (show)
    {
        inside.setText (proc.describeChain().joinIntoString ("\n\n"), false);
        inside.moveCaretToTop (false);
    }
    resized();
}

void NeoMixEditor::timerCallback()
{
    mIn.setValue (proc.meterIn.load());
    mOut.setValue (proc.meterOut.load());
    grPicos.setValue (proc.grPicos.load());
    grEses.setValue (proc.grDeEsser.load());
    grNivel.setValue (proc.grNivel.load());

    const int prof = (int) proc.apvts.getRawParameterValue ("perfil")->load();
    if (prof != lastProfile)
    {
        lastProfile = prof;
        tip.setText (u8 (neo::profiles()[(size_t) prof].tip), juce::dontSendNotification);
    }
    if (inside.isVisible())
    {
        const auto txt = proc.describeChain().joinIntoString ("\n\n");
        if (txt != inside.getText()) { const auto pos = inside.getCaretPosition(); inside.setText (txt, false); inside.setCaretPosition (pos); }
    }
}

void NeoMixEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBg);
    g.setColour (kGold);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("NeoMix", 20, 14, 200, 30, juce::Justification::centredLeft);
    g.setColour (kDim);
    g.setFont (juce::FontOptions (12.5f));
    g.drawText (u8 ("cadena por instrumento · v0.1 prototipo"), 20, 40, 300, 18, juce::Justification::centredLeft);
}

void NeoMixEditor::resized()
{
    auto r = getLocalBounds().reduced (20);
    r.removeFromTop (6);

    auto top = r.removeFromTop (34);
    perfil.setBounds (top.removeFromRight (240));
    r.removeFromTop (14);

    tip.setBounds (r.removeFromTop (22));
    r.removeFromTop (6);

    auto meters = r.removeFromRight (190);
    {
        auto m = meters.reduced (4, 0);
        const int w = m.getWidth() / 5;
        for (auto* c : { &mIn, &grPicos, &grEses, &grNivel, &mOut }) c->setBounds (m.removeFromLeft (w));
    }
    r.removeFromRight (10);

    const int bottomH = 112;
    auto bottom = r.removeFromBottom (bottomH);

    if (inside.isVisible())
    {
        inside.setBounds (r);
        for (auto& m : macros) { m.knob.setVisible (false); m.name.setVisible (false); m.help.setVisible (false); }
    }
    else
    {
        const int cw = r.getWidth() / 2;
        const int ch = r.getHeight() / 2;
        for (size_t i = 0; i < 4; ++i)
        {
            auto& m = macros[i];
            m.knob.setVisible (true); m.name.setVisible (true); m.help.setVisible (true);
            auto cell = juce::Rectangle<int> (r.getX() + (int) (i % 2) * cw, r.getY() + (int) (i / 2) * ch, cw, ch).reduced (4);
            m.name.setBounds (cell.removeFromTop (22));
            m.help.setBounds (cell.removeFromBottom (18));
            m.knob.setBounds (cell);
        }
    }

    auto row1 = bottom.removeFromTop (32);
    entradaLbl.setBounds (row1.removeFromLeft (60));
    entrada.setBounds (row1);
    auto row2 = bottom.removeFromTop (32);
    salidaLbl.setBounds (row2.removeFromLeft (60));
    salida.setBounds (row2);
    bottom.removeFromTop (6);
    auto row3 = bottom.removeFromTop (34);
    igualar.setBounds (row3.removeFromLeft (150));
    verDentro.setBounds (row3.removeFromRight (140));
    row3.removeFromRight (10);
    comparar.setBounds (row3.removeFromRight (170));
}
