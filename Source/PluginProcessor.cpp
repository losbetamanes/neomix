#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

juce::String hz (float f)
{
    return f >= 1000.0f ? juce::String (f / 1000.0f, f >= 10000.0f ? 1 : 2).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") + " kHz"
                        : juce::String (juce::roundToInt (f)) + " Hz";
}
juce::String db (float d) { return (d > 0 ? "+" : "") + juce::String (d, 1) + " dB"; }
} // namespace

//==============================================================================
ChainSettings ChainSettings::make (int profileIndex, float L, float C, float B, float E)
{
    const auto& all = neo::profiles();
    ChainSettings s;
    s.p = all[(size_t) juce::jlimit (0, (int) all.size() - 1, profileIndex)];
    s.limpieza = L; s.control = C; s.brillo = B; s.espacio = E;
    auto& p = s.p;

    // Limpieza: sube/baja el filtro de graves (x0.62 .. x1.62) y escala el corte de EQ (0 .. x2).
    p.hpfHz = p.hpfHz * std::pow (2.0f, (L - 0.5f) * 1.4f);
    p.cut.db = p.cut.db * (2.0f * L);

    // Control: mueve los umbrales de los dos compresores +/-8 dB y suaviza la relacion abajo de la mitad.
    s.compsOn = C > 0.02f;
    const float thrOffset = (0.5f - C) * 16.0f;
    const float ratioScale = juce::jmin (1.0f, C * 2.0f);
    p.c1Thr += thrOffset; p.c2Thr += thrOffset;
    p.c1Ratio = 1.0f + (p.c1Ratio - 1.0f) * ratioScale;
    p.c2Ratio = 1.0f + (p.c2Ratio - 1.0f) * ratioScale;

    // Brillo: escala los realces (0 .. x2) y el de-esser trabaja mas cuando hay mas brillo.
    p.boost1.db *= 2.0f * B;
    p.boost2.db *= 2.0f * B;
    p.dsThr -= (B - 0.5f) * 8.0f;

    // Espacio: cantidad de reverb (0 .. x2) y algo mas de cola.
    p.rvbMix *= 2.0f * E;
    p.rvbSec *= 0.85f + 0.3f * E;

    return s;
}

//==============================================================================
NeoMixProcessor::NeoMixProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "NeoMix", createLayout())
{
    active = ChainSettings::make (0, 0.5f, 0.5f, 0.5f, 0.5f);
}

juce::AudioProcessorValueTreeState::ParameterLayout NeoMixProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    StringArray names;
    for (auto& p : neo::profiles()) names.add (u8 (p.name));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "perfil", 1 }, "Perfil", names, 0));

    auto pct = [] (const char* id, const char* name)
    {
        return std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
                   NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
                   AudioParameterFloatAttributes().withLabel ("%"));
    };
    layout.add (pct ("limpieza", "Limpieza"));
    layout.add (pct ("control",  "Control"));
    layout.add (pct ("brillo",   "Brillo"));
    layout.add (pct ("espacio",  "Espacio"));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "entrada", 1 }, "Entrada",
                   NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, AudioParameterFloatAttributes().withLabel ("dB")));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "salida", 1 }, "Salida",
                   NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f, AudioParameterFloatAttributes().withLabel ("dB")));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "igualar", 1 }, "Igualar volumen", true));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "comparar", 1 }, "Comparar", false));
    return layout;
}

bool NeoMixProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void NeoMixProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    fs = sampleRate;
    comp1.prepare (fs); comp2.prepare (fs); deEsser.prepare (fs);
    reverb.prepare (fs);
    hpf.reset(); cut.reset(); boost1.reset(); boost2.reset();

    dryBuffer.setSize (2, juce::jmax (1, samplesPerBlock));

    msCoeff     = neo::timeCoeff (3000.0f, fs);  // promedio de volumen de 3 s
    gainCoeff   = neo::timeCoeff (200.0f, fs);   // cambios de ganancia suaves
    meterCoeff  = neo::timeCoeff (300.0f, fs);   // medidor tipo VU
    compareCoeff = neo::timeCoeff (30.0f, fs);   // cruce al comparar
    msIn = msChain = msDry = msFinal = 0.0f;
    autoGain = autoGainTarget = dryMatch = dryMatchTarget = 1.0f;
    compareMix = apvts.getRawParameterValue ("comparar")->load() > 0.5f ? 1.0f : 0.0f;
    inGain  = neo::dbToGain (apvts.getRawParameterValue ("entrada")->load());
    outGain = neo::dbToGain (apvts.getRawParameterValue ("salida")->load());
    peakInMeter = peakOutMeter = 0.0f;

    applySettings (currentSettings());
}

