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

    verDentro.setButtonText ("Modo Aprender");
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

    static const char* stepNames[8] = { "1 Filtro de graves", "2 EQ que quita", "3 Compresor de picos", "4 De-esser",
                                        "5 Compresor de nivelaci\xc3\xb3n", "6 EQ que suma", "7 Saturaci\xc3\xb3n", "8 Reverb" };
    for (int k = 0; k < 8; ++k)
    {
        stepOn[(size_t) k].setButtonText ("");
        stepAtt[(size_t) k] = std::make_unique<ButtonAtt> (proc.apvts, "p" + juce::String (k + 1), stepOn[(size_t) k]);
        stepName[(size_t) k].setButtonText (u8 (stepNames[k]));
        stepName[(size_t) k].onClick = [this, k] { selStep = k; updateLearn(); };
        stepSolo[(size_t) k].setButtonText ("Solo");
        stepSolo[(size_t) k].onClick = [this, k]
        {
            if (auto* prm = proc.apvts.getParameter ("solo"))
            {
                const int cur = juce::roundToInt (proc.apvts.getRawParameterValue ("solo")->load());
                prm->setValueNotifyingHost (prm->convertTo0to1 ((float) (cur == k + 1 ? 0 : k + 1)));
            }
        };
        stepRead[(size_t) k].setFont (juce::FontOptions (12.0f));
        stepRead[(size_t) k].setColour (juce::Label::textColourId, kDim);
        for (juce::Component* comp : std::initializer_list<juce::Component*> { &stepOn[(size_t) k], &stepName[(size_t) k], &stepSolo[(size_t) k], &stepRead[(size_t) k] })
            addChildComponent (*comp);
    }

    manual.setButtonText ("Manual (reemplaza las 4 perillas)");
    manualAtt = std::make_unique<ButtonAtt> (proc.apvts, "manual", manual);
    addChildComponent (manual);
    copyBtn.setButtonText ("Copiar valores del perfil");
    copyBtn.onClick = [this] { proc.copyProfileToManual(); };
    addChildComponent (copyBtn);
    {
        struct D { const char* id; const char* name; const char* unit; };
        static const D d[8] = { { "m_hpf", "Graves (filtro)", " Hz" }, { "m_cuthz", "Corte: frecuencia", " Hz" }, { "m_cutdb", "Corte: cantidad", " dB" },
                                { "m_thr", "Picos: umbral", " dB" }, { "m_ratio", "Picos: relaci\xc3\xb3n", ":1" }, { "m_b1db", "Presencia", " dB" },
                                { "m_b2db", "Aire", " dB" }, { "m_rvb", "Reverb", " %" } };
        for (size_t k = 0; k < 8; ++k)
        {
            auto& m = msl[k];
            m.s.setSliderStyle (juce::Slider::LinearHorizontal);
            m.s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 18);
            m.s.setTextValueSuffix (d[k].unit);
            m.s.setColour (juce::Slider::trackColourId, kGold);
            m.s.setColour (juce::Slider::thumbColourId, kText);
            m.att = std::make_unique<SliderAtt> (proc.apvts, d[k].id, m.s);
            m.l.setText (u8 (d[k].name), juce::dontSendNotification);
            m.l.setFont (juce::FontOptions (12.5f));
            addChildComponent (m.s); addChildComponent (m.l);
        }
    }

    startTimerHz (15);
}

NeoMixEditor::~NeoMixEditor()
{
    setLookAndFeel (nullptr);
}

void NeoMixEditor::showInside (bool show)
{
    inside.setVisible (show);
    for (int k = 0; k < 8; ++k)
    {
        stepOn[(size_t) k].setVisible (show); stepName[(size_t) k].setVisible (show);
        stepSolo[(size_t) k].setVisible (show); stepRead[(size_t) k].setVisible (show);
    }
    manual.setVisible (show); copyBtn.setVisible (show);
    for (auto& m : msl) { m.s.setVisible (show); m.l.setVisible (show); }
    verDentro.setButtonText (show ? "Volver" : "Modo Aprender");
    if (show) updateLearn();
    setSize (680, show ? 880 : 520);
    resized();
}

void NeoMixEditor::updateLearn()
{
    const auto lines = proc.describeChain();
    inside.setText (selStep < lines.size() ? lines[selStep] : juce::String(), false);
    const int soloNow = juce::roundToInt (proc.apvts.getRawParameterValue ("solo")->load());
    for (int k = 0; k < 8; ++k)
    {
        stepName[(size_t) k].setToggleState (k == selStep, juce::dontSendNotification);
        stepSolo[(size_t) k].setToggleState (soloNow == k + 1, juce::dontSendNotification);
        juce::String t;
        const float d = proc.stepDeltaDb[(size_t) k].load();
        if (k == 2)      t = u8 ("baja ") + juce::String (proc.grPicos.load(), 1) + " dB los golpes";
        else if (k == 3) t = u8 ("baja ") + juce::String (proc.grDeEsser.load(), 1) + " dB la zona dura";
        else if (k == 4) t = u8 ("baja ") + juce::String (proc.grNivel.load(), 1) + " dB lo fuerte";
        else             t = u8 ("cambia el volumen ") + (d >= 0 ? "+" : "") + juce::String (d, 1) + " dB";
        stepRead[(size_t) k].setText (t, juce::dontSendNotification);
    }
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
        updateLearn();
}

void NeoMixEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBg);
    g.setColour (kGold);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("NeoMix", 20, 14, 200, 30, juce::Justification::centredLeft);
    g.setColour (kDim);
    g.setFont (juce::FontOptions (12.5f));
    g.drawText (u8 ("cadena por instrumento · v0.2 prototipo"), 20, 40, 300, 18, juce::Justification::centredLeft);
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
        for (auto& m : macros) { m.knob.setVisible (false); m.name.setVisible (false); m.help.setVisible (false); }
        for (int k = 0; k < 8; ++k)
        {
            auto row = r.removeFromTop (30).reduced (0, 2);
            stepOn[(size_t) k].setBounds (row.removeFromLeft (30));
            stepName[(size_t) k].setBounds (row.removeFromLeft (210));
            row.removeFromLeft (6);
            stepSolo[(size_t) k].setBounds (row.removeFromLeft (56));
            row.removeFromLeft (8);
            stepRead[(size_t) k].setBounds (row);
        }
        r.removeFromTop (8);
        inside.setBounds (r.removeFromTop (92));
        r.removeFromTop (10);
        auto mrow = r.removeFromTop (30);
        manual.setBounds (mrow.removeFromLeft (290));
        copyBtn.setBounds (mrow.removeFromRight (190));
        for (size_t k = 0; k < 8; ++k)
        {
            auto row = r.removeFromTop (26);
            msl[k].l.setBounds (row.removeFromLeft (130));
            msl[k].s.setBounds (row);
        }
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
