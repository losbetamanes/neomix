#include "../Source/PluginProcessor.h"
#include <cstdio>
#include <cmath>

static float rmsDb (const juce::AudioBuffer<float>& b)
{
    double s = 0; int n = b.getNumSamples();
    for (int i = 0; i < n; ++i) s += b.getSample (0, i) * b.getSample (0, i);
    return 10.0f * std::log10 ((float) (s / n) + 1e-12f);
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    NeoMixProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    juce::Random rnd (1);
    int bad = 0;
    for (int prof = 0; prof < 7; ++prof)
    {
        p.apvts.getParameter ("perfil")->setValueNotifyingHost (p.apvts.getParameter ("perfil")->convertTo0to1 ((float) prof));
        float outDb = 0, inDb = 0, tail = 0;
        for (int blk = 0; blk < 800; ++blk)   // ~8.5 s
        {
            juce::AudioBuffer<float> b (2, 512);
            for (int i = 0; i < 512; ++i)
            {
                const double t = (blk * 512 + i) / 48000.0;
                float env = (blk < 500) ? (0.5f + 0.5f * std::sin (6.0 * t)) : 0.0f;   // se calla al final
                float v = env * (0.15f * std::sin (2 * 3.14159 * 220 * t) + 0.05f * (rnd.nextFloat() - 0.5f));
                b.setSample (0, i, v); b.setSample (1, i, v);
            }
            if (blk == 400) inDb = rmsDb (b);
            juce::MidiBuffer m; p.processBlock (b, m);
            for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) if (! std::isfinite (b.getSample (c, i)) || std::abs (b.getSample (c, i)) > 4.0f) ++bad;
            if (blk == 400) outDb = rmsDb (b);
            if (blk == 799) tail = rmsDb (b);
        }
        std::printf ("perfil %d: in %.1f dB out %.1f dB  cola final %.1f dB  paso3 GR %.1f\n", prof, inDb, outDb, tail, p.grPicos.load());
    }
    // apagar todos los pasos = salida igual a la entrada
    for (int k = 1; k <= 8; ++k) p.apvts.getParameter ("p" + juce::String (k))->setValueNotifyingHost (0.0f);
    p.apvts.getParameter ("igualar")->setValueNotifyingHost (0.0f);
    float d = 0;
    for (int blk = 0; blk < 50; ++blk)
    {
        juce::AudioBuffer<float> b (2, 512), o (2, 512);
        for (int i = 0; i < 512; ++i) { float v = 0.1f * std::sin (0.05f * (blk * 512 + i)); b.setSample (0, i, v); b.setSample (1, i, v); }
        o.makeCopyOf (b);
        juce::MidiBuffer m; p.processBlock (b, m);
        if (blk > 25) for (int i = 0; i < 512; ++i) d = std::max (d, std::abs (b.getSample (0, i) - o.getSample (0, i)));
    }
    std::printf ("todos los pasos apagados: diferencia maxima %.5f\n", d);
    std::printf ("valores malos: %d\n", bad);
    return bad == 0 ? 0 : 1;
}
