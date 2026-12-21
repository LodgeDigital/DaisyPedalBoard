// Five-slot pedalboard application (build with: make -j8 PEDALBOARD=1).
//
// Five footswitches toggle five effects in a row, and the jog wheel selects and re-orders them.
// The screen shows the five slots (PedalView), a stand-in until the touchscreen UI is written.
//
// Effects run at their default settings for now, since this hardware has no knobs and there is no
// display to edit them on yet. Nothing is saved across power cycles yet either.

#include "../Effect-Modules/boost_module.h"
#include "../Effect-Modules/chorus_module.h"
#include "../Effect-Modules/compressor_module.h"
#include "../Effect-Modules/delay_module.h"
#include "../Effect-Modules/metal_module.h"
#include "../Effect-Modules/flanger_module.h"
#include "../Effect-Modules/phaser_module.h"
#include "../Effect-Modules/overdrive_module.h"
#include "../Effect-Modules/reverb_module.h"
#include "../Hardware-Modules/guitar_pedal_board.h"
#include "util/CpuLoadMeter.h"
#include "jog_navigator.h"
#include <atomic>
#include "effect_menu.h"
#include "pedal_view.h"
#include "preset_store.h"
#include "screen.h"
#include "slot_board.h"

using namespace daisy;
using namespace bkshepherd;

// Build with PEDALBOARD_SHOW_CPU=0 (make ... SHOWCPU=0) to leave the CPU readout off the screen.
#ifndef PEDALBOARD_SHOW_CPU
#define PEDALBOARD_SHOW_CPU 1
#endif

#ifndef PEDALBOARD_LINEUP
#define PEDALBOARD_LINEUP 0
#endif

// Same placement trick as upstream's guitar_pedal.cpp: keep the hardware object out of DTCMRAM.
#define TEXT_SECTION __attribute__((section(".text")))
GuitarPedalBoard TEXT_SECTION hardware;

SlotBoard board;
JogNavigator jog;

// Measures how much of each audio block's time the processing uses (1.0 = no time left).
CpuLoadMeter cpuLoad;

// Effects the pedalboard starts with, left to right. DelayModule and ReverbModule can only exist
// once (see Effect-Modules/effect_chain.cpp), which the board already enforces.
static BaseEffectModule *startingEffects[SlotBoard::kSlotCount];

// Taps on the screen are seen in the main loop, but SlotBoard::ToggleSlot() must run in the audio
// callback, so the main loop sets bit N here and the callback toggles position N.
static std::atomic<uint8_t> pendingTouchToggles{0};

// Knob changes from the screen, also applied in the audio callback so an effect never sees a
// parameter change halfway through processing a block. Single producer (main loop), single consumer.
struct ParamChange {
    BaseEffectModule *effect;
    int param;
    float magnitude;
    bool isRaw;   // a saved value from a preset (exact), not a 0..1 knob position
    uint32_t raw;
};
static constexpr uint32_t kParamQueueSize = 128; // room for a whole preset (5 pedals x up to 16 values)
static ParamChange paramQueue[kParamQueueSize];
static std::atomic<uint32_t> paramHead{0}, paramTail{0};

static void QueueParamChange(BaseEffectModule *effect, int param, float magnitude) {
    const uint32_t head = paramHead.load(std::memory_order_relaxed);
    if (head - paramTail.load(std::memory_order_acquire) >= kParamQueueSize) {
        return; // full: drop it, the next movement sends a newer value anyway
    }
    paramQueue[head % kParamQueueSize] = {effect, param, magnitude, false, 0};
    paramHead.store(head + 1, std::memory_order_release);
}

static void QueueRawParam(BaseEffectModule *effect, int param, uint32_t raw) {
    const uint32_t head = paramHead.load(std::memory_order_relaxed);
    if (head - paramTail.load(std::memory_order_acquire) >= kParamQueueSize) {
        return;
    }
    paramQueue[head % kParamQueueSize] = {effect, param, 0.0f, true, raw};
    paramHead.store(head + 1, std::memory_order_release);
}

