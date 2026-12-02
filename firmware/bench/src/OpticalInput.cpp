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
#include "OpticalInput.h"
#include <input_spdif3.h>
#include <output_spdif3.h>
#include <biquad.h>
#include <utility/imxrt_hw.h>
struct SpdifClock : AudioOutputSPDIF3 { using AudioOutputSPDIF3::config_spdif3; };
//Parameters
namespace {
	#define SPDIF_RX_BUFFER_LENGTH AUDIO_BLOCK_SAMPLES
	const int32_t bufferLength=8*AUDIO_BLOCK_SAMPLES;
	const uint16_t noSamplerPerIsr=SPDIF_RX_BUFFER_LENGTH/4;
	const float toFloatAudio= (float)(1./pow(2., 23.));
	// The Teensy 4 core does not declare the CMSIS __get_PRIMASK() helper.
	inline uint32_t readPrimask() {
		uint32_t value;
		__asm__ volatile ("mrs %0, primask" : "=r"(value));
		return value;
	}
	struct ScopedIrqMask {
		uint32_t primask;
		ScopedIrqMask() : primask(readPrimask()) { __disable_irq(); }
		~ScopedIrqMask() { if (!(primask & 1u)) __enable_irq(); }
	};
}



volatile uint32_t OpticalInput::microsLast;

DMAMEM __attribute__((aligned(32)))
static int32_t spdif_rx_buffer[SPDIF_RX_BUFFER_LENGTH];
static float bufferR[bufferLength];
static float bufferL[bufferLength];

volatile int32_t OpticalInput::buffer_offset = 0;	// read by resample/ written in spdif input isr -> copied at the beginning of 'resmaple' protected by __disable_irq() in resample
volatile int32_t OpticalInput::resample_offset = 0; // read/written by resample/ read in spdif input isr -> no protection needed?

DMAChannel OpticalInput::dma(false);

OpticalInput::OpticalInput() : AudioStream(0, nullptr), _resampler(100, 20, 80) {
    begin();
}
volatile uint32_t OpticalInput::bursts = 0, OpticalInput::overruns = 0,
                  OpticalInput::shortBlocks = 0, OpticalInput::realignments = 0;
FLASHMEM
void OpticalInput::begin()
{
	
	SpdifClock::config_spdif3();
		
	dma.begin(true); // Allocate the DMA channel first
	const uint32_t noByteMinorLoop=2*4;
	dma.TCD->SOFF = 4;
	dma.TCD->ATTR = DMA_TCD_ATTR_SSIZE(2) | DMA_TCD_ATTR_DSIZE(2);
	dma.TCD->NBYTES_MLNO = DMA_TCD_NBYTES_MLOFFYES_NBYTES(noByteMinorLoop) | DMA_TCD_NBYTES_SMLOE | 
						DMA_TCD_NBYTES_MLOFFYES_MLOFF(-8);
	dma.TCD->SLAST = -8;
	dma.TCD->DOFF = 4;
	dma.TCD->CITER_ELINKNO = sizeof(spdif_rx_buffer) / noByteMinorLoop;
	dma.TCD->DLASTSGA = -sizeof(spdif_rx_buffer);
	dma.TCD->BITER_ELINKNO = sizeof(spdif_rx_buffer) / noByteMinorLoop;
	dma.TCD->CSR = DMA_TCD_CSR_INTHALF | DMA_TCD_CSR_INTMAJOR;	
	dma.TCD->SADDR = (void *)((uint32_t)&SPDIF_SRL);
	dma.TCD->DADDR = spdif_rx_buffer;
	dma.triggerAtHardwareEvent(DMAMUX_SOURCE_SPDIF_RX);

	//SPDIF_SCR |=SPDIF_SCR_DMA_RX_EN;		//DMA Receive Request Enable
	dma.enable();
	dma.attachInterrupt(isr);

	_bufferLPFilter.pCoeffs=coefficients;
	_bufferLPFilter.numStages=1;
	_bufferLPFilter.pState=state;
	getCoefficients(_bufferLPFilter.pCoeffs, BiquadType::LOW_PASS, 0., 5., AUDIO_SAMPLE_RATE_EXACT/AUDIO_BLOCK_SAMPLES, 0.5);
	SPDIF_SCR &=(~SPDIF_SCR_RXFIFO_OFF_ON);	//receive fifo is turned on again
	
	SPDIF_SRCD = 0;
	SPDIF_SCR |= SPDIF_SCR_DMA_RX_EN;
	CORE_PIN15_CONFIG = 3;
	IOMUXC_SPDIF_IN_SELECT_INPUT = 0; // GPIO_AD_B1_03_ALT3
}
bool OpticalInput::isLocked() {
	return (SPDIF_SRPC & SPDIF_SRPC_LOCK) == SPDIF_SRPC_LOCK;
}

