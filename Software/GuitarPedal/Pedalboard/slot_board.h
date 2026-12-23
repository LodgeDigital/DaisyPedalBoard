#pragma once
#ifndef SLOT_BOARD_H
#define SLOT_BOARD_H

#include "../Effect-Modules/base_effect_module.h"
#include <atomic>
#include <cstddef>
#include <cstdint>

#ifdef __cplusplus

/** @file slot_board.h
 *
 * A row of effect "slots" that run in series, like pedals on a board.
 *
 * - Footswitch N toggles whatever effect currently sits in position N.
 * - Effects can be moved to a different position (drag and drop on the touchscreen).
 *   Each effect keeps its own on/off state when it moves.
 * - Everything that changes the chain (toggle, move, assign) is applied on the audio
 *   thread, between samples, so the UI thread never touches effects mid-process.
 *
 * Threading model:
 *   Process(), ToggleSlot() and SetTempo() are called from the audio callback only.
 *   RequestMove() and RequestAssign() may be called from the main loop (UI) at any
 *   time; they only queue a command. The read-only getters are safe to call from either
 *   side but may show a value one block old.
 *
 * Effects are not owned by the board. Several upstream modules are single-instance only
 * (see Effect-Modules/effect_chain.cpp), so the board refuses to put the same effect
 * object in two positions.
 */

namespace bkshepherd {

class SlotBoard {
  public:
    static constexpr int kSlotCount = 5;

    /** Time a slot takes to fade in or out when toggled. */
    static constexpr float kToggleFadeSeconds = 0.05f;
    /** Time the whole output takes to dip out and back in around a re-ordering. */
    static constexpr float kReorderDipSeconds = 0.012f;

    SlotBoard();

    /**
       Set up the board. Effects must already have had Init(sampleRate) called on them.
       \param sampleRate        Audio sample rate in Hz.
       \param stereo            true to run effects through ProcessStereo, false for ProcessMono.
       \param effects           kSlotCount pointers in starting order. nullptr leaves a slot empty.
       \param initiallyEnabled  Bit N set = the effect starting in position N is on at power-up.
     */
    void Init(float sampleRate, bool stereo, BaseEffectModule *const effects[kSlotCount], uint8_t initiallyEnabled = 0);

    // ---- Audio thread ----

    /** Process one sample frame through the chain. In mono mode outR just mirrors outL. */
    void Process(float inL, float inR, float &outL, float &outR);

    /**
       Toggle the effect in a position (footswitch press). Ignored for empty or invalid positions.
       Returns false when the press was ignored: an empty or invalid position, or a normal effect
       pressed while a standalone effect is on (switch the standalone effect off first).
       Turning on a standalone effect turns off any other standalone effect that is on.
     */
    bool ToggleSlot(int position);

    /**
       Start silent and fade the output in over `seconds`. Call once, just before audio starts,
       to hide any thump from the codec and analogue circuits settling at power-up.
     */
    void BeginFadeIn(float seconds);

    /** Forward a tempo to every effect in the chain. */
    void SetTempo(uint32_t bpm);

    // ---- Before audio starts ----

    /**
       Mark an effect as standalone: too heavy to run alongside other effects (for example a big
       reverb or a neural amp model). While a standalone effect is on, every other effect is
       faded out and skipped, and they come back, with their own on/off states kept, when the
       standalone effect is switched off. Only one standalone effect can be on at a time.

       Call before Init() and before audio starts, for every standalone effect, including ones
       that are not in a slot yet. Returns false if the list is full.
     */
    bool SetStandalone(const BaseEffectModule *effect);

    /**
       Mark an effect as ringing out: when it is switched off, no more guitar goes into it, but its
       echoes or reverb carry on over the dry sound until they have died away. (It keeps using CPU
       until then.) Call before Init(). Returns false if the list is full.
     */
    bool SetRingsOut(const BaseEffectModule *effect);

    /** An echo has died away after this long with nothing above kTailQuiet (the gap between two echoes
        can be long)... */
    static constexpr float kTailSilenceSeconds = 4.0f;
    static constexpr float kTailQuiet = 0.0005f;
    /** ...and one that never dies away is faded out after this long. */
    static constexpr float kTailMaxSeconds = 15.0f;
    static constexpr float kTailFadeSeconds = 3.0f;

    // ---- Any thread ----

    /**
       Queue a move: take the effect in position `from` and insert it at position `to`,
       shifting the ones in between by one place. Returns false if the queue is full or
       the positions are invalid or equal.
     */
    bool RequestMove(int from, int to);

