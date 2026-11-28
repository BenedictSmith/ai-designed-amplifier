/* Audio Library for Teensy 3.X
 * Copyright (c) 2019, Paul Stoffregen, paul@pjrc.com
 *
 * Development of this audio library was funded by PJRC.COM, LLC by sales of
 * Teensy and Audio Adaptor boards.  Please support PJRC's efforts to develop
 * open source software by purchasing Teensy or other PJRC products.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice, development funding notice, and this permission
 * notice shall be included in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */
/*
 by Alexander Walch
 */
// Bench adaptation: preserve 24-bit samples and flag non-PCM bursts before rate conversion.
#pragma once
#include <Arduino.h>
#include <AudioStream.h>
#include <DMAChannel.h>
#include <Resampler.h>
#include <arm_math.h>

class OpticalInput : public AudioStream {
public:
    OpticalInput();
    void update() override;
    static bool isLocked();
    double getInputFrequency() const;
    static volatile uint32_t bursts, overruns, shortBlocks, realignments;
private:
    static void isr();
    static DMAChannel dma;
    static volatile int32_t buffer_offset, resample_offset;
    static volatile uint32_t microsLast;
    void begin();
    void configure();
    void monitorResampleBuffer();
    double getNewValidInputFrequ();
    void resample(float *left, float *right, int32_t &count);
    Resampler _resampler;
    float coefficients[5] = {}, state[2] = {};
    arm_biquad_cascade_df2T_instance_f32 _bufferLPFilter;
    volatile double _lastValidInputFrequ = 0;
    double _inputFrequency = 0, _targetLatencyS = 0;
    static constexpr double _blockDuration = AUDIO_BLOCK_SAMPLES / AUDIO_SAMPLE_RATE_EXACT;
    double _maxLatency = 2 * _blockDuration;
};
