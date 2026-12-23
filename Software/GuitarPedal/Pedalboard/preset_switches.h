#pragma once
#include <atomic>
#include <stdint.h>

namespace bkshepherd {

/** The two preset footswitches: left of the screen = back one, right of it = forward one; holding either
    opens the tuner. Update() runs in the audio callback, so a press is noticed and timed the moment it
    happens; the main loop collects the events with Next() when it gets round to it. (The main loop can be
    busy for over half a second sending a pedal picture to the screen: when it watched the switch itself,
    a quick tap in that time was never seen.) */
class PresetSwitches {
  public:
    enum class Event : uint8_t {
        Back,    // left switch tapped (given when it is let go, as it might have been the start of a hold)
        Forward, // right switch tapped
        Hold,    // either one held down for the hold time; letting go then gives no tap
    };

    explicit PresetSwitches(uint32_t holdMs) : m_holdMs(holdMs) {}

    /** Audio callback: the debounced state of both switches, and the time. */
    void Update(bool backDown, bool forwardDown, uint32_t nowMs) {
        UpdateOne(m_back, backDown, Event::Back, nowMs);
        UpdateOne(m_forward, forwardDown, Event::Forward, nowMs);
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

  private:
    static constexpr uint32_t kSize = 32;
    struct Item {
        Event event;
        uint32_t atMs;
    };
    struct State {
        bool down = false, held = false;
        uint32_t downAt = 0;
    };

    void UpdateOne(State &state, bool down, Event tap, uint32_t nowMs) {
        if (down && !state.down) {
            state.downAt = nowMs;
            state.held = false;
        } else if (down && !state.held && nowMs - state.downAt >= m_holdMs) {
            state.held = true;
            Push(Event::Hold, nowMs);
        } else if (!down && state.down && !state.held) {
            Push(tap, nowMs);
        }
        state.down = down;
    }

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
    State m_back, m_forward; // audio callback only
};

} // namespace bkshepherd
