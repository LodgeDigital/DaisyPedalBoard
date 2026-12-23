#pragma once
#ifndef WAH_MODULE_H
#define WAH_MODULE_H

#include "base_effect_module.h"
#include <stdint.h>

#ifdef __cplusplus

/** @file wah_module.h */

namespace bkshepherd {

/** A wah: a narrow peak that sweeps up and down the guitar's range. It follows the Position knob, which a foot
    (expression) pedal can take over, or in Auto mode opens by itself with how hard the strings are hit. Own
    code; the filter is the standard "zero delay" state variable filter, which stays steady while it is swept. */
class WahModule : public BaseEffectModule {
  public:
    enum Param { POSITION = 0, Q, RANGE, MODE, SENSITIVITY, LEVEL, FOOT_SWITCH, PARAM_COUNT };

    WahModule();
    ~WahModule();

    void Init(float sample_rate) override;
    void ParameterChanged(int parameter_id) override;
    void ProcessMono(float in) override;
    void ProcessStereo(float inL, float inR) override;

    /** Where the foot pedal is, 0 (heel) to 1 (toe). Audio callback only. It wins until the Position knob is next
        changed. The knob itself is not touched, so nothing has to be redrawn while the foot is moving. */
    void SetFoot(float position);

    /** Whether rocking the foot pedal should switch it on, and resting it at the heel switch it off. */
    bool FootSwitches() const;

    /** The peak's frequency now, in Hz. */
    float Frequency() const { return m_frequency; }

  private:
    static constexpr int kStep = 16; // the filter is retuned every this many samples
    void Retune();

    float m_target = 0.5f, m_position = 0.5f; // position asked for, and where the sweep is
    float m_envelope = 0.0f;                  // how loud the guitar is
    float m_attack = 0.0f, m_release = 0.0f, m_glide = 0.0f;
    float m_low = 350.0f, m_ratio = 6.3f;
    float m_k = 0.2f, m_a1 = 0.0f, m_a2 = 0.0f, m_a3 = 0.0f, m_gain = 1.0f;
    float m_ic1 = 0.0f, m_ic2 = 0.0f;
    float m_frequency = 0.0f;
    int m_untilRetune = 0;
};

} // namespace bkshepherd
#endif
#endif
