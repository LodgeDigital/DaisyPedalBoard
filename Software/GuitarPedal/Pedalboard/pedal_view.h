#pragma once
#include "slot_board.h"
#include <stdint.h>
#include "daisy_seed.h"

namespace bkshepherd {

// Board view: the five slots drawn as compact pedals in footswitch order (coloured body, red LED,
// up to four knobs, black name band, grooved footplate), plus a slider bar across the top for
// adjusting one knob. Each pedal is a shaded picture drawn on the Seed (pedal_art) and kept in the
// screen controller's memory; the flat drawing stays as a fallback. Main loop only.
class PedalView {
  public:
    static constexpr int kKnobsPerCard = 4;

    // ---- Drawing ----

    /** Draw everything from scratch (after the screen has been initialised). */
    void DrawAll(SlotBoard &board, int selected, float cpuAvg); // selected = -1: no outline

    /** Redraw whatever changed since the last call: cards, knob positions, the slider. */
    void Update(SlotBoard &board, int selected);

    /** Redraw the CPU readout (0..1 = 0..100%, small, under the last pedal) if the whole percent changed. */
    void DrawCpu(float cpuAvg);

    // ---- Pedal picker: full screen grid of every effect, choose up to five at once ----

    static constexpr int kPickNone = -3;   // PickerHitAt: nothing
    static constexpr int kPickCancel = -2; // the CANCEL button
    static constexpr int kPickReset = -1;  // the RESET button (drop every choice; 0.. = effect_menu index)
    static constexpr int kPickDone = -4;   // the DONE button

    bool PickerOpen() const { return m_picker.open; }
    /** Cover the board with the picker, with the board's current pedals already chosen (numbered in order). */
    void OpenPicker(SlotBoard &board);
    /** Close it and put the board back (Update() then redraws what changed). */
    void ClosePicker(SlotBoard &board, int selected);
    /** Tap on an effect: choose it (next number) or, if chosen, drop it (the later ones move up). */
    void PickerToggle(int menuIndex);
    /** Drop every choice. */
    void PickerClear();
    /** What DONE puts on the board: the chosen pedals in order, fewer than five spread out with gaps. */
    void PickerLineup(BaseEffectModule *out[SlotBoard::kSlotCount]) const;
    /** Draw one more piece of the picker into the screen's spare memory, so opening it later is
        instant. Call while idle; false once it is all drawn. Init the screen first. */
    bool PreparePickerStep();
    /** Forget the drawn picker (after the screen was re-initialised). */
    void ForgetPicker() { m_pickerPrepared = 0; }

    // ---- Pedal pictures ----

    /** Draw one more pedal's picture into the screen's spare memory (about a second). Call while
        idle; false once every pedal is there. Pedals on the board are drawn when first shown. */
    bool PrepareArtStep();
    /** Where finished pictures are saved so they are drawn only once (the Seed's flash chip). */
    void SetPictureStore(daisy::QSPIHandle *flash);
    /** Forget the stored pictures (after the screen was re-initialised). */
    void ForgetArt();
    /** How long the last picture took to draw on the Seed and to send to the screen. */
    void ArtTimes(uint32_t *drawMs, uint32_t *sendMs) const;
    /** What a point hits: kPickCancel, kPickReset, kPickDone, a menu index, or kPickNone. */
    int PickerHitAt(int x, int y) const;

    // ---- Hit testing (screen pixels) ----

    /** Slot position under a point, or -1 if the point is not on a card. */
    static int SlotAt(int x, int y);

    /** True if a tap at this height switches a pedal on or off (name band and footplate only). */
    static bool IsSwitchArea(int y);

    // ---- Presets ----

    static constexpr int kPresetNone = -1;
    static constexpr int kPresetCancel = -2;
    static constexpr int kPresetUpdate = -3;  // save over the preset last loaded
    static constexpr int kPresetSaveNew = -4; // save the board as a new preset

    /** True if a point is on the PRESETS button (top bar). */
    bool PresetsButtonAt(int x, int y) const;
    bool PresetsOpen() const { return m_presets.open; }
    /** Cover the board with the presets page; `current` (or -1) is framed and can be updated. */
    void OpenPresets(SlotBoard &board, int current);
    /** Redraw the presets page (after a save). */
    void DrawPresets();
    void ClosePresets(SlotBoard &board, int selected);
    /** What a point hits: kPresetCancel, kPresetUpdate, kPresetSaveNew, a preset index, or kPresetNone. */
    int PresetsHitAt(int x, int y) const;
    static constexpr int kPresetRename = -5; // rename the preset last loaded

    // ---- Keyboard (naming a preset; covers the presets page) ----

    static constexpr int kKeyNone = 0;
    static constexpr int kKeyDone = 1;
    static constexpr int kKeyCancel = 2;
    static constexpr int kKeyDelete = 8;
    /** Open the keyboard with `text` already typed. */
    void OpenKeyboard(const char *text);
    bool KeyboardOpen() const { return m_keyboard.open; }
    /** What a point hits: a letter, digit or ' ' (its character), kKeyDelete, kKeyDone, kKeyCancel or kKeyNone. */
    int KeyboardHitAt(int x, int y) const;
    /** A key press: add the character, or delete the last one. */
    void KeyboardPress(int key);
    const char *KeyboardText() const { return m_keyboard.text; }
    /** Close the keyboard and the presets page under it, back to the board. */
    void CloseKeyboard(SlotBoard &board, int selected);

    /** The preset now loaded, shown in the top bar (index -1: none). */
    void SetPresetName(int index, const char *name);
    /** Full-screen preset name while the preset switch is being tapped (index -1: just the text). */
    void ShowPresetName(int index, int count, const char *name);
    bool PresetNameShown() const { return m_overlay; }
    /** Take the name away and draw the board again. */
    void HidePresetName(SlotBoard &board, int selected);

    /** True if a point is on the CHOOSE PEDALS button (top bar; false while the slider or picker is open). */
    bool ChooseButtonAt(int x, int y) const;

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
    bool DrawArtCard(int position, BaseEffectModule *effect, bool enabled, int ringKnob);
    void DrawKnob(int position, BaseEffectModule *effect, bool enabled, int knob, bool ring, float value);
    void DrawSliderBar();
    void DrawSliderValue();

    Drawn m_drawn[SlotBoard::kSlotCount];
    Slider m_slider;
    struct Picker {
        bool open = false;
        int chosen[SlotBoard::kSlotCount]; // menu indices in the order tapped
        int count = 0;
    };
    void DrawPickerTile(int tile);
    Picker m_picker;
    int m_pickerPrepared = 0; // PreparePickerStep() calls done
    struct Presets {
        bool open = false;
        int current = -1;
    };
    Presets m_presets;
    struct Keyboard {
        bool open = false;
        char text[24] = "";
    };
    void DrawKeyboardText();
    Keyboard m_keyboard;
    bool m_overlay = false; // a preset name covers the screen
    char m_presetName[32] = "";
    int m_cpuShown = -1;
    float m_cpuLast = 0.0f;
};

/** A parameter's current value as 0..1, the inverse of SetParameterAsMagnitude. */
float ParameterMagnitude(BaseEffectModule *effect, int param);

} // namespace bkshepherd
