#include "metal_module.h"
#include <array>
#include <math.h>

using namespace bkshepherd;

static const float kPi = 3.14159265358979f;

// Cheap tanh look-alike: exact at 0 and +/-3 (where it reaches +/-1), smooth in between, flat beyond.
static inline float FastTanh(float x) {
    if (x > 3.0f) {
        return 1.0f;
    }
    if (x < -3.0f) {
        return -1.0f;
    }
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

static const auto s_metaData = [] {
    std::array<ParameterMetaData, MetalModule::PARAM_COUNT> params{};

    params[MetalModule::GAIN] = {
        name : "Gain",
        valueType : ParameterValueType::Float,
        valueBinCount : 0,
        defaultValue : {.float_value = 0.7f},
        knobMapping : 0,
        midiCCMapping : 23
    };
    params[MetalModule::LEVEL] = {
        name : "Level",
        valueType : ParameterValueType::Float,
        valueBinCount : 0,
        defaultValue : {.float_value = 0.5f},
        knobMapping : 1,
        midiCCMapping : 24
    };
    params[MetalModule::LOW] = {
        name : "Low",
        valueType : ParameterValueType::Float,
        valueBinCount : 0,
        defaultValue : {.float_value = 0.66f},
        knobMapping : 2,
        midiCCMapping : 25
    };
    params[MetalModule::MID] = {
        name : "Mid",
        valueType : ParameterValueType::Float,
        valueBinCount : 0,
        defaultValue : {.float_value = 0.1f},
        knobMapping : 3,
        midiCCMapping : 26
    };
    params[MetalModule::MID_FREQ] = {
        name : "Mid Freq",
        valueType : ParameterValueType::Float,
        valueBinCount : 0,
        defaultValue : {.float_value = 0.3565f},
        knobMapping : 4,
        midiCCMapping : 27
    };
    params[MetalModule::HIGH] = {
        name : "High",
        valueType : ParameterValueType::Float,
        valueBinCount : 0,
        defaultValue : {.float_value = 0.66f},
        knobMapping : 5,
        midiCCMapping : 28
    };
    params[MetalModule::GATE] = {
        name : "Gate",
        valueType : ParameterValueType::Float,
        valueBinCount : 0,
        defaultValue : {.float_value = 0.3f},
        knobMapping : 6,
        midiCCMapping : 29
    };

    return params;
}();

void MetalModule::OnePole::SetCutoff(float hz, float sampleRate) { a = 1.0f - expf(-2.0f * kPi * hz / sampleRate); }

MetalModule::MetalModule()
    : BaseEffectModule(), m_g1(20.0f), m_g2(6.0f), m_g3(3.0f), m_outGain(0.4f), m_env(0.0f), m_gateGain(1.0f), m_gateThreshold(0.0f),
      m_gateOn(false) {
    m_name = "Metal";
    m_paramMetaData = s_metaData.data();
    this->InitParams(static_cast<int>(s_metaData.size()));
}

MetalModule::~MetalModule() {
    // No Code Needed
}

void MetalModule::Init(float sample_rate) {
    BaseEffectModule::Init(sample_rate);

    m_tighten.SetCutoff(110.0f, sample_rate);
    m_couple.SetCutoff(250.0f, sample_rate);
    m_fizz1.SetCutoff(5000.0f, sample_rate);
    m_fizz2.SetCutoff(7000.0f, sample_rate);

    UpdateGain();
    UpdateTone();
    UpdateGate();
}

void MetalModule::ParameterChanged(int parameter_id) {
    switch (parameter_id) {
    case GAIN:
    case LEVEL:
        UpdateGain();
        break;
    case LOW:
    case MID:
    case MID_FREQ:
    case HIGH:
        UpdateTone();
        break;
    case GATE:
        UpdateGate();
        break;
    default:
        break;
    }
}

void MetalModule::UpdateGain() {
    // First stage 5x to 80x as Gain goes 0 to 1. The later stages are fixed.
    m_g1 = 5.0f * powf(16.0f, GetParameterAsFloat(GAIN));
    m_g2 = 6.0f;
    m_g3 = 3.0f;
    m_outGain = 0.8f * GetParameterAsFloat(LEVEL);
}

void MetalModule::UpdateGate() {
    const float gate = GetParameterAsFloat(GATE);
    m_gateOn = gate > 0.01f;
    m_gateThreshold = 0.0003f + gate * 0.01f;
}

void MetalModule::UpdateTone() {
    const float fs = GetSampleRate();

    const float lowDb = -15.0f + 30.0f * GetParameterAsFloat(LOW);
    const float midDb = -15.0f + 30.0f * GetParameterAsFloat(MID);
    const float highDb = -15.0f + 30.0f * GetParameterAsFloat(HIGH);
    const float midHz = 200.0f * powf(25.0f, GetParameterAsFloat(MID_FREQ));

    // Low shelf at 110 Hz (RBJ cookbook, slope 1)
    {
        const float A = powf(10.0f, lowDb / 40.0f);
        const float w0 = 2.0f * kPi * 110.0f / fs;
        const float cw = cosf(w0);
        const float alpha = sinf(w0) * 0.5f * sqrtf(2.0f);
        const float sA = 2.0f * sqrtf(A) * alpha;
        m_low.Set(A * ((A + 1.0f) - (A - 1.0f) * cw + sA), 2.0f * A * ((A - 1.0f) - (A + 1.0f) * cw), A * ((A + 1.0f) - (A - 1.0f) * cw - sA),
                  (A + 1.0f) + (A - 1.0f) * cw + sA, -2.0f * ((A - 1.0f) + (A + 1.0f) * cw), (A + 1.0f) + (A - 1.0f) * cw - sA);
    }

    // Mid peak/cut, Q 0.7
    {
        const float A = powf(10.0f, midDb / 40.0f);
        const float w0 = 2.0f * kPi * midHz / fs;
        const float cw = cosf(w0);
        const float alpha = sinf(w0) / (2.0f * 0.7f);
        m_mid.Set(1.0f + alpha * A, -2.0f * cw, 1.0f - alpha * A, 1.0f + alpha / A, -2.0f * cw, 1.0f - alpha / A);
    }

    // High shelf at 3.2 kHz (RBJ cookbook, slope 1)
    {
        const float A = powf(10.0f, highDb / 40.0f);
        const float w0 = 2.0f * kPi * 3200.0f / fs;
        const float cw = cosf(w0);
        const float alpha = sinf(w0) * 0.5f * sqrtf(2.0f);
        const float sA = 2.0f * sqrtf(A) * alpha;
        m_high.Set(A * ((A + 1.0f) + (A - 1.0f) * cw + sA), -2.0f * A * ((A - 1.0f) + (A + 1.0f) * cw), A * ((A + 1.0f) + (A - 1.0f) * cw - sA),
                   (A + 1.0f) - (A - 1.0f) * cw + sA, 2.0f * ((A - 1.0f) - (A + 1.0f) * cw), (A + 1.0f) - (A - 1.0f) * cw - sA);
    }
}

float MetalModule::Run(float x) {
    // Noise gate on the clean input, so the huge gain later cannot amplify hiss
    if (m_gateOn) {
        const float a = fabsf(x);
        m_env = (a > m_env) ? a : m_env * 0.9995f;
        const float target = (m_env > m_gateThreshold) ? 1.0f : 0.0f;
        const float coef = (target > m_gateGain) ? 0.05f : 0.0005f; // open fast, close slowly
        m_gateGain += coef * (target - m_gateGain);
        x *= m_gateGain;
    }

    // Tighten the low end, then three clipping stages with filtering between them
    float y = m_tighten.High(x);
    y = FastTanh(y * m_g1);
    y = m_couple.High(y);
    y = m_fizz1.Low(y);
    y = FastTanh(y * m_g2);
    y = m_fizz2.Low(y);
    y = FastTanh(y * m_g3);

    // Tone, then level and a final soft limit so EQ boosts cannot hard-clip the output
    y = m_low.Process(y);
    y = m_mid.Process(y);
    y = m_high.Process(y);
    return FastTanh(y * m_outGain);
}

void MetalModule::ProcessMono(float in) {
    BaseEffectModule::ProcessMono(in);
    m_audioLeft = Run(m_audioLeft);
    m_audioRight = m_audioLeft;
}

// A mono pedal: the left input is processed and the right output copies it.
void MetalModule::ProcessStereo(float inL, float inR) {
    ProcessMono(inL);
}

float MetalModule::GetBrightnessForLED(int led_id) const { return BaseEffectModule::GetBrightnessForLED(led_id); }