// Preset switch (Seed D0, pin 1, to ground like the footswitches): read in the callback, timed in the main loop.
static Switch presetSwitch;
static std::atomic<bool> presetDown{false};

// While the knob slider or the pedal picker is open, the jog wheel works the screen instead of moving
// the selection: the callback passes its clicks and presses to the main loop.
static std::atomic<bool> jogToScreen{false};
static std::atomic<int> screenJogSteps{0};
static std::atomic<bool> screenJogPressed{false};

static void AudioCallback(AudioHandle::InputBuffer in, AudioHandle::OutputBuffer out, size_t size) {
    cpuLoad.OnBlockStart();
    hardware.ProcessDigitalControls();
    presetSwitch.Debounce();
    presetDown.store(presetSwitch.Pressed(), std::memory_order_relaxed);

    // Footswitch N toggles the effect that is currently in position N; so does a tap on its box.
    const uint8_t touchToggles = pendingTouchToggles.exchange(0);
    for (int i = 0; i < GuitarPedalBoard::kFootswitchCount; i++) {
        if (hardware.switches[i].RisingEdge() || (touchToggles & (1 << i))) {
            board.ToggleSlot(i);
        }
    }

    // Knob changes from the screen.
    uint32_t tail = paramTail.load(std::memory_order_relaxed);
    const uint32_t head = paramHead.load(std::memory_order_acquire);
    while (tail != head) {
        const ParamChange &change = paramQueue[tail % kParamQueueSize];
        if (change.isRaw) {
            change.effect->SetParameterRaw(change.param, change.raw);
        } else {
            change.effect->SetParameterAsMagnitude(change.param, change.magnitude);
        }
        tail++;
    }
    paramTail.store(tail, std::memory_order_release);

    // Jog wheel: turn to select, press and turn to carry the selected effect along the row.
    // With the knob slider or the picker open, the screen gets the turns and presses instead.
    Encoder &wheel = hardware.encoders[GuitarPedalBoard::kJogWheelIndex];
    if (jogToScreen.load(std::memory_order_relaxed)) {
        screenJogSteps.fetch_add(wheel.Increment());
        if (wheel.RisingEdge()) {
            screenJogPressed.store(true);
        }
        jog.Update(0, false, size, board);
    } else {
        jog.Update(wheel.Increment(), wheel.Pressed(), size, board);
    }

    // The guitar comes in on the left input and goes to both outputs.
    for (size_t i = 0; i < size; i++) {
        float left;
        float right;
        board.Process(in[0][i], in[0][i], left, right);
        out[0][i] = left;
        out[1][i] = right;
    }

    for (int i = 0; i < GuitarPedalBoard::kLedCount; i++) {
        hardware.SetLed(i, jog.LedLevel(i, board.GetLedBrightness(i)));
    }
    hardware.UpdateLeds();
    cpuLoad.OnBlockEnd();
}

