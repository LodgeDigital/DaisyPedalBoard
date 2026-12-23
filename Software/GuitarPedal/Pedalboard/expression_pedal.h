#pragma once
#include <atomic>
#include <math.h>
#include <stdint.h>

namespace bkshepherd {

/** A foot (expression) pedal: turns the voltage from its socket into 0 (heel down) to 1 (toe down). It does nothing
    until it has been set up with both ends, so an empty socket is ignored, and it works either way round. It only
    speaks up when it is moved: a preset or the knob on the screen can then put the wah somewhere else, and the
    pedal takes over again at the next movement. Update() in the audio callback, the rest in the main loop. */
class ExpressionPedal {
  public:
    /** The least difference between the ends that counts as a working pedal (of the full voltage). */
    static constexpr float kLeastTravel = 0.15f;

    /** The readings at the two ends. False (and off) if they are too close together. */
    bool SetEnds(float heel, float toe) {
        m_ready.store(false);
        if (!(fabsf(toe - heel) >= kLeastTravel)) {
            return false;
        }
        m_heel = heel;
        m_toe = toe;
        m_fresh = true;
        m_ready.store(true);
        return true;
    }
    bool Ready() const { return m_ready.load(); }

    /** One reading, 0..1, about every millisecond. True while the pedal is being moved: use Position(). */
    bool Update(float reading, uint32_t nowMs) {
        const float before = m_reading.load(std::memory_order_relaxed);
        const float now = before < 0.0f ? reading : before + 0.1f * (reading - before);
        m_reading.store(now, std::memory_order_relaxed);
        if (!m_ready.load()) {
            return false;
        }
        // The first and last 3% count as the end, so that both ends can always be reached.
        float at = ((now - m_heel) / (m_toe - m_heel) - 0.03f) / 0.94f;
        at = at < 0.0f ? 0.0f : (at > 1.0f ? 1.0f : at);
        if (m_fresh) { // just switched on or set up: wait for the first movement
            m_fresh = false;
            m_moving = false;
            m_offHeel = at > 0.05f;
            m_at.store(at);
            return false;
        }
        // Rocked: it leaves the heel, or starts to move anywhere else. Parked: back at the heel for a
        // second, so that sweeping through it doesn't count.
        if (at > 0.05f) {
            m_rocked |= !m_offHeel;
            m_offHeel = true;
            m_heelAt = nowMs;
        } else if (at > 0.02f) {
            m_heelAt = nowMs;
        } else if (m_offHeel && nowMs - m_heelAt >= kParkMs) {
            m_offHeel = false;
            m_parked = true;
        }
        const float moved = fabsf(at - m_at.load(std::memory_order_relaxed));
        if (!m_moving) {
            if (moved < 0.02f) { // the reading always wobbles a little
                return false;
            }
            m_moving = true;
            m_rocked |= at > 0.05f;
            m_lastAt = at;
            m_movedAt = nowMs;
        }
        m_at.store(at);
        if (fabsf(at - m_lastAt) > 0.004f) {
            m_lastAt = at;
            m_movedAt = nowMs;
        } else if (nowMs - m_movedAt >= 300) {
            m_moving = false;
            m_settled.store(true);
        }
        return true;
    }
    float Position() const { return m_at.load(); }

    static constexpr uint32_t kParkMs = 1000;
    /** True once when the foot starts to rock it. Audio callback only, like Update(). */
    bool Rocked() { return Take(m_rocked); }
    /** True once when it has been left at the heel. Audio callback only. */
    bool Parked() { return Take(m_parked); }

    /** True once each time the pedal comes to rest after moving. */
    bool Settled() { return m_settled.exchange(false); }
    /** The smoothed voltage, 0..1, whether set up or not. */
    float Reading() const {
        const float r = m_reading.load();
        return r < 0.0f ? 0.0f : r;
    }

  private:
    static bool Take(bool &event) {
        const bool happened = event;
        event = false;
        return happened;
    }

    std::atomic<bool> m_ready{false}, m_settled{false};
    std::atomic<float> m_reading{-1.0f}, m_at{0.0f};
    float m_heel = 0.0f, m_toe = 1.0f, m_lastAt = 0.0f;
    bool m_fresh = true, m_moving = false, m_offHeel = false, m_rocked = false, m_parked = false;
    uint32_t m_movedAt = 0, m_heelAt = 0;
};

} // namespace bkshepherd
