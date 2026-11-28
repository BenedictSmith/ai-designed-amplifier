#pragma once
#include <Arduino.h>
#include <AudioStream.h>
struct AudioInputTDM : AudioStream { AudioInputTDM() : AudioStream(0, nullptr) {} void update() override {} };
struct AudioOutputTDM : AudioStream { AudioOutputTDM() : AudioStream(16, nullptr) {} void update() override {} };
struct AudioConnection { AudioConnection(AudioStream &, int, AudioStream &, int) {} };
inline void AudioMemory(int) {}
inline void AudioNoInterrupts() {}
inline void AudioInterrupts() {}
inline float AudioProcessorUsageMax() { return 1.5f; }
inline volatile uint32_t SPDIF_SIS = 0, SPDIF_SIC = 0, SPDIF_SRCSH = 0;
#define SPDIF_SIS_VALNOGOOD (1u << 0)
#define SPDIF_SIS_SYMERR (1u << 1)
#define SPDIF_SIS_BITERR (1u << 2)
#define SPDIF_SIS_RXFIFOUNOV (1u << 3)
#define SPDIF_SIS_RXFIFORESYN (1u << 4)
#define SPDIF_SIS_LOCKLOSS (1u << 5)
#define SPDIF_SIS_CNEW (1u << 6)
