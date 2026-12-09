#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

class NeoLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    NeoLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
};

// Barra de medidor vertical: nivel (con zona ideal) o reduccion de ganancia.
class Meter final : public juce::Component
{
public:
    enum class Mode { level, reduction };
    Meter (juce::String name, Mode m) : label (std::move (name)), mode (m) {}
    void setValue (float v) { value = v; repaint(); }
    void paint (juce::Graphics&) override;
private:
    juce::String label;
    Mode mode;
    float value = -100.0f;
};

class NeoMixEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit NeoMixEditor (NeoMixProcessor&);
    ~NeoMixEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void showInside (bool show);
    void updateLearn();

    NeoMixProcessor& proc;
    NeoLookAndFeel lnf;

    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAtt  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    juce::ComboBox perfil;
    std::unique_ptr<ComboAtt> perfilAtt;

    struct Macro
    {
        juce::Slider knob;
        juce::Label name, help;
        std::unique_ptr<SliderAtt> att;
    };
    std::array<Macro, 4> macros;

    juce::Slider entrada, salida;
    juce::Label entradaLbl, salidaLbl;
    std::unique_ptr<SliderAtt> entradaAtt, salidaAtt;

    juce::ToggleButton igualar;
    juce::TextButton comparar, verDentro;
    std::unique_ptr<ButtonAtt> igualarAtt, compararAtt;

    juce::Label tip;
    juce::TextEditor inside;

    // Modo Aprender
    static constexpr int kSteps = 8;
    std::array<juce::ToggleButton, 8> stepOn;
    std::array<std::unique_ptr<ButtonAtt>, 8> stepAtt;
    std::array<juce::TextButton, 8> stepName, stepSolo;
    std::array<juce::Label, 8> stepRead;
    int selStep = 0;

    juce::ToggleButton manual;
    std::unique_ptr<ButtonAtt> manualAtt;
    juce::TextButton copyBtn;
    struct MSlider { juce::Slider s; juce::Label l; std::unique_ptr<SliderAtt> att; };
    std::array<MSlider, 8> msl;

    Meter mIn { "Entrada", Meter::Mode::level }, mOut { "Salida", Meter::Mode::level };
    Meter grPicos { "Picos", Meter::Mode::reduction }, grEses { "Eses", Meter::Mode::reduction },
          grNivel { "Nivel", Meter::Mode::reduction };

    int lastProfile = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NeoMixEditor)
};