ChainSettings NeoMixProcessor::currentSettings() const
{
    auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    return ChainSettings::make ((int) v ("perfil"), v ("limpieza") / 100.0f, v ("control") / 100.0f,
                                v ("brillo") / 100.0f, v ("espacio") / 100.0f);
}

void NeoMixProcessor::applySettings (const ChainSettings& s)
{
    using T = neo::Biquad::Type;
    const auto& p = s.p;
    active = s;

    hpf.setup (T::highPass, fs, p.hpfHz, 0.707, 0.0);
    cut.setup (std::abs (p.cut.db) > 0.05f ? T::peak : T::bypass, fs, p.cut.hz, p.cut.q, p.cut.db);
    boost1.setup (std::abs (p.boost1.db) > 0.05f ? (p.boost1.shelf ? T::highShelf : T::peak) : T::bypass,
                  fs, p.boost1.hz, p.boost1.q, p.boost1.db);
    boost2.setup (std::abs (p.boost2.db) > 0.05f ? (p.boost2.shelf ? T::highShelf : T::peak) : T::bypass,
                  fs, p.boost2.hz, p.boost2.q, p.boost2.db);
    comp1.set (p.c1Thr, p.c1Ratio, p.c1Att, p.c1Rel);
    comp2.set (p.c2Thr, p.c2Ratio, p.c2Att, p.c2Rel);
    if (p.dsOn) deEsser.set (p.dsHz, p.dsBand, p.dsThr, p.dsMax);
    if (p.rvbKind >= 0) reverb.set ((neo::FdnReverb::Kind) p.rvbKind, p.rvbSec, p.rvbPreMs);
}

void NeoMixProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = juce::jmin (2, getTotalNumInputChannels(), buffer.getNumChannels());
    const int n = buffer.getNumSamples();
    if (numCh == 0 || n == 0) return;

    for (int ch = numCh; ch < buffer.getNumChannels(); ++ch)
        buffer.clear (ch, 0, n);

    const auto s = currentSettings();
    applySettings (s);
    const auto& p = active.p;

    const float inTarget  = neo::dbToGain (apvts.getRawParameterValue ("entrada")->load());
    const float outTarget = neo::dbToGain (apvts.getRawParameterValue ("salida")->load());
    const bool  igualar   = apvts.getRawParameterValue ("igualar")->load() > 0.5f;
    const float compareTarget = apvts.getRawParameterValue ("comparar")->load() > 0.5f ? 1.0f : 0.0f;

    dryBuffer.setSize (2, n, false, false, true);
    for (int ch = 0; ch < numCh; ++ch)
        dryBuffer.copyFrom (ch, 0, buffer, ch, 0, n);

    float* chans[2] { buffer.getWritePointer (0), numCh > 1 ? buffer.getWritePointer (1) : nullptr };
    const float* dry[2] { dryBuffer.getReadPointer (0), numCh > 1 ? dryBuffer.getReadPointer (1) : nullptr };

    const float gate = 1.0e-5f;          // ~ -50 dBFS (cuadratico): no medir silencios
    float maxGr1 = 0.0f, maxGr2 = 0.0f, maxGrDs = 0.0f;
    const float invCh = 1.0f / (float) numCh;

    for (int i = 0; i < n; ++i)
    {
        inGain  = inTarget  + gainCoeff * (inGain  - inTarget);
        outGain = outTarget + gainCoeff * (outGain - outTarget);

        float x[2] {}, d[2] {};
        float sqIn = 0.0f, sqDry = 0.0f;
        for (int ch = 0; ch < numCh; ++ch)
        {
            d[ch] = dry[ch][i];
            x[ch] = d[ch] * inGain;
            sqIn += x[ch] * x[ch]; sqDry += d[ch] * d[ch];
            peakInMeter = juce::jmax (peakInMeter, std::abs (x[ch]));
        }
        sqIn *= invCh; sqDry *= invCh;

        // 1) filtro de graves  2) EQ que quita
        for (int ch = 0; ch < numCh; ++ch)
        {
            x[ch] = hpf.process (x[ch], ch);
            if (cut.active()) x[ch] = cut.process (x[ch], ch);
        }

        // 3) compresor de picos (detector de pico enlazado)
        if (active.compsOn && p.c1On)
        {
            float det = 0.0f;
            for (int ch = 0; ch < numCh; ++ch) det = juce::jmax (det, std::abs (x[ch]));
            const float g = comp1.computeGain (det);
            for (int ch = 0; ch < numCh; ++ch) x[ch] *= g;
            maxGr1 = juce::jmax (maxGr1, comp1.grDb);
        }

        // 4) de-esser / control de dureza
        if (p.dsOn)
        {
            deEsser.process (x, numCh);
            maxGrDs = juce::jmax (maxGrDs, deEsser.grDb);
        }

        // 5) compresor de nivelacion
        if (active.compsOn && p.c2On)
        {
            float det = 0.0f;
            for (int ch = 0; ch < numCh; ++ch) det = juce::jmax (det, std::abs (x[ch]));
            const float g = comp2.computeGain (det);
            for (int ch = 0; ch < numCh; ++ch) x[ch] *= g;
            maxGr2 = juce::jmax (maxGr2, comp2.grDb);
        }

        // 6) EQ que suma  7) saturacion
        for (int ch = 0; ch < numCh; ++ch)
        {
            if (boost1.active()) x[ch] = boost1.process (x[ch], ch);
            if (boost2.active()) x[ch] = boost2.process (x[ch], ch);
            x[ch] = sat.process (x[ch], p.sat);
        }

        // 8) reverb (en paralelo, como un envio)
        if (p.rvbKind >= 0 && p.rvbMix > 0.0005f)
        {
            float rl = 0.0f, rr = 0.0f;
            const float mono = numCh > 1 ? 0.5f * (x[0] + x[1]) : x[0];
            reverb.process (mono, rl, rr);
            if (numCh > 1) { x[0] += p.rvbMix * rl; x[1] += p.rvbMix * rr; }
            else           { x[0] += p.rvbMix * 0.5f * (rl + rr); }
        }

        // 9) igualar volumen: la cadena sale con el mismo volumen promedio con que entro
        float sqChain = 0.0f;
        for (int ch = 0; ch < numCh; ++ch) sqChain += x[ch] * x[ch];
        sqChain *= invCh;
        if (sqIn > gate)
        {
            msIn    = sqIn    + msCoeff * (msIn    - sqIn);
            msChain = sqChain + msCoeff * (msChain - sqChain);
        }
        if (igualar && msIn > gate && msChain > 1.0e-9f)
            autoGainTarget = juce::jlimit (0.25f, 4.0f, std::sqrt (msIn / msChain));   // +/-12 dB
        else if (! igualar)
            autoGainTarget = 1.0f;
        autoGain = autoGainTarget + gainCoeff * (autoGain - autoGainTarget);

        // 10) salida + comparar (original al mismo volumen)
        float sqFinal = 0.0f;
        for (int ch = 0; ch < numCh; ++ch)
        {
            x[ch] *= autoGain * outGain;
            sqFinal += x[ch] * x[ch];
        }
        sqFinal *= invCh;
        if (sqDry > gate)
        {
            msDry   = sqDry   + msCoeff * (msDry   - sqDry);
            msFinal = sqFinal + msCoeff * (msFinal - sqFinal);
        }
        if (msDry > gate && msFinal > 1.0e-9f)
            dryMatchTarget = juce::jlimit (0.125f, 8.0f, std::sqrt (msFinal / msDry));   // +/-18 dB
        dryMatch = dryMatchTarget + gainCoeff * (dryMatch - dryMatchTarget);
        compareMix = compareTarget + compareCoeff * (compareMix - compareTarget);

        for (int ch = 0; ch < numCh; ++ch)
        {
            const float y = x[ch] + compareMix * (d[ch] * dryMatch - x[ch]);
            chans[ch][i] = y;
            peakOutMeter = juce::jmax (peakOutMeter, std::abs (y));
        }
    }

    // Medidores: nivel promedio (para la zona ideal de -18 dBFS) y reduccion de ganancia
    meterIn.store (neo::gainToDb (std::sqrt (juce::jmax (msIn, 1.0e-10f))));
    meterOut.store (neo::gainToDb (std::sqrt (juce::jmax (msFinal, 1.0e-10f))));
    peakInMeter = peakOutMeter = 0.0f;
    grPicos.store (maxGr1); grNivel.store (maxGr2); grDeEsser.store (maxGrDs);
    autoGainDb.store (neo::gainToDb (autoGain));
}

