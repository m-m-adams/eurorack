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
// Measures the period of a clock patched into the SEED input, so that it can
// be used as the base delay time of the granular mode.
//
// A period is only considered valid once two consecutive intervals agree (that
// is to say, after three pulses). A single irregular pulse does not throw away
// the current period, and a stopped clock keeps its last period - just like
// the delay mode. Removing the cable, or sending pulses faster than the
// minimum interval (audio rate), invalidates the period.

#ifndef BEADS_DSP_CLOCK_PERIOD_TRACKER_H_
#define BEADS_DSP_CLOCK_PERIOD_TRACKER_H_

#include "stmlib/stmlib.h"
#include "stmlib/dsp/dsp.h"
#include "stmlib/utils/gate_flags.h"

#include <algorithm>
#include <cmath>

namespace beads {

class ClockPeriodTracker {
 public:
  ClockPeriodTracker() { }
  ~ClockPeriodTracker() { }

  void Init(float sample_rate) {
    // Faster than 20 Hz, the input is a grain clock at audio rate, not a
    // tempo.
    min_interval_ = int(sample_rate * 0.05f);
    max_interval_ = int(sample_rate * 4.0f);
    acceptable_jitter_ = sample_rate * 0.002f;
    Reset();
  }

  void Reset() {
    elapsed_ = 0;
    last_interval_ = 0.0f;
    period_ = 0.0f;
    valid_ = false;
  }

  void Process(const stmlib::GateFlags* flags, size_t size) {
    if (!flags) {
      Reset();
      return;
    }

    while (size--) {
      if (elapsed_ <= max_interval_) {
        ++elapsed_;
      }
      if (*flags++ & stmlib::GATE_FLAG_RISING) {
        OnPulse();
        elapsed_ = 0;
      }
    }
  }

  inline bool valid() const { return valid_; }

  // In samples, at the rate passed to Init().
  inline float period() const { return period_; }

 private:
  inline float tolerance(float interval) const {
    return std::max(acceptable_jitter_, 0.03f * interval);
  }

  void OnPulse() {
    if (elapsed_ < min_interval_) {
      valid_ = false;
      last_interval_ = 0.0f;
      return;
    }

    if (elapsed_ > max_interval_) {
      // The clock stopped and restarted. Wait for the next pulse.
      last_interval_ = 0.0f;
      return;
    }

    const float interval = float(elapsed_);
    if (last_interval_ != 0.0f &&
        fabsf(interval - last_interval_) <= tolerance(interval)) {
      if (!valid_ || fabsf(interval - period_) > tolerance(interval)) {
        // New tempo, confirmed by two consecutive intervals.
        period_ = 0.5f * (interval + last_interval_);
      } else {
        // Same tempo: smooth out the jitter.
        ONE_POLE(period_, interval, 0.1f);
      }
      valid_ = true;
    }
    last_interval_ = interval;
  }

  int elapsed_;
  int min_interval_;
  int max_interval_;
  float acceptable_jitter_;

  float last_interval_;
  float period_;
  bool valid_;

  DISALLOW_COPY_AND_ASSIGN(ClockPeriodTracker);
};

}  // namespace beads

#endif  // BEADS_DSP_CLOCK_PERIOD_TRACKER_H_
