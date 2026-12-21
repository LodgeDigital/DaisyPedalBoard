#pragma once
#include "slot_board.h"

// First screen for the pedal: the five slots as boxes in footswitch order, showing each effect's
// name and whether it is on, with the jog wheel's selection outlined, plus the audio CPU load.
// A stand-in for the real UI (see PROJECT_NOTES.md "Touchscreen UI plan"). Main loop only.
namespace bkshepherd {

class PedalView {
  public:
    /** Draw everything from scratch (after the screen has been initialised). */
    void DrawAll(SlotBoard &board, int selected, float cpuAvg);

    /** Redraw only the slots that changed since the last call. */
    void Update(SlotBoard &board, int selected);

    /** Slot position under a screen point, or -1 if the point is not on a slot box. */
    static int SlotAt(int x, int y);

    /** Redraw the CPU readout (0..1 = 0..100%). */
    void DrawCpu(float cpuAvg);

  private:
    struct Drawn {
        const void *effect = nullptr;
        bool enabled = false;
        bool selected = false;
        bool valid = false;
    };
    void DrawSlot(int position, BaseEffectModule *effect, bool enabled, bool selected);
    Drawn m_drawn[SlotBoard::kSlotCount];
    int m_cpuShown = -1;
};

} // namespace bkshepherd