//==============================================================================
juce::StringArray NeoMixProcessor::describeChain() const
{
    const auto s = currentSettings();
    const auto& p = s.p;
    juce::StringArray out;

    out.add (u8 ("1. Filtro de graves en ") + hz (p.hpfHz) + u8 (": quita retumbes, golpes al micrófono y ruido que no es música."));
    if (std::abs (p.cut.db) > 0.05f)
        out.add (u8 ("2. EQ que quita: ") + db (p.cut.db) + " en " + hz (p.cut.hz) + u8 (". Se quita antes de sumar: limpia el sonido \"a caja\" o barroso."));
    else
        out.add (u8 ("2. EQ que quita: apagado (Limpieza en 0)."));

    if (s.compsOn && p.c1On)
        out.add (u8 ("3. Compresor de picos: umbral ") + juce::String (p.c1Thr, 1) + " dBFS, " + juce::String (p.c1Ratio, 1)
                 + ":1, ataque " + juce::String (p.c1Att, 0) + " ms, salida " + juce::String (p.c1Rel, 0)
                 + u8 (" ms. Atrapa los golpes fuertes."));
    else
        out.add (u8 ("3. Compresor de picos: apagado."));

    if (p.dsOn)
        out.add (u8 (p.dsBand ? "4. Control de dureza en " : "4. De-esser desde ") + hz (p.dsHz) + u8 (", hasta ") + db (-p.dsMax)
                 + u8 (". Solo baja esa zona cuando se pasa (eses, púas, soplido)."));
    else
        out.add (u8 ("4. De-esser: no hace falta en este instrumento."));

    if (s.compsOn && p.c2On)
        out.add (u8 ("5. Compresor de nivelación: umbral ") + juce::String (p.c2Thr, 1) + " dBFS, " + juce::String (p.c2Ratio, 1)
                 + u8 (":1, lento. Empareja frases fuertes y suaves. Dos compresores suaves suenan más naturales que uno fuerte."));
    else
        out.add (u8 ("5. Compresor de nivelación: no se usa aquí."));

    juce::String add = u8 ("6. EQ que suma: ");
    bool any = false;
    for (auto* b : { &p.boost1, &p.boost2 })
        if (std::abs (b->db) > 0.05f)
        {
            add << (any ? ", " : "") << db (b->db) << (b->shelf ? " desde " : " en ") << hz (b->hz);
            any = true;
        }
    out.add (any ? add + u8 (". Se suma al final, después de controlar el sonido.") : u8 ("6. EQ que suma: apagado (Brillo en 0)."));

    out.add (p.sat > 0.001f ? u8 ("7. Saturación suave: ") + juce::String (juce::roundToInt (p.sat * 100)) + u8 (" %. Da cuerpo y ayuda a que se oiga en parlantes pequeños.")
                            : u8 ("7. Saturación: apagada para este instrumento."));

    if (p.rvbKind >= 0 && p.rvbMix > 0.0005f)
    {
        const char* k = p.rvbKind == 0 ? "Room" : (p.rvbKind == 1 ? "Plate" : "Hall");
        out.add (u8 ("8. Reverb ") + k + " de " + juce::String (p.rvbSec, 1) + " s, pre-delay " + juce::String (p.rvbPreMs, 0)
                 + " ms, mezcla " + juce::String (juce::roundToInt (p.rvbMix * 100)) + u8 (" %. Filtrada (300 Hz a 8 kHz) para no ensuciar."));
    }
    else
        out.add (u8 ("8. Reverb: sin reverb."));

    out.add (u8 ("9. Igualar volumen: la salida queda al mismo volumen que la entrada, para juzgar el sonido y no el volumen."));
    return out;
}

//==============================================================================
void NeoMixProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void NeoMixProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* NeoMixProcessor::createEditor() { return new NeoMixEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new NeoMixProcessor(); }