void OpticalInput::resample(float* resampledBufferL, float* resampledBufferR, int32_t& block_offset){
	block_offset=0;
	if(!_resampler.initialized() || !isLocked()){
		return;
	}
	int32_t bOffset=buffer_offset;
	int32_t resOffset=resample_offset;
		
	uint16_t inputBufferStop = bOffset >= resOffset ? bOffset-resOffset : bufferLength-resOffset;
	if (inputBufferStop==0){
		return;
	}
	uint16_t processedLength;
	uint16_t outputCount=0;
	uint16_t outputLength=AUDIO_BLOCK_SAMPLES;
	_resampler.resample(&bufferL[resOffset],&bufferR[resOffset], inputBufferStop, processedLength, resampledBufferL, resampledBufferR, outputLength, outputCount);
		
	resOffset=(resOffset+processedLength)%bufferLength;
	block_offset=outputCount;	

	if (bOffset > resOffset && block_offset< AUDIO_BLOCK_SAMPLES){
		inputBufferStop= bOffset-resOffset;
		outputLength=AUDIO_BLOCK_SAMPLES-block_offset;
		_resampler.resample(&bufferL[resOffset],&bufferR[resOffset], inputBufferStop, processedLength, resampledBufferL+block_offset, resampledBufferR+block_offset, outputLength, outputCount);
		resOffset=(resOffset+processedLength)%bufferLength;
		block_offset+=outputCount;
	}
	{
		ScopedIrqMask guard;
		resample_offset=resOffset;
	}
}

void OpticalInput::isr(void)
{
	dma.clearInterrupt();
	microsLast=micros();
	const int32_t *src, *end;
	uint32_t daddr = (uint32_t)(dma.TCD->DADDR);

	if (daddr < (uint32_t)spdif_rx_buffer + sizeof(spdif_rx_buffer) / 2) {
		// DMA is receiving to the first half of the buffer
		// need to remove data from the second half
		src = (int32_t *)&spdif_rx_buffer[SPDIF_RX_BUFFER_LENGTH/2];
		end = (int32_t *)&spdif_rx_buffer[SPDIF_RX_BUFFER_LENGTH];
		//if (OpticalInput::update_responsibility) AudioStream::update_all();
	} else {
		// DMA is receiving to the second half of the buffer
		// need to remove data from the first half
		src = (int32_t *)&spdif_rx_buffer[0];
		end = (int32_t *)&spdif_rx_buffer[SPDIF_RX_BUFFER_LENGTH/2];
	}
	const int used = (buffer_offset - resample_offset + bufferLength) % bufferLength;
	if (bufferLength - used > noSamplerPerIsr) {
		#if IMXRT_CACHE_ENABLED >=1
		arm_dcache_delete((void*)src, sizeof(spdif_rx_buffer) / 2);
		#endif
		float *destR = &(bufferR[buffer_offset]);
		float *destL = &(bufferL[buffer_offset]);
		do {
            const uint16_t l = uint32_t(src[0]) >> 8, r = uint32_t(src[1]) >> 8;
            if ((l == 0xf872 && r == 0x4e1f) || (l == 0x72f8 && r == 0x1f4e))
                ++bursts; // IEC 61937 Pa/Pb in a stereo frame, either byte order			
			int32_t n=(*src) & 0x800000 ? (*src)|0xFF800000  : (*src) & 0xFFFFFF;
			*destL++ = (float)(n)*toFloatAudio;
			++src;

			n=(*src) & 0x800000 ? (*src)|0xFF800000  : (*src) & 0xFFFFFF;
			*destR++ = (float)(n)*toFloatAudio;
			++src;
		} while (src < end);
		buffer_offset=(buffer_offset+SPDIF_RX_BUFFER_LENGTH/4)%bufferLength;
	} else { ++overruns; }

}
double OpticalInput::getNewValidInputFrequ(){
	//page 2129: FrequMeas[23:0]=FreqMeas_CLK / BUS_CLK * 2^10 * GAIN
	if (isLocked()){
		const double freqMeas = AudioInputSPDIF3::sampleRate();
        const bool supported = fabs(freqMeas - 44100) < 440 || fabs(freqMeas - 48000) < 480;
        if (!supported) {
            _lastValidInputFrequ = 0.;
            _resampler.reset();
            return -1.;
        }
        const bool stable = fabs(freqMeas - _lastValidInputFrequ) < 100;
        _lastValidInputFrequ = freqMeas;
        return stable ? freqMeas : -1.;
	}
	return -1.;
}


