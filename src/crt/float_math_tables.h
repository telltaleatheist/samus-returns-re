// The tables of the C library's float functions. Written by tools/math_tables.py, which works them out from what each
// comment says. Addresses are code.bin's, USA version 0.
#pragma once
#include <cstdint>

namespace msr::crt {

// 0x006CB5B0: 2^(i/4), cut to 12 bits
inline constexpr float kExpShort[4] = {
    0x1p0f, 0x1.306p0f, 0x1.6ap0f, 0x1.ae8p0f,
};

// 0x006CB5C0: what that leaves
inline constexpr float kExpRest[4] = {
    0.0f, 0x1.fc1464p-13f, 0x1.3cccfep-13f, 0x1.3f32b6p-13f,
};

// 0x006CB5D0: 2^(i/4)
inline constexpr float kExp[4] = {
    0x1p0f, 0x1.306fep0f, 0x1.6a09e6p0f, 0x1.ae89fap0f,
};

// 0x006CB6E0: 2^(i/16), cut to 12 bits
inline constexpr float kPowExpShort[16] = {
    0x1p0f, 0x1.0b4p0f, 0x1.172p0f, 0x1.238p0f,
    0x1.306p0f, 0x1.3dep0f, 0x1.4bep0f, 0x1.5aap0f,
    0x1.6ap0f, 0x1.7ap0f, 0x1.8acp0f, 0x1.9c4p0f,
    0x1.ae8p0f, 0x1.c18p0f, 0x1.d58p0f, 0x1.ea4p0f,
};

// 0x006CB720: what that leaves
inline constexpr float kPowExpRest[16] = {
    0.0f, 0x1.586cfap-12f, 0x1.7078fap-13f, 0x1.e9b9d6p-14f,
    0x1.fc1464p-13f, 0x1.4c9824p-13f, 0x1.dad536p-12f, 0x1.07dd48p-12f,
    0x1.3cccfep-13f, 0x1.1473ecp-12f, 0x1.ca8456p-13f, 0x1.230548p-13f,
    0x1.3f32b6p-13f, 0x1.9bdd86p-12f, 0x1.8dcfbap-16f, 0x1.5f454ap-13f,
};

// 0x006CB760: 2^(i/16)
inline constexpr float kPowExp[16] = {
    0x1p0f, 0x1.0b5586p0f, 0x1.172b84p0f, 0x1.2387a6p0f,
    0x1.306fep0f, 0x1.3dea64p0f, 0x1.4bfdaep0f, 0x1.5ab07ep0f,
    0x1.6a09e6p0f, 0x1.7a1148p0f, 0x1.8ace54p0f, 0x1.9c4918p0f,
    0x1.ae89fap0f, 0x1.c199bep0f, 0x1.d5818ep0f, 0x1.ea4afap0f,
};

// 0x006CB620: log(1 + i/8), cut to 12 bits
inline constexpr float kLogShort[8] = {
    0.0f, 0x1.e26p-4f, 0x1.c8ep-3f, 0x1.46p-2f,
    0x1.9f2p-2f, 0x1.f12p-2f, 0x1.1e8p-1f, 0x1.41cp-1f,
};

// 0x006CB640: what that leaves
inline constexpr float kLogRest[8] = {
    0.0f, 0x1.076e2ap-16f, 0x1.f7c79ap-15f, 0x1.8bc21cp-14f,
    0x1.23eccp-14f, 0x1.1ebf5ep-15f, 0x1.7d79c2p-15f, 0x1.8fe846p-13f,
};

// 0x006CB5E0: log10(1 + i/8), cut to 12 bits
inline constexpr float kLog10Short[8] = {
    0.0f, 0x1.a3p-5f, 0x1.8cep-4f, 0x1.1b2p-3f,
    0x1.68ap-3f, 0x1.afcp-3f, 0x1.f1ap-3f, 0x1.178p-2f,
};

// 0x006CB600: what that leaves
inline constexpr float kLog10Rest[8] = {
    0.0f, 0x1.53ac14p-18f, 0x1.183886p-16f, 0x1.e71ecap-15f,
    0x1.445b06p-18f, 0x1.3e3a24p-15f, 0x1.deeb66p-15f, 0x1.b4a7a4p-15f,
};

// 0x006CB660: 16 log2(1 + i/16), to the nearest 1/256
inline constexpr float kPowLogShort[16] = {
    0.0f, 0x1.66p0f, 0x1.5cp1f, 0x1.fcp1f,
    0x1.49cp2f, 0x1.91cp2f, 0x1.d68p2f, 0x1.0c2p3f,
    0x1.2b8p3f, 0x1.49ap3f, 0x1.66ap3f, 0x1.828p3f,
    0x1.9d6p3f, 0x1.b74p3f, 0x1.d06p3f, 0x1.e88p3f,
};

// 0x006CB664: what that leaves
inline constexpr float kPowLogRest[16] = {
    0.0f, 0x1.fb7d64p-11f, 0x1.a39fbep-15f, -0x1.f4a37ep-10f,
    -0x1.87b432p-10f, -0x1.15db84p-12f, -0x1.583f9ap-11f, -0x1.f5fe54p-10f,
    0x1.a39fbep-16f, 0x1.e12f34p-11f, 0x1.1c8f12p-18f, 0x1.3ab7cep-14f,
    -0x1.30158p-12f, 0x1.291eaap-10f, -0x1.8125b4p-10f, 0x1.8d66c4p-10f,
};

// 0x006CB9C8: 2/pi in binary, after 32 zeros
inline constexpr uint32_t kTwoOverPi[8] = {
    0x00000000, 0xA2F9836E, 0x4E441529, 0xFC2757D1,
    0xF534DDC0, 0xDB629599, 0x3C439041, 0xFE5163AB,
};

}  // namespace msr::crt
