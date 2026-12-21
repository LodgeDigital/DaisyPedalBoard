#pragma once
#include "slot_board.h"

namespace bkshepherd {

// Board view: the five slots drawn as compact pedals in footswitch order (coloured body, red LED,
// up to four knobs, black name band, grooved footplate), plus a slider bar across the top for
// adjusting one knob. Drawn with the screen controller's rectangle and circle engine for now; the
// shaded picture version comes later (see PROJECT_NOTES.md "Touchscreen UI plan"). Main loop only.
class PedalView {
  public:
    static constexpr int kKnobsPerCard = 4;

    // ---- Drawing ----

    /** Draw everything from scratch (after the screen has been initialised). */
    void DrawAll(SlotBoard &board, int selected, float cpuAvg); // selected = -1: no outline

    /** Redraw whatever changed since the last call: cards, knob positions, the slider. */
    void Update(SlotBoard &board, int selected);

    /** Redraw the CPU readout (0..1 = 0..100%) if the whole percent changed. Hidden while the slider is open. */
    void DrawCpu(float cpuAvg);

    // ---- Pedal picker: full screen grid of every effect, for one slot ----

    static constexpr int kPickNone = -3;   // PickerHitAt: nothing pickable
    static constexpr int kPickCancel = -2; // the CANCEL button (-1 = Empty, 0.. = effect_menu index)

    bool PickerOpen() const { return m_picker.open; }
    int PickerSlot() const { return m_picker.slot; }
    /** Cover the board with the picker for `slot` (effects in other slots are shown greyed). */
    void OpenPicker(SlotBoard &board, int slot);
    /** Close it and redraw the board. */
    void ClosePicker(SlotBoard &board, int selected);
    /** Draw one more piece of the picker into the screen's spare memory, so opening it later is
        instant. Call while idle; false once it is all drawn. Init the screen first. */
    bool PreparePickerStep();
    /** Forget the drawn picker (after the screen was re-initialised). */
    void ForgetPicker() { m_pickerPrepared = 0; }
    /** What a point hits: kPickCancel, -1 (Empty), a menu index, or kPickNone. */
    int PickerHitAt(SlotBoard &board, int x, int y) const;

    // ---- Hit testing (screen pixels) ----

    /** Slot position under a point, or -1 if the point is not on a card. */
    static int SlotAt(int x, int y);

    /** True if a tap at this height switches a pedal on or off (name band and footplate only). */
    static bool IsSwitchArea(int y);

    /** True if a point at this height is on a card's black name band (hold there to pick the pedal). */
    static bool IsNameBand(int y);

    /** Knob index (0..3) under a point on the card in `slot`, or -1. Only knobs the effect has count. */
    int KnobAt(SlotBoard &board, int slot, int x, int y) const;

    // ---- Slider ----

    enum class SliderHit { None, Track, Minus, Plus, Done };

    bool SliderOpen() const { return m_slider.open; }
    BaseEffectModule *SliderEffect() const { return m_slider.effect; }
    int SliderParam() const { return m_slider.param; }
    float SliderValue() const { return m_slider.value; }

    /** Open the slider for a knob of the effect in a slot (closes any other). */
    void OpenSlider(SlotBoard &board, int slot, int knob);
    void CloseSlider();

    /** What a point on the slider bar hits (None when the slider is closed or the point is below it). */
    SliderHit SliderHitAt(int x, int y) const;

    /** 0..1 value for a point on the track. */
    float TrackValueAt(int x) const;

    /** Set the slider's value (clamped 0..1); returns the value to send to the effect. */
    float SetSliderValue(float value);

    /** One step up (+1) or down (-1): a bin for a choice, on/off for a switch, 2% otherwise. */
    float StepSlider(int direction, float fineStep = 0.02f);

  private:
    struct Drawn {
        const void *effect = nullptr;
        bool enabled = false;
        bool selected = false;
        int ringKnob = -1;
        float knobValue[kKnobsPerCard] = {-1, -1, -1, -1};
        bool valid = false;
    };
    struct Slider {
        bool open = false;
        BaseEffectModule *effect = nullptr;
        int param = 0;
        float value = 0.0f;
        float drawnValue = -1.0f;
        bool barDrawn = false;
    };

    void DrawTitle();
    void DrawCard(int position, BaseEffectModule *effect, bool enabled, bool selected, int ringKnob);
    void DrawCardFace(int position, BaseEffectModule *effect, bool enabled, int ringKnob, int x0, int x1, int cx, const void *look,
                      uint16_t ink);
    void DrawKnob(int position, BaseEffectModule *effect, bool enabled, int knob, bool ring, float value);
    void DrawSliderBar();
    void DrawSliderValue();

    Drawn m_drawn[SlotBoard::kSlotCount];
    Slider m_slider;
    struct Picker {
        bool open = false;
        int slot = -1;
    };
    Picker m_picker;
    int m_pickerPrepared = 0; // PreparePickerStep() calls done
    int m_cpuShown = -1;
    float m_cpuLast = 0.0f;
};

/** A parameter's current value as 0..1, the inverse of SetParameterAsMagnitude. */
float ParameterMagnitude(BaseEffectModule *effect, int param);

} // namespace bkshepherd
