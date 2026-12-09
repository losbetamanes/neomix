// NeoMix - bloques de procesamiento propios (sin reservar memoria en el hilo de audio).
#pragma once

#include <array>
#include <cmath>
#include <vector>
#include <algorithm>

namespace neo
{
constexpr double kPi = 3.14159265358979323846;

inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g) noexcept  { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }

// Coeficiente de un seguidor de un polo para una constante de tiempo en ms.
inline float timeCoeff (float ms, double fs) noexcept
{
    return (float) std::exp (-1.0 / (std::max (0.01, (double) ms) * 0.001 * fs));
}

//==============================================================================
// Biquad (formulas RBJ), forma directa transpuesta II, hasta 2 canales.
struct Biquad
{
    enum class Type { bypass, highPass, lowPass, bandPass, peak, highShelf, lowShelf };

    void setup (Type t, double fs, double f, double q, double gainDb) noexcept
    {
        type = t;
        if (t == Type::bypass) { b0 = 1; b1 = b2 = a1 = a2 = 0; return; }

        f = std::clamp (f, 10.0, fs * 0.45);
        const double A  = std::pow (10.0, gainDb / 40.0);
        const double w0 = 2.0 * kPi * f / fs;
        const double cw = std::cos (w0), sw = std::sin (w0);
        const double alpha = sw / (2.0 * q);
        double B0, B1, B2, A0, A1, A2;

        switch (t)
        {
            case Type::highPass:
                B0 = (1 + cw) / 2; B1 = -(1 + cw); B2 = (1 + cw) / 2;
                A0 = 1 + alpha; A1 = -2 * cw; A2 = 1 - alpha; break;
            case Type::lowPass:
                B0 = (1 - cw) / 2; B1 = 1 - cw; B2 = (1 - cw) / 2;
                A0 = 1 + alpha; A1 = -2 * cw; A2 = 1 - alpha; break;
            case Type::bandPass: // ganancia 0 dB en el centro
                B0 = alpha; B1 = 0; B2 = -alpha;
                A0 = 1 + alpha; A1 = -2 * cw; A2 = 1 - alpha; break;
            case Type::peak:
                B0 = 1 + alpha * A; B1 = -2 * cw; B2 = 1 - alpha * A;
                A0 = 1 + alpha / A; A1 = -2 * cw; A2 = 1 - alpha / A; break;
            case Type::highShelf:
            {
                const double s = 2 * std::sqrt (A) * alpha;
                B0 = A * ((A + 1) + (A - 1) * cw + s);
                B1 = -2 * A * ((A - 1) + (A + 1) * cw);
                B2 = A * ((A + 1) + (A - 1) * cw - s);
                A0 = (A + 1) - (A - 1) * cw + s;
                A1 = 2 * ((A - 1) - (A + 1) * cw);
                A2 = (A + 1) - (A - 1) * cw - s; break;
            }
            case Type::lowShelf:
            {
                const double s = 2 * std::sqrt (A) * alpha;
                B0 = A * ((A + 1) - (A - 1) * cw + s);
                B1 = 2 * A * ((A - 1) - (A + 1) * cw);
                B2 = A * ((A + 1) - (A - 1) * cw - s);
                A0 = (A + 1) + (A - 1) * cw + s;
                A1 = -2 * ((A - 1) + (A + 1) * cw);
                A2 = (A + 1) + (A - 1) * cw - s; break;
            }
            case Type::bypass:
            default:
                B0 = 1; B1 = B2 = A1 = A2 = 0; A0 = 1; break;
        }

        b0 = (float) (B0 / A0); b1 = (float) (B1 / A0); b2 = (float) (B2 / A0);
        a1 = (float) (A1 / A0); a2 = (float) (A2 / A0);
    }

    void reset() noexcept { z1 = {}; z2 = {}; }

    inline float process (float x, int ch) noexcept
    {
        const float y = b0 * x + z1[(size_t) ch];
        z1[(size_t) ch] = b1 * x - a1 * y + z2[(size_t) ch];
        z2[(size_t) ch] = b2 * x - a2 * y;
        return y;
    }

    bool active() const noexcept { return type != Type::bypass; }

    Type type = Type::bypass;
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    std::array<float, 2> z1 {}, z2 {};
};

//==============================================================================
// Compresor feed-forward, rodilla suave, canales enlazados.
struct Compressor
{
    void prepare (double sampleRate) noexcept { fs = sampleRate; reset(); }
    void reset() noexcept { env = 0.0f; grDb = 0.0f; }

