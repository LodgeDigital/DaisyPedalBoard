#include "slot_board.h"

using namespace bkshepherd;

SlotBoard::SlotBoard()
    : m_queueHead(0), m_queueTail(0), m_dip(Dip::Idle), m_masterGain(1.0f), m_toggleStep(1.0f), m_dipStep(1.0f), m_fadeInStep(1.0f), m_sampleRate(48000.0f), m_stereo(false) {
    for (int i = 0; i < kSlotCount; i++) {
        m_publishedEffect[i].store(nullptr);
        m_publishedEnabled[i].store(false);
        m_publishedFade[i].store(0.0f);
    }
}

void SlotBoard::Init(float sampleRate, bool stereo, BaseEffectModule *const effects[kSlotCount], uint8_t initiallyEnabled) {
    m_stereo = stereo;
    m_sampleRate = sampleRate;

    float toggleSamples = sampleRate * kToggleFadeSeconds;
    float dipSamples = sampleRate * kReorderDipSeconds;
    m_toggleStep = 1.0f / (toggleSamples < 1.0f ? 1.0f : toggleSamples);
    m_dipStep = 1.0f / (dipSamples < 1.0f ? 1.0f : dipSamples);
    m_fadeInStep = m_dipStep;

    m_queueHead.store(0);
    m_queueTail.store(0);
    m_dip = Dip::Idle;
    m_masterGain = 1.0f;

    for (int i = 0; i < kSlotCount; i++) {
        BaseEffectModule *effect = effects[i];

        // The same object in two positions would run twice per sample and share its state.
        for (int j = 0; j < i; j++) {
            if (effect != nullptr && effect == m_slots[j].effect) {
                effect = nullptr;
            }
        }

        m_slots[i].effect = effect;
        m_slots[i].enabled = (effect != nullptr) && ((initiallyEnabled >> i) & 1u);
        m_slots[i].fade = m_slots[i].enabled ? 1.0f : 0.0f;

        if (effect != nullptr) {
            effect->SetEnabled(m_slots[i].enabled);
        }
    }

    Publish();
}

void SlotBoard::Process(float inL, float inR, float &outL, float &outR) {
    // 1. Structural changes (move / assign) happen while the output is dipped to silence.
    if (m_dip == Dip::Idle) {
        uint32_t tail = m_queueTail.load(std::memory_order_relaxed);
        if (tail != m_queueHead.load(std::memory_order_acquire)) {
            m_dipCommand = m_queue[tail & (kQueueSize - 1)];
            m_queueTail.store(tail + 1, std::memory_order_release);
            m_dip = Dip::FadingOut;
        }
    }

    if (m_dip == Dip::FadingOut) {
        m_masterGain -= m_dipStep;
        if (m_masterGain <= 0.0f) {
            m_masterGain = 0.0f;
            ApplyCommand(m_dipCommand);
            m_dip = Dip::FadingIn;
        }
    } else if (m_dip == Dip::FadingIn) {
        m_masterGain += m_fadeInStep;
        if (m_masterGain >= 1.0f) {
            m_masterGain = 1.0f;
            m_fadeInStep = m_dipStep;
            m_dip = Dip::Idle;
        }
    }

    // 2. Run the chain in position order.
    float l = inL;
    float r = m_stereo ? inR : inL;

    for (int i = 0; i < kSlotCount; i++) {
        Slot &slot = m_slots[i];
        if (slot.effect == nullptr) {
            continue;
        }

        // Ease the slot toward its target state.
        if (slot.enabled) {
            if (slot.fade < 1.0f) {
                slot.fade += m_toggleStep;
                if (slot.fade > 1.0f) {
                    slot.fade = 1.0f;
                }
            }
        } else if (slot.fade > 0.0f) {
            slot.fade -= m_toggleStep;
            if (slot.fade < 0.0f) {
                slot.fade = 0.0f;
            }
        }

        // Fully bypassed: skip the effect entirely to save CPU. A delay or reverb tail
        // is cut when the fade ends, the same as upstream's EffectChain.
        if (slot.fade <= 0.0f) {
            continue;
        }

        float wetL;
        float wetR;
        if (m_stereo) {
            slot.effect->ProcessStereo(l, r);
            wetL = slot.effect->GetAudioLeft();
            wetR = slot.effect->GetAudioRight();
        } else {
            slot.effect->ProcessMono(l);
            wetL = slot.effect->GetAudioLeft();
            wetR = wetL;
        }

        l += (wetL - l) * slot.fade;
        r += (wetR - r) * slot.fade;
    }

    if (!m_stereo) {
        r = l;
    }

    outL = l * m_masterGain;
    outR = r * m_masterGain;

    Publish();
}

