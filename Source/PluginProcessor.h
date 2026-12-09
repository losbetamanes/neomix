#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <array>
#include "Dsp.h"
#include "Profiles.h"

// Valores reales de la cadena despues de aplicar las 4 perillas al perfil.
struct ChainSettings
{
    neo::Profile p;          // copia del perfil con los valores ya ajustados
    float limpieza = 0.5f, control = 0.5f, brillo = 0.5f, espacio = 0.5f;
    bool compsOn = true;

    static ChainSettings make (int profileIndex, float limpieza, float control, float brillo, float espacio);
};

class NeoMixProcessor final : public juce::AudioProcessor
{
public:
    NeoMixProcessor();
    ~NeoMixProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "NeoMix"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    ChainSettings currentSettings() const;
    juce::StringArray describeChain() const;   // texto de "Ver por dentro"
    void copyProfileToManual();

    // Medidores (dBFS / dB de reduccion), leidos por la interfaz.
    std::atomic<float> meterIn { -100.0f }, meterOut { -100.0f };
    std::array<std::atomic<float>, 8> stepDeltaDb {};   // cuanto cambia el nivel cada paso (dB)
    std::atomic<float> grPicos { 0.0f }, grDeEsser { 0.0f }, grNivel { 0.0f }, autoGainDb { 0.0f };

private:
    void applySettings (const ChainSettings& s);

    double fs = 44100.0;
    neo::Biquad hpf, cut, boost1, boost2;
    neo::Compressor comp1, comp2;
    neo::DeEsser deEsser;
    neo::Saturator sat;
    neo::FdnReverb reverb;

    ChainSettings active;
    juce::AudioBuffer<float> dryBuffer;

    // volumen: promedios cuadraticos lentos para igualar volumen y comparar
    float msIn = 0.0f, msChain = 0.0f, msDry = 0.0f, msFinal = 0.0f;
    std::array<float, 8> msStepIn {}, msStepOut {};
    float msCoeff = 0.0f, gainCoeff = 0.0f, meterCoeff = 0.0f;
    float autoGain = 1.0f, autoGainTarget = 1.0f;
    float dryMatch = 1.0f, dryMatchTarget = 1.0f;
    float compareMix = 0.0f, compareCoeff = 0.0f;
    float inGain = 1.0f, outGain = 1.0f;
    float peakInMeter = 0.0f, peakOutMeter = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NeoMixProcessor)
};
