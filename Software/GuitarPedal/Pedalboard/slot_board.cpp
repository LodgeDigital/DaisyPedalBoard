#include "slot_board.h"

using namespace bkshepherd;

SlotBoard::SlotBoard()
    : m_standaloneCount(0), m_ringsOutCount(0), m_queueHead(0), m_queueTail(0), m_dip(Dip::Idle), m_masterGain(1.0f), m_toggleStep(1.0f), m_dipStep(1.0f), m_fadeInStep(1.0f), m_sampleRate(48000.0f), m_stereo(false) {
    for (int i = 0; i < kSlotCount; i++) {
        m_publishedEffect[i].store(nullptr);
        m_publishedEnabled[i].store(false);
        m_publishedFade[i].store(0.0f);
    }
    m_publishedStandaloneActive.store(false);
    for (int i = 0; i < kMaxStandalone; i++) {
        m_standaloneList[i] = nullptr;
        m_ringsOutList[i] = nullptr;
    }
}

bool SlotBoard::SetStandalone(const BaseEffectModule *effect) {
    if (effect == nullptr) {
        return false;
    }
    if (IsRegisteredStandalone(effect)) {
        return true;
    }
    if (m_standaloneCount >= kMaxStandalone) {
        return false;
    }
    m_standaloneList[m_standaloneCount++] = effect;
    return true;
}

bool SlotBoard::IsRegisteredStandalone(const BaseEffectModule *effect) const {
    if (effect == nullptr) {
        return false;
    }
    for (int i = 0; i < m_standaloneCount; i++) {
        if (m_standaloneList[i] == effect) {
            return true;
        }
    }
    return false;
}

bool SlotBoard::SetRingsOut(const BaseEffectModule *effect) {
    if (effect == nullptr) {
        return false;
    }
    if (IsRegisteredRingsOut(effect)) {
        return true;
    }
    if (m_ringsOutCount >= kMaxStandalone) {
        return false;
    }
    m_ringsOutList[m_ringsOutCount++] = effect;
    return true;
}

bool SlotBoard::IsRegisteredRingsOut(const BaseEffectModule *effect) const {
    for (int i = 0; i < m_ringsOutCount; i++) {
        if (m_ringsOutList[i] == effect) {
            return true;
        }
    }
    return false;
}

// Tells an effect it is on or off. One that is still ringing is told it is off only when it has finished:
// some clear their echoes when switched on again, which would cut them short if that happens meanwhile.
void SlotBoard::SwitchEffect(Slot &slot, bool on) {
    if (on || !slot.ringing) {
        slot.effect->SetEnabled(on);
    }
}

