#pragma once
#ifndef METAL_MODULE_H
#define METAL_MODULE_H

#include "base_effect_module.h"
#include <stdint.h>
#ifdef __cplusplus

/** @file metal_module.h

    A one-slot "metal" distortion in the spirit of a Boss Metal Zone. It is a test module for the bench pedal,
    tuned by ear rather than modelled on a circuit.

    Signal path (mono; the right output copies the left):
      noise gate -> tighten (high-pass) -> three clipping stages with filtering between them
      -> three-band tone: low shelf, swept mid cut, high shelf -> level -> soft limit.

    Parameters (all 0..1):
      Gain      how hard the three stages are driven
      Level     output volume
      Low       low shelf at about 110 Hz, -15 to +15 dB (centre = flat, like the Boss)
      Mid       mid band at the Mid Freq, -15 to +15 dB (centre = flat, turn down to scoop)
      Mid Freq  centre of the mid band, 200 Hz to 5 kHz
      High      high shelf at about 3.2 kHz, -15 to +15 dB (kept below the Boss 10 kHz: the fizz filter at 7 kHz would hide it)
      Gate      noise gate threshold, 0 = gate off
*/

namespace bkshepherd {

class MetalModule : public BaseEffectModule {
  public:
    enum Param {
        GAIN = 0,
        LEVEL,
        LOW,
        MID,
        MID_FREQ,
        HIGH,
        GATE,
        PARAM_COUNT
    };

    MetalModule();
    ~MetalModule();

    void Init(float sample_rate) override;
    void ParameterChanged(int parameter_id) override;
    void ProcessMono(float in) override;
    void ProcessStereo(float inL, float inR) override;
    float GetBrightnessForLED(int led_id) const override;

  private:
    struct Biquad {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
        float z1 = 0.0f, z2 = 0.0f;
        float Process(float x) {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
        void Set(float nb0, float nb1, float nb2, float na0, float na1, float na2) {
            b0 = nb0 / na0;
            b1 = nb1 / na0;
            b2 = nb2 / na0;
            a1 = na1 / na0;
            a2 = na2 / na0;
        }
    };

    struct OnePole {
        float a = 0.1f;
        float lp = 0.0f;
        void SetCutoff(float hz, float sampleRate);
        float Low(float x) {
            lp += a * (x - lp);
            return lp;
        }
        float High(float x) { return x - Low(x); }
    };

    float Run(float x);
    void UpdateTone();
    void UpdateGain();
    void UpdateGate();

    // Filters
    OnePole m_tighten;  // input high-pass
    OnePole m_couple;   // high-pass between stages 1 and 2
    OnePole m_fizz1;    // low-pass after stage 1
    OnePole m_fizz2;    // low-pass after stage 2
    Biquad m_low;
    Biquad m_mid;
    Biquad m_high;

    // Gain stages
    float m_g1;
    float m_g2;
    float m_g3;
    float m_outGain;

    // Gate
    float m_env;
    float m_gateGain;
    float m_gateThreshold;
    bool m_gateOn;
};
} // namespace bkshepherd
#endif
#endif