    void set (float thresholdDb, float ratio_, float attackMs, float releaseMs, float kneeDb = 6.0f) noexcept
    {
        thr = thresholdDb; ratio = std::max (1.0f, ratio_); knee = kneeDb;
        att = timeCoeff (attackMs, fs); rel = timeCoeff (releaseMs, fs);
    }

    // Recibe el nivel del detector (lineal) y devuelve la ganancia a aplicar (lineal).
    inline float computeGain (float detector) noexcept
    {
        const float c = detector > env ? att : rel;
        env = detector + c * (env - detector);

        const float lvl = gainToDb (env);
        const float over = lvl - thr;
        float gr = 0.0f;
        if (2.0f * over <= -knee)       gr = 0.0f;
        else if (2.0f * over >= knee)   gr = over * (1.0f - 1.0f / ratio);
        else
        {
            const float x = over + knee * 0.5f;
            gr = (1.0f - 1.0f / ratio) * x * x / (2.0f * knee);
        }
        grDb = gr;
        return dbToGain (-gr);
    }

    double fs = 44100.0;
    float thr = 0.0f, ratio = 1.0f, knee = 6.0f, att = 0.0f, rel = 0.0f;
    float env = 0.0f, grDb = 0.0f;
};

//==============================================================================
// De-esser / control de dureza de banda dividida:
// salida = x + (g - 1) * banda(x). Con g = 1 la senal queda intacta.
struct DeEsser
{
    void prepare (double sampleRate) noexcept { fs = sampleRate; comp.prepare (fs); reset(); }
    void reset() noexcept { split.reset(); comp.reset(); }

    void set (float freq, bool bandMode, float thresholdDb, float maxReductionDb) noexcept
    {
        split.setup (bandMode ? Biquad::Type::bandPass : Biquad::Type::highPass, fs, freq, bandMode ? 2.0 : 0.707, 0.0);
        comp.set (thresholdDb, 8.0f, 1.0f, 60.0f, 4.0f);
        maxRed = maxReductionDb;
    }

    // Procesa una muestra de cada canal (enlazados).
    inline void process (float* s, int numCh) noexcept
    {
        float band[2] {};
        float det = 0.0f;
        for (int ch = 0; ch < numCh; ++ch)
        {
            band[ch] = split.process (s[ch], ch);
            det = std::max (det, std::abs (band[ch]));
        }
        float g = comp.computeGain (det);
        const float minG = dbToGain (-maxRed);
        g = std::max (g, minG);
        grDb = -gainToDb (g);
        for (int ch = 0; ch < numCh; ++ch)
            s[ch] += (g - 1.0f) * band[ch];
    }

    double fs = 44100.0;
    Biquad split;
    Compressor comp;
    float maxRed = 6.0f, grDb = 0.0f;
};

//==============================================================================
// Saturacion suave (tanh asimetrica leve) con mezcla. Cantidad 0..1.
struct Saturator
{
    inline float process (float x, float amount) const noexcept
    {
        if (amount <= 0.0001f) return x;
        const float drive = 1.0f + amount * 4.0f;
        const float y = std::tanh (drive * x + 0.05f * amount) - std::tanh (0.05f * amount);
        const float wet = y / std::tanh (drive); // compensa el aumento de volumen
        return x + amount * (wet - x);
    }
};