void OpticalInput::configure(){
	if(!isLocked()){
		_lastValidInputFrequ = 0;
		_resampler.reset();
		return;
	}
		

	const double inputF=getNewValidInputFrequ();	//returns: -1 ... invalid frequency
	if (inputF > 0. && (fabs(inputF - 44100) < 440 || fabs(inputF - 48000) < 480)){
		//we got a valid sample frequency
		const double frequDiff = _inputFrequency > 0 ? inputF / _inputFrequency - 1.0 : 1.0;
		if (abs(frequDiff) > 0.01 || !_resampler.initialized()){
			//the new sample frequency differs from the last one -> configure the _resampler again
			_inputFrequency=inputF;		
			_targetLatencyS=max(0.001,(noSamplerPerIsr*3./2./_inputFrequency));
			_maxLatency=max(2.*_blockDuration, 2*noSamplerPerIsr/_inputFrequency);
			const int32_t targetLatency=round(_targetLatencyS*inputF);
			{
				ScopedIrqMask guard;
				resample_offset =  targetLatency <= buffer_offset ? buffer_offset - targetLatency : bufferLength -(targetLatency-buffer_offset);
			}
			_resampler.configure(inputF, AUDIO_SAMPLE_RATE_EXACT);
				
		}
	}
}

void OpticalInput::monitorResampleBuffer(){
	if(!_resampler.initialized()){
		return;
	}
	bool realigned = false;
	double diff = 0.;
	{
		ScopedIrqMask guard;
		const double dmaOffset=(micros()-microsLast)*1e-6;	//[seconds]
		double bTime = resample_offset <= buffer_offset ? (buffer_offset-resample_offset-_resampler.getXPos())/_lastValidInputFrequ+dmaOffset : (bufferLength-resample_offset +buffer_offset-_resampler.getXPos())/_lastValidInputFrequ+dmaOffset;	//[seconds]

		diff = bTime- (_blockDuration+ _targetLatencyS);	//seconds

		biquad_cascade_df2T<double, arm_biquad_cascade_df2T_instance_f32, float>(&_bufferLPFilter, &diff, &diff, 1);

		bool settled=_resampler.addToSampleDiff(diff);

		if (bTime > _maxLatency || bTime-dmaOffset<= _blockDuration || settled) {
			realigned = true;
			++realignments;
			double distance=(_blockDuration+_targetLatencyS-dmaOffset)*_lastValidInputFrequ+_resampler.getXPos();
			diff=0.;
			if (distance > bufferLength-noSamplerPerIsr){
				diff=bufferLength-noSamplerPerIsr-distance;
				distance=bufferLength-noSamplerPerIsr;
			}
			if (distance < 0.){
				distance=0.;
				diff=- (_blockDuration+ _targetLatencyS);
			}
			double resample_offsetF=buffer_offset-distance;
			resample_offset=(int32_t)floor(resample_offsetF);
			_resampler.addToPos(resample_offsetF-resample_offset);
			while (resample_offset<0){
				resample_offset+=bufferLength;
			}
		}
	}
	if (realigned) {
		preload(&_bufferLPFilter, (float)diff);
		_resampler.fixStep();
	}
}

void OpticalInput::update(void)
{
	configure();
	monitorResampleBuffer();	//important first call 'monitorResampleBuffer' then 'resample'
	audio_block_t *lanes[4] = {};
    for (auto &b : lanes) {
        b = allocate();
        if (!b) {
            ++shortBlocks;
            for (auto *allocated : lanes) if (allocated) release(allocated);
            return;
        }
    }
    float samples[2][AUDIO_BLOCK_SAMPLES] = {};
    int32_t count;
    resample(samples[0], samples[1], count);
    if (count != AUDIO_BLOCK_SAMPLES && isLocked()) ++shortBlocks;
    for (unsigned ch = 0; ch < 2; ++ch) {
        for (unsigned i = 0; i < AUDIO_BLOCK_SAMPLES; ++i) {
            const float sample = fmaxf(-1.0f, fminf(8388607.0f / 8388608.0f, samples[ch][i]));
            uint32_t word = uint32_t(lrintf(sample * 8388608.0f));
            lanes[2*ch]->data[i] = word >> 8;
            lanes[2*ch+1]->data[i] = word << 8;
        }
    }
    for (unsigned i = 0; i < 4; ++i) { transmit(lanes[i], i); release(lanes[i]); }
}
double OpticalInput::getInputFrequency() const{
	double f;
	{
		ScopedIrqMask guard;
		f=_lastValidInputFrequ;
	}
	return isLocked() ? f : 0.;
}
