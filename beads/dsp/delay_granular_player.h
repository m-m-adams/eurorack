// Copyright 2017 Emilie Gillet.
//
// Author: Emilie Gillet (emilie.o.gillet@gmail.com)
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
// 
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
// 
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
// THE SOFTWARE.
// 
// See http://creativecommons.org/licenses/MIT/ for more information.
//
// -----------------------------------------------------------------------------
//
// Granular player.

#ifndef BEADS_DSP_DELAY_GRANULAR_PLAYER_H_
#define BEADS_DSP_DELAY_GRANULAR_PLAYER_H_

#include "stmlib/stmlib.h"
#include "stmlib/dsp/hysteresis_quantizer.h"

#include <algorithm>

#include "beads/dsp/delay_grain.h"
#include "beads/dsp/granular_player.h"

namespace beads {

// Grain start positions, as multiples of the SEED clock period, selected by
// the TIME knob (+ CV and randomization) when the clock sync is active.
const int kNumClockRatios = 14;
const float kClockRatios[kNumClockRatios] = {
  1.0f / 16.0f,
  1.0f / 8.0f,
  1.0f / 6.0f,
  1.0f / 4.0f,
  1.0f / 3.0f,
  3.0f / 8.0f,
  1.0f / 2.0f,
  2.0f / 3.0f,
  3.0f / 4.0f,
  1.0f,
  3.0f / 2.0f,
  2.0f,
  3.0f,
  4.0f,
};

class DelayGranularPlayer : public GranularPlayer<DelayGrain, 32> {
 public:
  DelayGranularPlayer() { }
  ~DelayGranularPlayer() { }

  inline void Init(float sample_rate) {
    GranularPlayer<DelayGrain, 32>::Init(sample_rate);
    clock_ratio_quantizer_.Init(kNumClockRatios, 0.15f, false);
  }

  // Maps TIME to a delay (in samples) synchronized with the clock period.
  //
  // The TIME knob alone selects a division or multiple of the clock period.
  // Ratios that do not fit in the buffer fall back to the longest one that
  // does. TIME CV and randomization are applied after this quantization: at
  // full scale, they move the grain start by +/- one division (for example,
  // +/- 1/16th of the clock period when the knob selects 1/16th).
  inline float ClockSyncedDelay(
      const RandomizedParameter& time,
      float period,
      float max_delay) {
    int index = clock_ratio_quantizer_.Process(time.base);
    while (index > 0 && kClockRatios[index] * period > max_delay) {
      --index;
    }
    const float division = kClockRatios[index] * period;
    
    float offset = time.value(NULL, 0, 1.0f, false) - time.base;
    CONSTRAIN(offset, -1.0f, 1.0f);
    
    float delay = division * (1.0f + offset);
    CONSTRAIN(delay, 0.0f, max_delay);
    return delay;
  }

  template<typename DelayLineType>
  inline void Render(
      const DelayLineType* delay_line,
      const TriggerGenerator::Output& trigger,
      const Parameters& p,
      FloatFrame* out) {
    if (trigger.trigger) {
      const float duration = p.size.value();
      const bool reverse = duration < 0.3333333f;

      float amplitude, pan;
      ComputeGrainAmplitudeAndPan(trigger, p, &amplitude, &pan);
      
      const int safety = DelayGrain::head_crossing_safety_zone + 1;
      const int max_delay = delay_line->duration() - 2 * safety;
      const float delay = p.clock_period > 0.0f
          ? ClockSyncedDelay(p.time, p.clock_period, float(max_delay))
          : p.time.value() * float(max_delay);

      new_grain()->Start(
          delay_line,
          delay + float(safety),
          (reverse ? -1.0f : 1.0f) * p.pitch.pitch_value(),
          ComputeGrainDuration(duration),
          p.shape.value(),
          amplitude, pan,
          trigger.fractional_sample);
      SortGrainList(p.monophonic_mode);
    }

    for (int i = 0; i < NUM_GRAINS; ++i) {
      grain_[i].Render<HEAD_CROSSING_POLICY_STOP, true>(delay_line, out);
    }

    Tick();  // Required to estimate the timing between grains.
  }

 private:
  stmlib::HysteresisQuantizer2 clock_ratio_quantizer_;

  DISALLOW_COPY_AND_ASSIGN(DelayGranularPlayer);
};

}  // namespace beads

#endif  // BEADS_DSP_DELAY_GRANULAR_PLAYER_H_
