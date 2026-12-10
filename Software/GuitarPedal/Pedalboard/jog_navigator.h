#pragma once
#ifndef JOG_NAVIGATOR_H
#define JOG_NAVIGATOR_H

#include "slot_board.h"
#include <cstddef>
#include <cstdint>

#ifdef __cplusplus

/** @file jog_navigator.h
 *
 * Screen-free use of the jog wheel, until the touchscreen exists.
 *
 *   Turn                    -> move the selection along the five slots.
 *   Press in and turn       -> carry the selected effect to the next position (the selection follows it).
 *
 * The selected slot's LED flashes while the selection is "awake" and stops about two seconds after the
 * last turn, so the LEDs go back to showing plain on/off state while you play. The first turn after
 * that only wakes the selection up, so a stray knock never moves anything.
 *
 * No hardware in here: the caller passes in what the encoder did. Call Update once per audio block.
 */

namespace bkshepherd {

class JogNavigator {
  public:
    static constexpr float kSelectionAwakeSeconds = 2.0f;
    static constexpr float kBlinkHz = 4.0f;

    JogNavigator() : m_sampleRate(48000.0f), m_selected(0), m_awakeSamplesLeft(0), m_blinkPhase(0), m_blinkPeriod(12000) {}

    void Init(float sampleRate) {
        m_sampleRate = sampleRate;
        m_selected = 0;
        m_awakeSamplesLeft = 0;
        m_blinkPhase = 0;
        m_blinkPeriod = static_cast<uint32_t>(sampleRate / kBlinkHz);
        if (m_blinkPeriod < 2) {
            m_blinkPeriod = 2;
        }
    }

    /**
       \param increment  -1, 0 or +1: what the encoder did this block.
       \param pressed    true while the jog wheel is held in.
       \param blockSize  samples in this audio block.
     */
    void Update(int increment, bool pressed, size_t blockSize, SlotBoard &board) {
        m_blinkPhase = (m_blinkPhase + static_cast<uint32_t>(blockSize)) % m_blinkPeriod;

        if (m_awakeSamplesLeft > blockSize) {
            m_awakeSamplesLeft -= static_cast<uint32_t>(blockSize);
        } else {
            m_awakeSamplesLeft = 0;
        }

        if (increment == 0) {
            return;
        }

        const bool wasAwake = IsAwake();
        m_awakeSamplesLeft = static_cast<uint32_t>(m_sampleRate * kSelectionAwakeSeconds);
        if (!wasAwake) {
            return; // first turn only wakes the selection up
        }

        int target = m_selected + (increment > 0 ? 1 : -1);
        if (target < 0 || target >= SlotBoard::kSlotCount) {
            return;
        }

        if (pressed) {
            // Carry the effect. If the queue is full, stay put and let the next turn try again.
            if (board.RequestMove(m_selected, target)) {
                m_selected = target;
            }
        } else {
            m_selected = target;
        }
    }

    int Selected() const { return m_selected; }
    bool IsAwake() const { return m_awakeSamplesLeft > 0; }

    /** LED level for a position: its normal brightness, except the selected slot flashes while awake. */
    float LedLevel(int position, float baseBrightness) const {
        if (!IsAwake() || position != m_selected) {
            return baseBrightness;
        }
        return (m_blinkPhase < m_blinkPeriod / 2) ? 1.0f : 0.0f;
    }

  private:
    float m_sampleRate;
    int m_selected;
    uint32_t m_awakeSamplesLeft;
    uint32_t m_blinkPhase;
    uint32_t m_blinkPeriod;
};

} // namespace bkshepherd
#endif
#endif