    /**
       Queue replacing the effect in a position (nullptr empties it). The new effect starts
       switched off. Returns false if the queue is full or the position is invalid.
       The change is ignored when it is applied if the effect is already in another position.
     */
    bool RequestAssign(int position, BaseEffectModule *effect);

    /**
       Queue a whole new lineup in one go (one dip): `effects` gives the effect for each position
       (nullptr = empty). An effect already on the board keeps its on/off state and moves to its
       new position; a new one starts switched off; one that is left out is switched off.
       A repeated effect is kept only the first time. Returns false if the queue is full.
     */
    bool RequestLineup(BaseEffectModule *const effects[kSlotCount]);

    /** As RequestLineup, but every pedal then takes the on/off state in `enabledMask` (bit i =
        position i on), as when loading a preset. */
    bool RequestPreset(BaseEffectModule *const effects[kSlotCount], uint8_t enabledMask);

    /** Effect currently in a position, or nullptr. */
    BaseEffectModule *GetEffectAt(int position) const;

    /** Position holding this effect, or -1. Use before RequestAssign to avoid duplicates. */
    int FindEffect(const BaseEffectModule *effect) const;

    /** Whether the effect in a position is switched on (the target, not the fade). */
    bool IsEnabled(int position) const;

    /** 0..1 brightness for the LED above a position, following the fade. */
    float GetLedBrightness(int position) const;

    /** True while a standalone effect is switched on (the target, not the fade). */
    bool IsStandaloneActive() const;

    /** True if the effect in a position is held off because a standalone effect is on. For greying out the UI. */
    bool IsSuppressed(int position) const;

    /** True while commands are waiting or the reorder dip is in progress. */
    bool IsBusy() const;

  private:
    enum class CommandType : uint8_t { None, Move, Assign, Lineup };

    struct Command {
        CommandType type = CommandType::None;
        uint8_t a = 0; // Move: from. Assign: position.
        uint8_t b = 0; // Move: to.
        BaseEffectModule *effect = nullptr;
        BaseEffectModule *lineup[kSlotCount] = {}; // Lineup: effect per position
        bool setStates = false;                     // Lineup: apply enabledMask too (a preset)
        uint8_t enabledMask = 0;
    };

    struct Slot {
        BaseEffectModule *effect = nullptr;
        bool enabled = false;
        bool standalone = false; // the effect was registered with SetStandalone()
        float fade = 0.0f;       // 0 = bypassed, 1 = fully on
        // Effects that ring out: `fade` is how much guitar goes in, and the effect runs until `ringing` ends.
        bool ringsOut = false;
        bool ringing = false;
        float tailGain = 1.0f;
        uint32_t offSamples = 0, quietSamples = 0;
    };

    static constexpr int kMaxStandalone = 16;
    const BaseEffectModule *m_standaloneList[kMaxStandalone];
    int m_standaloneCount;
    const BaseEffectModule *m_ringsOutList[kMaxStandalone];
    int m_ringsOutCount;

    // Single producer (UI) / single consumer (audio) command queue.
    static constexpr uint32_t kQueueSize = 8; // must be a power of two
    Command m_queue[kQueueSize];
    std::atomic<uint32_t> m_queueHead; // next slot the UI writes
    std::atomic<uint32_t> m_queueTail; // next slot audio reads

    Slot m_slots[kSlotCount];
    std::atomic<BaseEffectModule *> m_publishedEffect[kSlotCount];
    std::atomic<bool> m_publishedEnabled[kSlotCount];
    std::atomic<float> m_publishedFade[kSlotCount];
    std::atomic<bool> m_publishedStandaloneActive;

    enum class Dip : uint8_t { Idle, FadingOut, FadingIn };
    Dip m_dip;
    float m_masterGain;
    Command m_dipCommand;

    float m_toggleStep;
    float m_dipStep;
    float m_fadeInStep;
    float m_sampleRate;
    bool m_stereo;

    bool IsRegisteredStandalone(const BaseEffectModule *effect) const;
    bool StandaloneIsOn() const;
    bool IsRegisteredRingsOut(const BaseEffectModule *effect) const;
    void SwitchEffect(Slot &slot, bool on);
    void ProcessRingsOut(Slot &slot, bool standaloneOn, float &l, float &r);
    bool Enqueue(const Command &c);
    void ApplyCommand(const Command &c);
    void Publish();
};

} // namespace bkshepherd
#endif
#endif