//==============================================================================
// Reverb de red de retardos con realimentacion (FDN 8 lineas, mezcla Hadamard).
// Tiempo de caida (RT60) real en segundos, pre-delay y filtros de entrada.
class FdnReverb
{
public:
    enum class Kind { room = 0, plate = 1, hall = 2 };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        const int maxLen = (int) (fs * 0.200) + 8;   // lineas de hasta 200 ms
        for (auto& l : lines) { l.assign ((size_t) maxLen, 0.0f); }
        preBuf.assign ((size_t) (fs * 0.150) + 8, 0.0f);
        for (size_t i = 0; i < diff.size(); ++i)
            diff[i].assign ((size_t) (fs * 0.030) + 8, 0.0f);
        inHp.setup (Biquad::Type::highPass, fs, 300.0, 0.707, 0.0);
        inLp.setup (Biquad::Type::lowPass, fs, 8000.0, 0.707, 0.0);
        configured = false;
        reset();
    }

    void reset()
    {
        for (auto& l : lines) std::fill (l.begin(), l.end(), 0.0f);
        std::fill (preBuf.begin(), preBuf.end(), 0.0f);
        for (auto& d : diff) std::fill (d.begin(), d.end(), 0.0f);
        idx = {}; preIdx = 0; diffIdx = {}; lp = {};
        inHp.reset(); inLp.reset();
    }

    void set (Kind k, float rt60Seconds, float preDelayMs)
    {
        if (configured && k == kind && std::abs (rt60Seconds - rt60) < 0.005f && std::abs (preDelayMs - preMs) < 0.5f)
            return;
        configured = true; kind = k; rt60 = std::max (0.2f, rt60Seconds); preMs = preDelayMs;

        static constexpr std::array<float, 8> baseMs { 29.7f, 37.1f, 41.1f, 43.7f, 53.0f, 59.9f, 67.7f, 73.1f };
        const float size   = k == Kind::room ? 0.55f : (k == Kind::plate ? 0.8f : 1.25f);
        const float dampHz = k == Kind::room ? 5000.0f : (k == Kind::plate ? 7500.0f : 4500.0f);

        for (size_t i = 0; i < 8; ++i)
        {
            len[i] = std::clamp ((int) (baseMs[i] * size * 0.001 * fs), 16, (int) lines[i].size() - 1);
            fb[i] = (float) std::pow (10.0, -3.0 * len[i] / (rt60 * fs));
        }
        damp = (float) std::exp (-2.0 * kPi * dampHz / fs);

        static constexpr std::array<float, 4> diffMs { 4.7f, 7.3f, 11.1f, 13.7f };
        for (size_t i = 0; i < 4; ++i)
            diffLen[i] = std::clamp ((int) (diffMs[i] * 0.001 * fs * (k == Kind::plate ? 1.3 : 1.0)), 8, (int) diff[i].size() - 1);

        preLen = std::clamp ((int) (preMs * 0.001 * fs), 0, (int) preBuf.size() - 1);
    }

    // Entrada mono, salida estereo (solo efecto, sin senal original).
    inline void process (float in, float& outL, float& outR) noexcept
    {
        // pre-delay
        float x = in;
        if (preLen > 0)
        {
            preBuf[(size_t) preIdx] = in;
            int r = preIdx - preLen; if (r < 0) r += (int) preBuf.size();
            x = preBuf[(size_t) r];
            if (++preIdx >= (int) preBuf.size()) preIdx = 0;
        }
        x = inLp.process (inHp.process (x, 0), 0);

        // difusores allpass en serie
        for (size_t i = 0; i < 4; ++i)
        {
            auto& b = diff[i];
            int r = diffIdx[i] - diffLen[i]; if (r < 0) r += (int) b.size();
            const float d = b[(size_t) r];
            const float g = 0.6f;
            const float v = x + g * d;
            b[(size_t) diffIdx[i]] = v;
            x = d - g * v;
            if (++diffIdx[i] >= (int) b.size()) diffIdx[i] = 0;
        }

        // leer lineas
        std::array<float, 8> o {};
        for (size_t i = 0; i < 8; ++i)
        {
            auto& b = lines[i];
            int r = idx[i] - len[i]; if (r < 0) r += (int) b.size();
            float v = b[(size_t) r];
            lp[i] = v + damp * (lp[i] - v);   // amortiguacion de agudos
            o[i] = lp[i] * fb[i];
        }

        // mezcla Hadamard 8x8 (rapida) normalizada
        std::array<float, 8> m = o;
        for (size_t h = 1; h < 8; h <<= 1)
            for (size_t i = 0; i < 8; i += h * 2)
                for (size_t j = i; j < i + h; ++j)
                {
                    const float a = m[j], c = m[j + h];
                    m[j] = a + c; m[j + h] = a - c;
                }
        const float norm = 0.35355339f; // 1/sqrt(8)

        for (size_t i = 0; i < 8; ++i)
        {
            auto& b = lines[i];
            b[(size_t) idx[i]] = m[i] * norm + x * ((i & 1) ? -0.5f : 0.5f);
            if (++idx[i] >= (int) b.size()) idx[i] = 0;
        }

        outL = (o[0] - o[2] + o[4] - o[6] + o[1] * 0.5f) * 0.6f;
        outR = (o[1] - o[3] + o[5] - o[7] + o[2] * 0.5f) * 0.6f;
    }

private:
    double fs = 44100.0;
    std::array<std::vector<float>, 8> lines;
    std::array<int, 8> idx {}, len {};
    std::array<float, 8> fb {}, lp {};
    std::array<std::vector<float>, 4> diff;
    std::array<int, 4> diffIdx {}, diffLen {};
    std::vector<float> preBuf;
    int preIdx = 0, preLen = 0;
    float damp = 0.5f;
    Biquad inHp, inLp;
    Kind kind = Kind::plate;
    float rt60 = 1.5f, preMs = 0.0f;
    bool configured = false;
};

} // namespace neo