int main(void) {
    const size_t blockSize = 48;
    const bool boost = true; // 480 MHz instead of 400 MHz

    hardware.Init(blockSize, boost);
    presetSwitch.Init(seed::D0, 0.f, Switch::TYPE_MOMENTARY, Switch::POLARITY_INVERTED); // to ground, internal pull-up
    const float sampleRate = hardware.AudioSampleRate();

    // Which five effects the board starts with. Build with `make PEDALBOARD=1 LINEUP=1` (or 2) for another lineup.
    //   0: Compressor, Overdrive, Chorus, Delay, Reverb          (the default)
    //   1: Overdrive, Boost, Chorus, Delay, Reverb               (boost after the drive, for solos)
    //   3: Phaser, Flanger, Chorus, Metal, Reverb                (modulation comparison)
    //   2: Overdrive, Metal, Chorus, Delay, Reverb               (Metal Zone style test: the overdrive tightens, then metal)
    // Every effect in the menu is created and initialised once; the lineup picks five of them.
    effect_menu::Init(sampleRate);
#if PEDALBOARD_LINEUP == 5
    startingEffects[0] = effect_menu::Find("Overdrive");
    startingEffects[1] = effect_menu::Find("Boost");
    startingEffects[2] = effect_menu::Find("Chorus");
    startingEffects[3] = effect_menu::Find("Reverb");
    startingEffects[4] = effect_menu::Find("Delay");
#elif PEDALBOARD_LINEUP == 4
    startingEffects[0] = effect_menu::Find("Comp");
    startingEffects[1] = effect_menu::Find("Overdrive");
    startingEffects[2] = effect_menu::Find("Boost");
    startingEffects[3] = effect_menu::Find("Delay");
    startingEffects[4] = effect_menu::Find("Reverb");
#elif PEDALBOARD_LINEUP == 3
    startingEffects[0] = effect_menu::Find("Phaser");
    startingEffects[1] = effect_menu::Find("Flanger");
    startingEffects[2] = effect_menu::Find("Chorus");
    startingEffects[3] = effect_menu::Find("Metal");
    startingEffects[4] = effect_menu::Find("Reverb");
#elif PEDALBOARD_LINEUP == 2
    startingEffects[0] = effect_menu::Find("Overdrive");
    startingEffects[1] = effect_menu::Find("Metal");
    startingEffects[2] = effect_menu::Find("Chorus");
    startingEffects[3] = effect_menu::Find("Delay");
    startingEffects[4] = effect_menu::Find("Reverb");
#elif PEDALBOARD_LINEUP == 1
    startingEffects[0] = effect_menu::Find("Overdrive");
    startingEffects[1] = effect_menu::Find("Boost");
    startingEffects[2] = effect_menu::Find("Chorus");
    startingEffects[3] = effect_menu::Find("Delay");
    startingEffects[4] = effect_menu::Find("Reverb");
#else
    startingEffects[0] = effect_menu::Find("Comp");
    startingEffects[1] = effect_menu::Find("Overdrive");
    startingEffects[2] = effect_menu::Find("Chorus");
    startingEffects[3] = effect_menu::Find("Delay");
    startingEffects[4] = effect_menu::Find("Reverb");
#endif


#if PEDALBOARD_LINEUP == 5
    // Lenny style (SRV: clean Strat, a touch of push, slow swirl like a Vibratone, big spring-ish reverb).
    startingEffects[0]->SetParameterAsMagnitude(OverdriveModule::DRIVE, 0.2f);       // just a nudge of warmth
    startingEffects[0]->SetParameterAsMagnitude(OverdriveModule::LEVEL, 0.4f);
    startingEffects[1]->SetParameterAsMagnitude(BoostModule::GAIN, 0.45f);           // lift for the solo
    startingEffects[2]->SetParameterAsMagnitude(ChorusModule::WET, 0.5f);            // slow, soft swirl (stands in for the Vibratone)
    startingEffects[2]->SetParameterAsMagnitude(ChorusModule::LFO_FREQ, 0.1f);
    startingEffects[2]->SetParameterAsMagnitude(ChorusModule::LFO_DEPTH, 0.5f);
    startingEffects[2]->SetParameterAsMagnitude(ChorusModule::FEEDBACK, 0.15f);
    startingEffects[3]->SetParameterAsMagnitude(ReverbModule::TIME, 0.45f);
    startingEffects[3]->SetParameterAsMagnitude(ReverbModule::MIX, 0.25f);
    startingEffects[4]->SetParameterAsMagnitude(DelayModule::D_FEEDBACK, 0.25f);     // spare slot: a faint echo if wanted
    startingEffects[4]->SetParameterAsMagnitude(DelayModule::DELAY_MIX, 0.2f);
#elif PEDALBOARD_LINEUP == 4
    // Parisienne Walkways style (a long, singing, sustained lead). Levels are 0..1, set by ear on the bench.
    startingEffects[0]->SetParameterAsMagnitude(CompressorModule::RATIO, 0.6f);      // some squash for sustain
    startingEffects[1]->SetParameterAsMagnitude(OverdriveModule::DRIVE, 0.55f);      // crunch, not fuzz
    startingEffects[1]->SetParameterAsMagnitude(OverdriveModule::LEVEL, 0.35f);
    startingEffects[2]->SetParameterAsMagnitude(BoostModule::GAIN, 0.6f);            // lift for the big held notes
    startingEffects[3]->SetParameterAsMagnitude(DelayModule::D_FEEDBACK, 0.3f);      // a couple of soft repeats
    startingEffects[3]->SetParameterAsMagnitude(DelayModule::DELAY_MIX, 0.25f);
    startingEffects[4]->SetParameterAsMagnitude(ReverbModule::TIME, 0.6f);           // roomy, behind the note
    startingEffects[4]->SetParameterAsMagnitude(ReverbModule::MIX, 0.3f);
#endif

    // Heavy effects (none in the menu at the moment) run on their own: while one is on, the others are faded out and skipped.
    for (int i = 0; i < effect_menu::Count(); i++) {
        if (effect_menu::IsStandalone(effect_menu::Get(i))) {
            board.SetStandalone(effect_menu::Get(i));
        }
    }

    // Everything starts switched off, so powering up gives a clean sound.
    board.Init(sampleRate, hardware.SupportsStereo(), startingEffects, 0);
    board.SetTempo(120);
    jog.Init(sampleRate);
    board.BeginFadeIn(0.15f); // hide any power-up thump while the codec and analogue stage settle

    // CPU load report over USB serial (does not wait for a terminal to be open).
    hardware.seed.StartLog(false);
    cpuLoad.Init(sampleRate, blockSize);

    hardware.StartAudio(AudioCallback);

    // Main loop: the screen. The audio runs in its callback, so slow SPI drawing here cannot glitch it.
    // The screen has its own power feed, so it may not be ready when the Seed starts: keep retrying.
    // Twice a second, print the audio CPU load in tenths of a percent (500 = 50.0%) over USB serial.
    // Over 800 means little headroom; at 1000 the audio will crackle or drop out.
    PedalView view;
    view.SetPictureStore(&hardware.seed.qspi); // pictures are saved in flash and drawn only once
    preset_store::Init(&hardware.seed.qspi);

    // Presets. The preset switch: tap = next preset (its name fills the screen at once; keep tapping
    // to skip on); 1 s after the last tap the sound changes and the pedals come back. Hold 1 s = back
    // one. (Hold 4 s = tuner, coming next.) Each timing is one constant, to tune after Eli tries it.
    constexpr uint32_t kPresetSettleMs = 1000;
    constexpr uint32_t kPresetBackHoldMs = 1000;
    constexpr uint32_t kNoPresetsShowMs = 1500;
    int currentPreset = -1, pendingPreset = -1;
    bool presetWasDown = false, presetHoldUsed = false;
    uint32_t presetDownAt = 0, lastPresetStep = 0, overlayHideAt = 0;
    auto applyPreset = [&](int index) {
        const preset_store::Preset *p = preset_store::Get(index);
        if (p == nullptr) {
            return;
        }
        BaseEffectModule *lineup[SlotBoard::kSlotCount];
        preset_store::Lineup(*p, lineup);
        for (int i = 0; i < SlotBoard::kSlotCount; i++) {
            if (lineup[i] == nullptr) {
                continue;
            }
            const int count = p->paramCount[i] < lineup[i]->GetParameterCount() ? p->paramCount[i] : lineup[i]->GetParameterCount();
            for (int k = 0; k < count; k++) {
                QueueRawParam(lineup[i], k, p->raw[i][k]);
            }
        }
        board.RequestPreset(lineup, p->enabledMask);
        currentPreset = index;
        view.SetPresetName(index, p->name);
    };
    uint32_t lastScreenTry = 0;
    uint32_t lastCpu = System::GetNow();
    [[maybe_unused]] uint32_t lastCpuDrawn = 0;
    bool screenTried = false;
    // Touch:
    //  - tap a knob: the slider bar opens across the top for that knob (drag the track, tap - / +,
    //    or turn the jog wheel; DONE, a jog press or 5 s without a change closes it);
    //  - tap a card from the name band down: switch that pedal on or off, like its footswitch;
    //  - tap CHOOSE PEDALS (top bar): the pedal picker covers the screen with the board's pedals already
    //    numbered; tap pedals to choose up to five (numbered in the order tapped, tap again to drop one),
    //    RESET drops them all. DONE puts them on the board in that order, fewer than five spread out with
    //    gaps (pedals already on keep their on/off state, new ones start off); CANCEL or a jog press
    //    leaves the board as it was;
    //  - touch one card and lift off over another: move that pedal there (the others slide along).
    // The panel is read only after it signals new data, plus every 25 ms while a finger is down.
    // If the panel stops answering (I2C errors), touch is restarted rather than left dead.
    enum class TouchTarget { None, Card, Knob, Track, SliderButton, Picker, Choose, Presets, PresetsButton, Keyboard };
    uint32_t lastTouchPoll = 0;
    uint32_t lastTouchReport = 0;
    uint32_t lastTouchCheck = 0;
    uint32_t lastTouchRestart = 0;
    int touchFailures = 0;
    TouchTarget touchTarget = TouchTarget::None;
    int touchStartSlot = -1, touchStartKnob = -1, touchStartPick = PedalView::kPickNone, touchStartPreset = PedalView::kPresetNone;
    int touchStartKey = PedalView::kKeyNone;
    int namingPreset = -1; // the preset the keyboard is naming
    int touchLastX = 0, touchLastY = 0;
    int touchStartX = 0, touchStartY = 0;
    bool touchMoved = false; // moved more than a wobble since it went down
    bool fingerDown = false;
    uint32_t lastSliderUse = 0;
    constexpr uint32_t kSliderIdleCloseMs = 5000;

    auto sendSliderValue = [&](float value) {
        QueueParamChange(view.SliderEffect(), view.SliderParam(), value);
        lastSliderUse = System::GetNow();
    };
    auto jogSelection = [&]() { return jog.IsAwake() ? jog.Selected() : -1; };

    while (1) {
        const uint32_t now = System::GetNow();
        if (!screen::Ready() && (!screenTried || now - lastScreenTry > 2000)) {
            screenTried = true;
            if (screen::Init()) {
                hardware.seed.PrintLine("screen ready");
                view.ForgetPicker();
                view.ForgetArt();
                view.DrawAll(board, jogSelection(), cpuLoad.GetAvgCpuLoad());
                hardware.seed.PrintLine(screen::TouchStart() ? "touch ready" : "touch not answering");
            } else {
                hardware.seed.PrintLine("screen not answering (powered?), retrying");
            }
            lastScreenTry = System::GetNow();
        }

        // Every 5 s with no finger down, look once for a report the panel flagged but whose pulse was
        // missed: the GT911 sends no more pulses until a ready report is read and cleared.
        bool touchCheck = false;
        if (screen::Ready() && !fingerDown && now - lastTouchCheck >= 5000) {
            lastTouchCheck = now;
            touchCheck = true;
        }
        const bool touchEvent = screen::Ready() && screen::TouchEvent();
        if (touchEvent || touchCheck || (fingerDown && now - lastTouchPoll >= 25)) {
            lastTouchPoll = now;
            int x = 0, y = 0;
            int fingers = screen::ReadTouch(x, y);
            if (fingers == -1) {
                // The panel didn't answer. A few in a row: restart it (reset, I2C and interrupt set up again).
                touchFailures++;
                if (touchFailures >= 3 && now - lastTouchRestart > 1000) {
                    lastTouchRestart = now;
                    hardware.seed.PrintLine(screen::TouchStart() ? "touch restarted" : "touch restart failed");
                    touchFailures = 0;
                }
            } else {
                touchFailures = 0;
            }
            if (fingers > 0) {
                if (!fingerDown) {
                    // Finger down: decide what it is aimed at.
                    fingerDown = true;
                    touchMoved = false;
                    touchStartX = x;
                    touchStartY = y;
                    touchStartSlot = -1;
                    touchStartKnob = -1;
                    touchStartPick = PedalView::kPickNone;
                    if (view.PresetNameShown()) {
                        touchTarget = TouchTarget::None; // a preset name covers the screen: touch waits
                    } else if (view.KeyboardOpen()) {
                        touchTarget = TouchTarget::Keyboard;
                        touchStartKey = view.KeyboardHitAt(x, y);
                    } else if (view.PresetsOpen()) {
                        touchTarget = TouchTarget::Presets;
                        touchStartPreset = view.PresetsHitAt(x, y);
                    } else if (view.PickerOpen()) {
                        touchTarget = TouchTarget::Picker;
                        touchStartPick = view.PickerHitAt(x, y);
                    } else {
                        touchStartSlot = PedalView::SlotAt(x, y);
                        touchStartKnob = view.KnobAt(board, touchStartSlot, x, y);
                        const PedalView::SliderHit hit = view.SliderHitAt(x, y);
                        if (view.ChooseButtonAt(x, y)) {
                            touchTarget = TouchTarget::Choose;
                        } else if (view.PresetsButtonAt(x, y)) {
                            touchTarget = TouchTarget::PresetsButton;
                        } else if (hit == PedalView::SliderHit::Track) {
                            touchTarget = TouchTarget::Track;
                        } else if (hit != PedalView::SliderHit::None) {
                            touchTarget = TouchTarget::SliderButton;
                        } else if (touchStartKnob >= 0) {
                            touchTarget = TouchTarget::Knob;
                        } else if (touchStartSlot >= 0) {
                            touchTarget = TouchTarget::Card;
                        } else {
                            touchTarget = TouchTarget::None;
                        }
                    }
                }
                const int dx = x - touchStartX, dy = y - touchStartY;
                if (dx * dx + dy * dy > 25 * 25) {
                    touchMoved = true;
                }
                if (touchTarget == TouchTarget::Track && view.SliderOpen()) {
                    const float value = view.TrackValueAt(x);
                    if (value != view.SliderValue()) {
                        sendSliderValue(view.SetSliderValue(value));
                    }
                    lastSliderUse = now;
                }
                touchLastX = x;
                touchLastY = y;
            } else if (fingers < 0 && fingerDown && now - lastTouchReport > 300) {
                // No report (or no answer) for a while with a finger supposedly down: treat it as lifted.
                fingers = 0;
            }
            if (fingers > 0) {
                lastTouchReport = now;
            }
            if (fingers == 0 && fingerDown) {
                // Finger up: act on taps and drags.
                fingerDown = false;
                const int endSlot = PedalView::SlotAt(touchLastX, touchLastY);
                switch (touchTarget) {
                case TouchTarget::Picker: {
                    // Lifted on the same thing it went down on.
                    const int pick = view.PickerHitAt(touchLastX, touchLastY);
                    if (pick == touchStartPick) {
                        if (pick == PedalView::kPickDone) {
                            BaseEffectModule *lineup[SlotBoard::kSlotCount];
                            view.PickerLineup(lineup);
                            board.RequestLineup(lineup);
                            view.ClosePicker(board, jogSelection());
                        } else if (pick == PedalView::kPickCancel) {
                            view.ClosePicker(board, jogSelection());
                        } else if (pick == PedalView::kPickReset) {
                            view.PickerClear();
                        } else if (pick >= 0) {
                            view.PickerToggle(pick);
                        }
                    }
                    break;
                }
                case TouchTarget::Presets: {
                    const int hit = view.PresetsHitAt(touchLastX, touchLastY);
                    if (hit == touchStartPreset) {
                        if (hit == PedalView::kPresetCancel) {
                            view.ClosePresets(board, jogSelection());
                        } else if (hit == PedalView::kPresetSaveNew || hit == PedalView::kPresetUpdate) {
                            const int index = hit == PedalView::kPresetUpdate ? currentPreset : preset_store::Count();
                            char name[preset_store::kNameLength + 4];
                            const preset_store::Preset *old = preset_store::Get(index);
                            if (old != nullptr) {
                                snprintf(name, sizeof(name), "%s", old->name);
                            } else {
                                snprintf(name, sizeof(name), "Preset %d", index + 1); // renaming comes with the keyboard
                            }
                            const int saved = preset_store::Save(index, board, name);
                            if (saved >= 0) {
                                currentPreset = saved;
                                view.SetPresetName(saved, name);
                            }
                            if (saved >= 0 && hit == PedalView::kPresetSaveNew) {
                                namingPreset = saved; // a new one: name it straight away
                                view.OpenKeyboard("");
                            } else {
                                view.ClosePresets(board, jogSelection());
                            }
                        } else if (hit == PedalView::kPresetRename) {
                            const preset_store::Preset *p = preset_store::Get(currentPreset);
                            if (p != nullptr) {
                                namingPreset = currentPreset;
                                view.OpenKeyboard(p->name);
                            }
                        } else if (hit >= 0) {
                            applyPreset(hit);
                            view.ClosePresets(board, jogSelection());
                        }
                    }
                    break;
                }
                case TouchTarget::Keyboard: {
                    const int key = view.KeyboardHitAt(touchLastX, touchLastY);
                    if (key == touchStartKey) {
                        if (key == PedalView::kKeyDone) {
                            // An empty name keeps the one it had ("Preset n" for a new one).
                            if (view.KeyboardText()[0] != 0 && preset_store::Rename(namingPreset, view.KeyboardText())) {
                                if (namingPreset == currentPreset) {
                                    view.SetPresetName(currentPreset, view.KeyboardText());
                                }
                            }
                            view.CloseKeyboard(board, jogSelection());
                        } else if (key == PedalView::kKeyCancel) {
                            view.CloseKeyboard(board, jogSelection());
                        } else if (key != PedalView::kKeyNone) {
                            view.KeyboardPress(key);
                        }
                    }
                    break;
                }
                case TouchTarget::PresetsButton:
                    if (view.PresetsButtonAt(touchLastX, touchLastY)) {
                        view.OpenPresets(board, currentPreset);
                    }
                    break;
                case TouchTarget::Choose:
                    if (view.ChooseButtonAt(touchLastX, touchLastY)) {
                        view.OpenPicker(board);
                    }
                    break;
                case TouchTarget::SliderButton:
                    switch (view.SliderHitAt(touchLastX, touchLastY)) {
                    case PedalView::SliderHit::Minus:
                        sendSliderValue(view.StepSlider(-1));
                        break;
                    case PedalView::SliderHit::Plus:
                        sendSliderValue(view.StepSlider(+1));
                        break;
                    case PedalView::SliderHit::Done:
                        view.CloseSlider();
                        break;
                    default:
                        break;
                    }
                    break;
                case TouchTarget::Knob:
                case TouchTarget::Card:
                    if (endSlot == touchStartSlot && !touchMoved) {
                        if (touchTarget == TouchTarget::Knob) {
                            view.OpenSlider(board, touchStartSlot, touchStartKnob);
                            lastSliderUse = now;
                        } else if (PedalView::IsSwitchArea(touchLastY)) {
                            pendingTouchToggles.fetch_or((uint8_t)(1 << touchStartSlot));
                        }
                    } else if (endSlot >= 0 && endSlot != touchStartSlot) {
                        board.RequestMove(touchStartSlot, endSlot);
                    }
                    break;
                default:
                    break;
                }
                touchTarget = TouchTarget::None;
            }
        }

        // The jog wheel belongs to the screen while the slider or the picker is open (the audio callback
        // then hands over its clicks). Clockwise turns up; the wheel's counts run the other way
        // (see Test log), hence the minus. A press closes the slider or cancels the picker.
        jogToScreen.store(view.SliderOpen() || view.PickerOpen());
        const int jogSteps = screenJogSteps.exchange(0);
        const bool jogPressed = screenJogPressed.exchange(false);
        if (view.PickerOpen()) {
            if (jogPressed) {
                view.ClosePicker(board, jogSelection());
            }
        } else if (view.PresetsOpen()) {
            if (jogPressed) {
                view.ClosePresets(board, jogSelection());
            }
        } else if (view.SliderOpen()) {
            if (jogSteps != 0) {
                const int direction = jogSteps > 0 ? -1 : 1;
                for (int i = 0; i < (jogSteps > 0 ? jogSteps : -jogSteps); i++) {
                    view.StepSlider(direction, 0.01f);
                }
                sendSliderValue(view.SliderValue());
            }
            if (jogPressed || (!fingerDown && now - lastSliderUse > kSliderIdleCloseMs)) {
                view.CloseSlider();
            }
        }

        // Preset switch.
        const bool presetIsDown = presetDown.load(std::memory_order_relaxed);
        const int presetCount = preset_store::Count();
        auto stepPreset = [&](int step) {
            if (presetCount == 0) {
                view.ShowPresetName(-1, 0, "No presets yet");
                overlayHideAt = now + kNoPresetsShowMs;
                return;
            }
            const int from = pendingPreset >= 0 ? pendingPreset : currentPreset;
            pendingPreset = from < 0 ? (step > 0 ? 0 : presetCount - 1) : (from + step + presetCount) % presetCount;
            lastPresetStep = now;
            if (view.PickerOpen()) {
                view.ClosePicker(board, jogSelection());
            }
            if (view.PresetsOpen()) {
                view.ClosePresets(board, jogSelection());
            }
            view.CloseSlider();
            const preset_store::Preset *p = preset_store::Get(pendingPreset);
            view.ShowPresetName(pendingPreset, presetCount, p != nullptr ? p->name : "?");
        };
        if (screen::Ready()) {
            if (presetIsDown && !presetWasDown) {
                presetDownAt = now;
                presetHoldUsed = false;
            }
            if (presetIsDown && !presetHoldUsed && now - presetDownAt >= kPresetBackHoldMs) {
                presetHoldUsed = true; // short hold: back one
                stepPreset(-1);
            }
            if (!presetIsDown && presetWasDown && !presetHoldUsed) {
                stepPreset(+1); // tap: next
            }
            if (pendingPreset >= 0 && !presetIsDown && now - lastPresetStep >= kPresetSettleMs) {
                applyPreset(pendingPreset);
                pendingPreset = -1;
                view.HidePresetName(board, jogSelection());
            }
            if (pendingPreset < 0 && overlayHideAt != 0 && (int32_t)(now - overlayHideAt) >= 0) {
                overlayHideAt = 0;
                view.HidePresetName(board, jogSelection());
            }
        }
        presetWasDown = presetIsDown;

        if (screen::Ready()) {
            view.Update(board, jogSelection());
            // While nothing is being touched, draw the picker ahead of time, one piece per pass.
            // Then the other pedals' pictures, one at a time (about a second each, so only after two
            // seconds with no finger on the screen; the audio is never held up).
            if (!fingerDown && !view.PickerOpen() && !view.PresetsOpen() && !view.PresetNameShown() && !view.PreparePickerStep() && !view.SliderOpen() &&
                now - lastTouchReport >= 2000) {
                view.PrepareArtStep();
            }
        }
        if (now - lastCpu >= 500) {
            lastCpu = now;
            const float avgLoad = cpuLoad.GetAvgCpuLoad();
            const int avg = (int)(avgLoad * 1000.0f);
            const int max = (int)(cpuLoad.GetMaxCpuLoad() * 1000.0f);
            hardware.seed.PrintLine("cpu avg %d.%d%% max %d.%d%%", avg / 10, avg % 10, max / 10, max % 10);
#if PEDALBOARD_SHOW_CPU
            if (screen::Ready() && now - lastCpuDrawn >= 2000) { // redraws at most every 2 s, and only on a change
                lastCpuDrawn = now;
                view.DrawCpu(avgLoad);
            }
#endif
        }
        hardware.DelayMs(5);
    }
}
