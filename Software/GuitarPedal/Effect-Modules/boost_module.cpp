#include "boost_module.h"
#include <array>
#include <math.h>

using namespace bkshepherd;

static const auto s_metaData = [] {
    std::array<ParameterMetaData, BoostModule::PARAM_COUNT> params{};

    // Default 0.5 is "medium": about +11 dB with the gain range below.
    params[BoostModule::GAIN] = {
        name : "Gain",
        valueType : ParameterValueType::Float,
        valueBinCount : 0,
        defaultValue : {.float_value = 0.5f},
        knobMapping : 0,
        midiCCMapping : 22
    };

    return params;
}();

BoostModule::BoostModule() : BaseEffectModule(), m_gainMin(1.0f), m_gainMax(6.0f) {
    m_name = "Boost";
    m_paramMetaData = s_metaData.data();
    this->InitParams(static_cast<int>(s_metaData.size()));
}

BoostModule::~BoostModule() {
    // No Code Needed
}

void BoostModule::Init(float sample_rate) {
    BaseEffectModule::Init(sample_rate);
}

// Gain, then tanh as a soft limiter: nearly linear for small signals, rounds off peaks near full scale.
float BoostModule::Boost(float x) const {
    const float gain = m_gainMin + (GetParameterAsFloat(GAIN) * (m_gainMax - m_gainMin));
    return tanhf(x * gain);
}

void BoostModule::ProcessMono(float in) {
    BaseEffectModule::ProcessMono(in);
    m_audioLeft = Boost(m_audioLeft);
    m_audioRight = m_audioLeft;
}

void BoostModule::ProcessStereo(float inL, float inR) {
    ProcessMono(inL);
    BaseEffectModule::ProcessStereo(m_audioLeft, inR);
    m_audioRight = Boost(m_audioRight);
}

float BoostModule::GetBrightnessForLED(int led_id) const {
    return BaseEffectModule::GetBrightnessForLED(led_id);
}
