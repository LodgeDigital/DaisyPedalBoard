#include "wah_module.h"
#include <array>
#include <math.h>

using namespace bkshepherd;

static const char *s_modeNames[2] = {"PEDAL", "AUTO"};

static const auto s_metaData = [] {
    std::array<ParameterMetaData, WahModule::PARAM_COUNT> params{};

    params[WahModule::POSITION] = {
        // Heel to toe
        name : "Position",
        valueType : ParameterValueType::Float,
        defaultValue : {.float_value = 0.5f},
        knobMapping : 0,
        midiCCMapping : -1
    };

    params[WahModule::Q] = {
        // How sharp the peak is: gentle to vocal
        name : "Q",
        valueType : ParameterValueType::Float,
        defaultValue : {.float_value = 0.5f},
        knobMapping : 1,
        midiCCMapping : -1
    };

    params[WahModule::RANGE] = {
        // Moves the whole sweep lower (dark) or higher (bright)
        name : "Range",
        valueType : ParameterValueType::Float,
        defaultValue : {.float_value = 0.5f},
        knobMapping : 2,
        midiCCMapping : -1
    };

    params[WahModule::MODE] = {
        // Foot (or the Position knob), or by itself with the playing
        name : "Mode",
        valueType : ParameterValueType::Binned,
        valueBinCount : 2,
        valueBinNames : s_modeNames,
        defaultValue : {.uint_value = 0},
        knobMapping : 3,
        midiCCMapping : -1
    };

    params[WahModule::SENSITIVITY] = {
        // Auto: how far a hard-hit string opens it
        name : "Auto Sens",
        valueType : ParameterValueType::Float,
        defaultValue : {.float_value = 0.5f},
        knobMapping : -1,
        midiCCMapping : -1
    };

    params[WahModule::LEVEL] = {
        // Half way is about as loud as without it
        name : "Level",
        valueType : ParameterValueType::Float,
        defaultValue : {.float_value = 0.5f},
        knobMapping : -1,
        midiCCMapping : -1
    };

    params[WahModule::FOOT_SWITCH] = {
        // Rocking the foot pedal switches it on, resting at the heel switches it off
        name : "Foot On/Off",
        valueType : ParameterValueType::Bool,
        defaultValue : {.uint_value = 1},
        knobMapping : -1,
        midiCCMapping : -1
    };

    return params;
}();

static inline float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

WahModule::WahModule() : BaseEffectModule() {
    m_name = "Wah";
    m_paramMetaData = s_metaData.data();
    this->InitParams(static_cast<int>(s_metaData.size()));
}

WahModule::~WahModule() {
    // No Code Needed
}

void WahModule::Init(float sample_rate) {
    BaseEffectModule::Init(sample_rate);
    const float steps = sample_rate / kStep; // retunes a second
    m_attack = 1.0f - expf(-1.0f / (0.008f * sample_rate));
    m_release = 1.0f - expf(-1.0f / (0.180f * sample_rate));
    m_glide = 1.0f - expf(-1.0f / (0.012f * steps)); // quick enough for a foot, no zipper noise
    for (int i = 0; i < PARAM_COUNT; i++) {
        ParameterChanged(i);
    }
    m_position = m_target;
    Retune();
}

void WahModule::ParameterChanged(int parameter_id) {
    switch (parameter_id) {
    case POSITION:
        m_target = Clamp01(GetParameterAsFloat(POSITION));
        break;
    case Q:
        m_k = 1.0f / (2.0f + 8.0f * GetParameterAsFloat(Q)); // Q 2 to 10
        break;
    case RANGE:
        // Half way: 350 Hz heel down to 2200 Hz toe down, about what the classic ones cover.
        m_low = 350.0f * powf(2.0f, (GetParameterAsFloat(RANGE) - 0.5f) * 1.4f);
        break;
    default:
        break;
    }
}

bool WahModule::FootSwitches() const { return GetParameterAsBool(FOOT_SWITCH) && GetParameterAsBinnedValue(MODE) == 1; }

void WahModule::SetFoot(float position) { m_target = Clamp01(position); }

void WahModule::Retune() {
    float wanted = m_target;
    if (GetParameterAsBinnedValue(MODE) == 2) {
        // Auto: opens from where the pedal is. The square root makes soft playing move it too.
        wanted = Clamp01(wanted * 0.5f + sqrtf(m_envelope) * GetParameterAsFloat(SENSITIVITY) * 3.0f);
    }
    m_position += m_glide * (wanted - m_position);
    m_frequency = m_low * powf(m_ratio, m_position);
    const float g = tanf(3.14159265f * m_frequency / GetSampleRate());
    m_a1 = 1.0f / (1.0f + g * (g + m_k));
    m_a2 = g * m_a1;
    m_a3 = g * m_a2;
    // A sharper peak lets less through, and so does one higher up, where a guitar has less: made up for here.
    const float level = GetParameterAsFloat(LEVEL) * 2.0f;
    m_gain = level * level * 4.0f * sqrtf(0.17f / m_k) * (0.8f + 0.7f * m_position);
}

void WahModule::ProcessMono(float in) {
    const float loud = fabsf(in);
    m_envelope += (loud > m_envelope ? m_attack : m_release) * (loud - m_envelope);
    if (--m_untilRetune <= 0) {
        m_untilRetune = kStep;
        Retune();
    }
    const float v3 = in - m_ic2;
    const float band = m_a1 * m_ic1 + m_a2 * v3;
    const float low = m_ic2 + m_a2 * m_ic1 + m_a3 * v3;
    m_ic1 = 2.0f * band - m_ic1;
    m_ic2 = 2.0f * low - m_ic2;
    // The peak, with a little of what's below it so the low strings keep some body.
    float out = (m_k * band + 0.10f * low) * m_gain;
    // Rounded off above about 0.7, so a peak landing on a loud note can't clip harshly.
    const float a = fabsf(out);
    if (a > 0.7f) {
        const float over = a - 0.7f;
        out = copysignf(0.7f + over / (1.0f + over / 0.28f), out);
    }
    m_audioLeft = m_audioRight = out;
}

void WahModule::ProcessStereo(float inL, float inR) { ProcessMono(0.5f * (inL + inR)); }
