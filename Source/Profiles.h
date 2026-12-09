// NeoMix - perfiles por instrumento (valores de partida, ver documento de diseño).
// Umbrales en dBFS pensando en una entrada ajustada a unos -18 dBFS de promedio
// (picos cerca de -8 dBFS), que es la practica comun de estudio.
#pragma once

#include <array>

namespace neo
{
struct Band { float hz = 1000.0f; float db = 0.0f; float q = 1.0f; bool shelf = false; };

struct Profile
{
    const char* name;
    const char* tip;            // consejo corto para el usuario
    float hpfHz;
    Band cut;                   // EQ que quita (db negativo; 0 = apagado)
    bool c1On; float c1Thr, c1Ratio, c1Att, c1Rel;      // compresor de picos
    bool dsOn; float dsHz; bool dsBand; float dsThr, dsMax; // de-esser / dureza
    bool c2On; float c2Thr, c2Ratio, c2Att, c2Rel;      // compresor de nivelacion
    Band boost1, boost2;        // EQ que suma
    float sat;                  // saturacion 0..1
    int rvbKind;                // 0 room, 1 plate, 2 hall, -1 sin reverb
    float rvbSec, rvbPreMs, rvbMix;
};

inline const std::array<Profile, 7>& profiles()
{
    static const std::array<Profile, 7> p {{
        { "Voz masculina", "Canta a un palmo del micrófono. Ajusta Entrada hasta que la barra quede en la zona verde.",
          90.0f,  { 300.0f, -3.0f, 1.4f, false },
          true,  -13.0f, 4.0f, 5.0f, 60.0f,
          true,  6500.0f, false, -30.0f, 5.0f,
          true,  -22.0f, 2.0f, 25.0f, 250.0f,
          { 4000.0f, 2.0f, 0.9f, false }, { 11000.0f, 2.5f, 0.7f, true },
          0.10f, 1, 1.5f, 30.0f, 0.12f },

        { "Voz femenina", "Si las eses molestan, baja un poco Brillo: el de-esser se ajusta solo.",
          120.0f, { 350.0f, -3.0f, 1.4f, false },
          true,  -13.0f, 4.0f, 5.0f, 60.0f,
          true,  7500.0f, false, -30.0f, 5.0f,
          true,  -22.0f, 2.0f, 25.0f, 250.0f,
          { 4500.0f, 2.0f, 0.9f, false }, { 12000.0f, 2.5f, 0.7f, true },
          0.10f, 1, 1.5f, 30.0f, 0.12f },

        { "Guitarra acústica", "Si retumba, sube Limpieza. Si suena apagada, sube Brillo.",
          90.0f,  { 220.0f, -3.0f, 1.2f, false },
          true,  -14.0f, 3.0f, 15.0f, 120.0f,
          true,  3000.0f, true, -26.0f, 3.0f,
          false, 0, 1, 1, 1,
          { 10000.0f, 2.0f, 0.7f, true }, { 1000.0f, 0.0f, 1.0f, false },
          0.0f, 0, 1.0f, 10.0f, 0.10f },

        { "Bajo", "El bajo va sin reverb. Prueba en parlantes pequeños: se debe seguir oyendo.",
          35.0f,  { 250.0f, -2.0f, 1.2f, false },
          true,  -14.0f, 4.0f, 20.0f, 150.0f,
          false, 5000.0f, false, -30.0f, 0.0f,
          true,  -20.0f, 2.0f, 40.0f, 400.0f,
          { 90.0f, 2.0f, 0.9f, false }, { 800.0f, 1.5f, 1.0f, false },
          0.20f, -1, 0.0f, 0.0f, 0.0f },

        { "Percusión", "Bombo legüero, cajón, congas. Control deja pasar el golpe y sostiene el cuerpo.",
          60.0f,  { 400.0f, -3.0f, 1.4f, false },
          true,  -12.0f, 4.0f, 20.0f, 80.0f,
          false, 5000.0f, false, -30.0f, 0.0f,
          false, 0, 1, 1, 1,
          { 4000.0f, 2.0f, 1.0f, false }, { 1000.0f, 0.0f, 1.0f, false },
          0.10f, 0, 0.8f, 5.0f, 0.08f },

        { "Charango", "Si las púas raspan, baja Brillo. Si suena chico, sube Espacio.",
          180.0f, { 500.0f, -2.0f, 1.2f, false },
          true,  -15.0f, 2.0f, 15.0f, 120.0f,
          true,  3000.0f, true, -24.0f, 3.0f,
          false, 0, 1, 1, 1,
          { 10000.0f, 1.5f, 0.7f, true }, { 1000.0f, 0.0f, 1.0f, false },
          0.0f, 1, 1.6f, 20.0f, 0.15f },

        { "Quena", "Si el soplido molesta, baja Brillo. La quena luce con bastante Espacio.",
          280.0f, { 1000.0f, -2.0f, 1.4f, false },
          true,  -15.0f, 2.5f, 12.0f, 150.0f,
          true,  7000.0f, false, -30.0f, 4.0f,
          true,  -22.0f, 2.0f, 30.0f, 300.0f,
          { 2500.0f, 1.5f, 1.0f, false }, { 1000.0f, 0.0f, 1.0f, false },
          0.0f, 2, 2.0f, 30.0f, 0.18f },
    }};
    return p;
}

} // namespace neo