void SlotBoard::ToggleSlot(int position) {
    if (position < 0 || position >= kSlotCount || m_slots[position].effect == nullptr) {
        return;
    }

    Slot &slot = m_slots[position];
    slot.enabled = !slot.enabled;
    slot.effect->SetEnabled(slot.enabled);
}

void SlotBoard::BeginFadeIn(float seconds) {
    float samples = m_sampleRate * seconds;
    m_fadeInStep = 1.0f / (samples < 1.0f ? 1.0f : samples);
    m_masterGain = 0.0f;
    m_dip = Dip::FadingIn; // queued commands wait until the fade has finished
}

void SlotBoard::SetTempo(uint32_t bpm) {
    for (int i = 0; i < kSlotCount; i++) {
        if (m_slots[i].effect != nullptr) {
            m_slots[i].effect->SetTempo(bpm);
        }
    }
}

bool SlotBoard::RequestMove(int from, int to) {
    if (from < 0 || from >= kSlotCount || to < 0 || to >= kSlotCount || from == to) {
        return false;
    }

    Command c;
    c.type = CommandType::Move;
    c.a = static_cast<uint8_t>(from);
    c.b = static_cast<uint8_t>(to);
    return Enqueue(c);
}

bool SlotBoard::RequestAssign(int position, BaseEffectModule *effect) {
    if (position < 0 || position >= kSlotCount) {
        return false;
    }

    Command c;
    c.type = CommandType::Assign;
    c.a = static_cast<uint8_t>(position);
    c.effect = effect;
    return Enqueue(c);
}

BaseEffectModule *SlotBoard::GetEffectAt(int position) const {
    if (position < 0 || position >= kSlotCount) {
        return nullptr;
    }
    return m_publishedEffect[position].load();
}

int SlotBoard::FindEffect(const BaseEffectModule *effect) const {
    if (effect == nullptr) {
        return -1;
    }
    for (int i = 0; i < kSlotCount; i++) {
        if (m_publishedEffect[i].load() == effect) {
            return i;
        }
    }
    return -1;
}

bool SlotBoard::IsEnabled(int position) const {
    if (position < 0 || position >= kSlotCount) {
        return false;
    }
    return m_publishedEnabled[position].load();
}

float SlotBoard::GetLedBrightness(int position) const {
    if (position < 0 || position >= kSlotCount) {
        return 0.0f;
    }
    return m_publishedFade[position].load();
}

bool SlotBoard::IsBusy() const {
    return m_dip != Dip::Idle || m_queueTail.load() != m_queueHead.load();
}

bool SlotBoard::Enqueue(const Command &c) {
    uint32_t head = m_queueHead.load(std::memory_order_relaxed);
    uint32_t tail = m_queueTail.load(std::memory_order_acquire);
    if (head - tail >= kQueueSize) {
        return false;
    }

    m_queue[head & (kQueueSize - 1)] = c;
    m_queueHead.store(head + 1, std::memory_order_release);
    return true;
}

void SlotBoard::ApplyCommand(const Command &c) {
    if (c.type == CommandType::Move) {
        // Insert semantics: lift the slot out, shift the others, drop it in at the target.
        Slot moving = m_slots[c.a];
        if (c.a < c.b) {
            for (int i = c.a; i < c.b; i++) {
                m_slots[i] = m_slots[i + 1];
            }
        } else {
            for (int i = c.a; i > c.b; i--) {
                m_slots[i] = m_slots[i - 1];
            }
        }
        m_slots[c.b] = moving;
    } else if (c.type == CommandType::Assign) {
        // Refuse a duplicate: the effect is already in another position.
        if (c.effect != nullptr) {
            for (int i = 0; i < kSlotCount; i++) {
                if (i != c.a && m_slots[i].effect == c.effect) {
                    return;
                }
            }
        }

        Slot &slot = m_slots[c.a];
        if (slot.effect != nullptr) {
            slot.effect->SetEnabled(false);
        }
        slot.effect = c.effect;
        slot.enabled = false;
        slot.fade = 0.0f;
        if (slot.effect != nullptr) {
            slot.effect->SetEnabled(false);
        }
    }

    Publish();
}

void SlotBoard::Publish() {
    for (int i = 0; i < kSlotCount; i++) {
        m_publishedEffect[i].store(m_slots[i].effect, std::memory_order_relaxed);
        m_publishedEnabled[i].store(m_slots[i].enabled, std::memory_order_relaxed);
        m_publishedFade[i].store(m_slots[i].fade, std::memory_order_relaxed);
    }
}
