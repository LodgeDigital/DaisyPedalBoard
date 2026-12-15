#pragma once
#ifndef BOOST_MODULE_H
#define BOOST_MODULE_H

#include "base_effect_module.h"
#include <stdint.h>
#ifdef __cplusplus

/** @file boost_module.h

    A clean volume boost: multiplies the signal by a gain and gently limits the peaks so a
    big boost cannot clip the output hard. Meant to sit after an overdrive for a solo lift.
*/

namespace bkshepherd {

class BoostModule : public BaseEffectModule {
  public:
    enum Param {
        GAIN = 0,
        PARAM_COUNT
    };

    BoostModule();
    ~BoostModule();

    void Init(float sample_rate) override;
    void ProcessMono(float in) override;
    void ProcessStereo(float inL, float inR) override;
    float GetBrightnessForLED(int led_id) const override;

  private:
    float m_gainMin; // linear gain at parameter 0
    float m_gainMax; // linear gain at parameter 1
    float Boost(float x) const;
};
} // namespace bkshepherd
#endif
#endif