bool SlotBoard::StandaloneIsOn() const {
    for (int i = 0; i < kSlotCount; i++) {
        if (m_slots[i].effect != nullptr && m_slots[i].standalone && m_slots[i].enabled) {
            return true;
        }
    }
    return false;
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
        m_slots[i].standalone = IsRegisteredStandalone(effect);
        m_slots[i].ringsOut = effect != nullptr && !m_slots[i].standalone && IsRegisteredRingsOut(effect);
        m_slots[i].ringing = false;
        m_slots[i].tailGain = 1.0f;
        m_slots[i].enabled = (effect != nullptr) && ((initiallyEnabled >> i) & 1u);

        // Only one standalone effect may start on; the first one wins.
        if (m_slots[i].enabled && m_slots[i].standalone) {
            for (int j = 0; j < i; j++) {
                if (m_slots[j].effect != nullptr && m_slots[j].standalone && m_slots[j].enabled) {
                    m_slots[i].enabled = false;
                }
            }
        }

        if (effect != nullptr) {
            effect->SetEnabled(m_slots[i].enabled);
        }
    }

    // Normal effects that are switched on stay on, but start held off when a standalone effect is on.
    const bool standaloneOn = StandaloneIsOn();
    for (int i = 0; i < kSlotCount; i++) {
        const bool audible = m_slots[i].enabled && (m_slots[i].standalone || !standaloneOn);
        m_slots[i].fade = audible ? 1.0f : 0.0f;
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

    // Standalone rule. A standalone effect and the normal effects never run together, not even
    // while fading, because that overlap is when the processor load would spike:
    //  - while a standalone effect is on, normal effects are told to fade out;
    //  - a standalone effect only starts to fade in once nothing else is audible;
    //  - normal effects only fade back in once no standalone effect is audible.
    bool standaloneOn = false;
    int standaloneAudible = 0;
    bool normalAudible = false;
    for (int i = 0; i < kSlotCount; i++) {
        const Slot &s = m_slots[i];
        if (s.effect == nullptr) {
            continue;
        }
        if (s.standalone) {
            standaloneOn = standaloneOn || s.enabled;
            standaloneAudible += (s.fade > 0.0f) ? 1 : 0;
        } else if (s.fade > 0.0f || s.ringing) {
            normalAudible = true;
        }
    }

    for (int i = 0; i < kSlotCount; i++) {
        Slot &slot = m_slots[i];
        if (slot.effect == nullptr) {
            continue;
        }

        bool target;
        if (slot.standalone) {
            const int othersAudible = standaloneAudible - ((slot.fade > 0.0f) ? 1 : 0);
            target = slot.enabled && (slot.fade > 0.0f || (!normalAudible && othersAudible == 0));
        } else {
            target = slot.enabled && !standaloneOn && standaloneAudible == 0;
        }

        // Ease the slot toward its target state.
        if (target) {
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

        if (slot.ringsOut) {
            ProcessRingsOut(slot, standaloneOn, l, r);
            continue;
        }

        // Fully bypassed: skip the effect entirely to save CPU.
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

// An effect that rings out: the switch fades the guitar going in, and the effect is heard for as long as
// it has something to say, on top of the dry sound.
void SlotBoard::ProcessRingsOut(Slot &slot, bool standaloneOn, float &l, float &r) {
    if (slot.fade > 0.0f) {
        slot.ringing = true;
        slot.offSamples = slot.quietSamples = 0;
        if (slot.enabled && slot.tailGain < 1.0f) { // switched on again while its tail was being faded out
            slot.tailGain = slot.tailGain + m_toggleStep < 1.0f ? slot.tailGain + m_toggleStep : 1.0f;
        }
    }
    if (!slot.ringing) {
        return;
    }
    float wetL;
    float wetR;
    if (m_stereo) {
        slot.effect->ProcessStereo(l * slot.fade, r * slot.fade);
        wetL = slot.effect->GetAudioLeft();
        wetR = slot.effect->GetAudioRight();
    } else {
        slot.effect->ProcessMono(l * slot.fade);
        wetL = slot.effect->GetAudioLeft();
        wetR = wetL;
    }
    l += wetL * slot.tailGain - l * slot.fade;
    r += wetR * slot.tailGain - r * slot.fade;
    if (slot.fade > 0.0f) {
        return;
    }

    // Off: has it died away?
    const bool quiet = wetL < kTailQuiet && wetL > -kTailQuiet && wetR < kTailQuiet && wetR > -kTailQuiet;
    slot.quietSamples = quiet ? slot.quietSamples + 1 : 0;
    slot.offSamples++;
    if (standaloneOn) {
        slot.tailGain -= m_toggleStep; // out of the way quickly: the two may not run together
    } else if ((float)slot.offSamples > kTailMaxSeconds * m_sampleRate) {
        slot.tailGain -= 1.0f / (kTailFadeSeconds * m_sampleRate);
    }
    if (slot.tailGain <= 0.0f || (float)slot.quietSamples > kTailSilenceSeconds * m_sampleRate) {
        slot.ringing = false;
        slot.tailGain = 1.0f;
        if (!slot.enabled) {
            slot.effect->SetEnabled(false);
        }
    }
}

bool SlotBoard::ToggleSlot(int position) {
    if (position < 0 || position >= kSlotCount || m_slots[position].effect == nullptr) {
        return false;
    }

    Slot &slot = m_slots[position];

    // A normal effect cannot be switched while a standalone effect holds the chain.
    if (!slot.standalone && StandaloneIsOn()) {
        return false;
    }

    const bool turningOn = !slot.enabled;
    if (turningOn && slot.standalone) {
        // Only one standalone effect at a time: the newly chosen one replaces the other.
        for (int i = 0; i < kSlotCount; i++) {
            if (i != position && m_slots[i].effect != nullptr && m_slots[i].standalone && m_slots[i].enabled) {
                m_slots[i].enabled = false;
                m_slots[i].effect->SetEnabled(false);
            }
        }
    }

    slot.enabled = turningOn;
    SwitchEffect(slot, slot.enabled);
    return true;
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

bool SlotBoard::RequestLineup(BaseEffectModule *const effects[kSlotCount]) {
    Command c;
    c.type = CommandType::Lineup;
    for (int i = 0; i < kSlotCount; i++) {
        c.lineup[i] = effects[i];
    }
    return Enqueue(c);
}

bool SlotBoard::RequestPreset(BaseEffectModule *const effects[kSlotCount], uint8_t enabledMask) {
    Command c;
    c.type = CommandType::Lineup;
    for (int i = 0; i < kSlotCount; i++) {
        c.lineup[i] = effects[i];
    }
    c.setStates = true;
    c.enabledMask = enabledMask;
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

bool SlotBoard::IsStandaloneActive() const {
    return m_publishedStandaloneActive.load();
}

bool SlotBoard::IsSuppressed(int position) const {
    if (position < 0 || position >= kSlotCount) {
        return false;
    }
    BaseEffectModule *effect = m_publishedEffect[position].load();
    return m_publishedStandaloneActive.load() && effect != nullptr && !IsRegisteredStandalone(effect);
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
        slot = Slot();
        slot.effect = c.effect;
        slot.standalone = IsRegisteredStandalone(c.effect);
        slot.ringsOut = !slot.standalone && IsRegisteredRingsOut(c.effect);
        if (slot.effect != nullptr) {
            slot.effect->SetEnabled(false);
        }
    } else if (c.type == CommandType::Lineup) {
        Slot next[kSlotCount];
        bool kept[kSlotCount] = {};
        for (int i = 0; i < kSlotCount; i++) {
            BaseEffectModule *effect = c.lineup[i];
            bool repeated = false;
            for (int j = 0; j < i; j++) {
                if (effect != nullptr && c.lineup[j] == effect) {
                    repeated = true;
                }
            }
            if (effect == nullptr || repeated) {
                next[i] = Slot();
                continue;
            }
            int from = -1;
            for (int j = 0; j < kSlotCount; j++) {
                if (m_slots[j].effect == effect) {
                    from = j;
                }
            }
            if (from >= 0) {
                next[i] = m_slots[from]; // keeps its on/off state and fade
                kept[from] = true;
            } else {
                next[i] = Slot();
                next[i].effect = effect;
                next[i].standalone = IsRegisteredStandalone(effect);
                next[i].ringsOut = !next[i].standalone && IsRegisteredRingsOut(effect);
                effect->SetEnabled(false);
            }
        }
        for (int j = 0; j < kSlotCount; j++) {
            if (m_slots[j].effect != nullptr && !kept[j]) {
                m_slots[j].effect->SetEnabled(false);
            }
        }
        for (int i = 0; i < kSlotCount; i++) {
            m_slots[i] = next[i];
            if (c.setStates && m_slots[i].effect != nullptr) {
                // A preset: on/off as saved (the fade carries on from where it was, so no click).
                m_slots[i].enabled = (c.enabledMask >> i) & 1;
                SwitchEffect(m_slots[i], m_slots[i].enabled);
            }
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
    m_publishedStandaloneActive.store(StandaloneIsOn(), std::memory_order_relaxed);
}
