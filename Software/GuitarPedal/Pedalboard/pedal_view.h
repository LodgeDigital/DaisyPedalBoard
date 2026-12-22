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

    // The presets page lists the saved presets: tap one to load it, or its EDIT button for a page
    // with RENAME, REPLACE (save the board over it) and DELETE.
    static constexpr int kPresetNone = -1;
    static constexpr int kPresetBack = -2;     // BACK: from the edit page to the list, from the list to the board
    static constexpr int kPresetSaveNew = -3;  // list: save the board as a new preset
    static constexpr int kPresetNextPage = -4; // list: the next page of presets
    static constexpr int kPresetRename = -5;   // edit page
    static constexpr int kPresetReplace = -6;  // edit page
    static constexpr int kPresetDelete = -7;   // edit page
    static constexpr int kPresetEdit = 1000;   // list: kPresetEdit + i is preset i's EDIT button
    // The SET LISTS tab works the same way: tap a set list to start it, or EDIT for the page that
    // builds it (presets on the left to tap in, the songs in order on the right).
    static constexpr int kTabPresets = -8;
    static constexpr int kTabSets = -9;
    static constexpr int kSetStop = -10;      // stop the set list that is running
    static constexpr int kSetEarlier = -11;   // set page: move the chosen song one place up
    static constexpr int kSetLater = -12;
    static constexpr int kSetRemove = -13;
    static constexpr int kSetSongPage = -14;  // set page: next page of songs
    static constexpr int kSetPresetPage = -15; // set page: next page of presets
    static constexpr int kSetAdd = 2000;      // set page: kSetAdd + i adds preset i
    static constexpr int kSetSong = 3000;     // set page: kSetSong + i is song i

    /** True if a point is on the PRESETS button (top bar). */
    bool PresetsButtonAt(int x, int y) const;
    bool PresetsOpen() const { return m_presets.open; }
    /** Cover the board with the list of presets; `current` (or -1), the one loaded, is framed. */
    void OpenPresets(SlotBoard &board, int current);
    /** Draw the list or the edit page again (after a change). */
    void DrawPresets();
    void ClosePresets(SlotBoard &board, int selected);
    /** What a point hits: one of the kPreset... values, or a preset index (load it). */
    int PresetsHitAt(int x, int y) const;
    void NextPresetPage();
    /** Show the edit page for a preset, or go back to the list (-1). Closes the keyboard. */
    void EditPreset(int index);
    /** The preset (or, on the SET LISTS tab, set list) being edited, or -1. */
    int EditedPreset() const { return m_presets.editing; }
    /** Which tab is showing: set lists (true) or presets. */
    void ShowSets(bool sets);
    bool SetsShown() const { return m_presets.sets; }
    /** Set page: the song chosen, or -1; choosing one shows the page it is on. */
    int ChosenSong() const { return m_presets.song; }
    void ChooseSong(int song);
    /** Set page: the songs changed; show the page with song `show` on it. Redraws only what differs. */
    void SongsChanged(int show);
    void NextSongPage();
    /** Which preset is loaded has changed (a deletion moves the numbers). */
    void SetCurrentPreset(int index) { m_presets.current = index; }
    /** REPLACE and DELETE need two taps: true on the second; the first turns the button red. */
    bool ConfirmPresetAction(int action);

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
    /** Close the keyboard, back to the presets page it was opened from. */
    void CloseKeyboard();

    /** The preset now loaded, shown in the top bar (index -1: none). */
    void SetPresetName(int index, const char *name);
    /** Full-screen name while the preset switch is being tapped, with a smaller line above (or nullptr). */
    void ShowPresetName(const char *heading, const char *name);
    bool PresetNameShown() const { return m_overlay; }
    /** The end of a set list: stays up until RESTART or EXIT (highlighted: the preset switch does it too). */
    void ShowSetEnd();
    bool SetEndShown() const { return m_overlay && m_setEnd; }
    static constexpr int kSetRestart = -16;
    static constexpr int kSetExit = -17;
    /** kSetRestart, kSetExit or kPresetNone. */
    int SetEndHitAt(int x, int y) const;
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
        int page = 0;
        int editing = -1;            // the preset on the edit page, -1 = the list is showing
        int confirm = kPresetNone;   // REPLACE or DELETE tapped once
        bool sets = false;           // the SET LISTS tab
        int addPage = 0, songPage = 0, song = -1;
        uint32_t shown[13] = {};     // set page: what each song tile, button and the heading show now
    };
    void DrawTabs();
    void DrawSetList();
    void DrawSetEdit();
    void DrawSetSongs(bool all);
    void DrawPresetList();
    void DrawPresetEdit();
    Presets m_presets;
    struct Keyboard {
        bool open = false;
        char text[24] = "";
    };
    void DrawKeyboardText();
    Keyboard m_keyboard;
    bool m_overlay = false; // a preset name (or the end of a set list) covers the screen
    bool m_setEnd = false;  // it is the end of a set list
    char m_presetName[32] = "";
    int m_cpuShown = -1;
    float m_cpuLast = 0.0f;
};

/** A parameter's current value as 0..1, the inverse of SetParameterAsMagnitude. */
float ParameterMagnitude(BaseEffectModule *effect, int param);

} // namespace bkshepherd
