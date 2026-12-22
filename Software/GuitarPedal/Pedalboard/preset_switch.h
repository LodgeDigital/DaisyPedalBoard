#pragma once
#include <atomic>
#include <stdint.h>

namespace bkshepherd {

/** Turns the preset switch into events. Update() runs in the audio callback, so a press is noticed and
    timed the moment it happens; the main loop collects the events with Next() when it gets round to it.
    (The main loop can be busy for over half a second sending a pedal picture to the screen: when it
    watched the switch itself, a quick tap in that time was never seen.) */
class PresetSwitch {
  public:
    enum class Event : uint8_t {
        Down, // pressed
        Tap,  // let go before the hold time
        Hold, // still down after the hold time (no Tap follows)
    };

    explicit PresetSwitch(uint32_t holdMs) : m_holdMs(holdMs) {}

    /** Audio callback: the debounced state of the switch, and the time. */
    void Update(bool down, uint32_t nowMs) {
        if (down && !m_down) {
            m_downAt = nowMs;
            m_held = false;
            Push(Event::Down, nowMs);
        } else if (down && !m_held && nowMs - m_downAt >= m_holdMs) {
            m_held = true;
            Push(Event::Hold, nowMs);
        } else if (!down && m_down && !m_held) {
            Push(Event::Tap, nowMs);
        }
        m_down = down;
        m_isDown.store(down, std::memory_order_relaxed);
    }

    /** Main loop: the next event, oldest first, and when it happened. False if there are none. */
    bool Next(Event &event, uint32_t &atMs) {
        const uint32_t tail = m_tail.load(std::memory_order_relaxed);
        if (tail == m_head.load(std::memory_order_acquire)) {
            return false;
        }
        event = m_queue[tail % kSize].event;
        atMs = m_queue[tail % kSize].atMs;
        m_tail.store(tail + 1, std::memory_order_release);
        return true;
    }

    bool IsDown() const { return m_isDown.load(std::memory_order_relaxed); }

  private:
    static constexpr uint32_t kSize = 32;
    struct Item {
        Event event;
        uint32_t atMs;
    };

    void Push(Event event, uint32_t atMs) {
        const uint32_t head = m_head.load(std::memory_order_relaxed);
        if (head - m_tail.load(std::memory_order_acquire) >= kSize) {
            return;
        }
        m_queue[head % kSize] = {event, atMs};
        m_head.store(head + 1, std::memory_order_release);
    }

    const uint32_t m_holdMs;
    Item m_queue[kSize] = {};
    std::atomic<uint32_t> m_head{0}, m_tail{0};
    std::atomic<bool> m_isDown{false};
    bool m_down = false, m_held = false; // audio callback only
    uint32_t m_downAt = 0;
};

} // namespace bkshepherd
