#pragma once
#include <cstdint>
#include <vector>
#define AUDIO_BLOCK_SAMPLES 128
struct audio_block_t { int16_t data[AUDIO_BLOCK_SAMPLES]; };
struct AudioStream {
    AudioStream(int n, audio_block_t **) : hostInputs(n, nullptr), hostOutputs(16, nullptr) {}
    virtual ~AudioStream() = default;
    virtual void update() = 0;
    std::vector<audio_block_t *> hostInputs, hostOutputs;
    audio_block_t *receiveReadOnly(unsigned i) { audio_block_t *b = hostInputs[i]; hostInputs[i] = nullptr; return b; }
    static inline int allocated = 0;
    static audio_block_t *allocate() { ++allocated; return new audio_block_t{}; }
    static void release(audio_block_t *b) { --allocated; (void)b; /* blocks owned by the test */ }
    void transmit(audio_block_t *b, unsigned i) { if (!hostOutputs[i]) hostOutputs[i] = new audio_block_t; *hostOutputs[i] = *b; }
};
