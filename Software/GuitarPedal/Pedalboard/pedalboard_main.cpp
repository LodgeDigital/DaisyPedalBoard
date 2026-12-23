// Five-slot pedalboard application (build with: make -j8 PEDALBOARD=1).
//
// Five footswitches toggle the effects in the five slots, and two more step back and forward through
// the presets. Everything else is done on the touchscreen (PedalView).

#include "../Effect-Modules/wah_module.h"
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
#include <atomic>
#include <new>
#include "effect_menu.h"
#include "expression_pedal.h"
#include "pedal_view.h"
#include "last_preset.h"
#include "preset_store.h"
#include "preset_switches.h"
#include "set_store.h"
#include "settings_store.h"
#include "screen.h"
#include "slot_board.h"
#include "splash.h"
#include "tuner.h"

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

// Preset switches, to ground like the footswitches: back one (left of the screen, Seed D23, pin 30) and
// forward one (right of the screen, Seed D0, pin 1). Holding either opens the tuner. Read and timed in the
// callback, acted on in the main loop.
static constexpr uint32_t kTunerHoldMs = 3000;
static Switch backSwitch, forwardSwitch;
static PresetSwitches presetPresses(kTunerHoldMs);

// Foot pedal, on Seed D21 (pin 28). It moves the wah straight from the callback; the wah's knob on the screen catches
// up when it comes to rest, so that the screen isn't redrawn all the time while playing.
static ExpressionPedal footPedal;
static WahModule *wah = nullptr;

// Tuner. While it is open the pedal is silent, faded out and in so it doesn't click. The guitar is kept
// from the pedals too, so nothing played while tuning comes back later as an echo.
constinit static Tuner DSY_SDRAM_BSS tuner; // constinit: nothing may write to the SDRAM before it is started
static std::atomic<bool> tunerOpen{false};
static float muteGain = 1.0f; // audio callback only

static constexpr float kMuteStep = 1.0f / (0.02f * 48000.0f); // 20 ms

static std::atomic<int> screenFault{0}; // 1 to 4 while the screen fails to start (screen::Fault)

static void AudioCallback(AudioHandle::InputBuffer in, AudioHandle::OutputBuffer out, size_t size) {
    cpuLoad.OnBlockStart();
    hardware.ProcessDigitalControls();
    backSwitch.Debounce();
    forwardSwitch.Debounce();
    presetPresses.Update(backSwitch.Pressed(), forwardSwitch.Pressed(), System::GetNow());

    if (footPedal.Update(hardware.seed.adc.GetFloat(0), System::GetNow()) && wah != nullptr) {
        wah->SetFoot(footPedal.Position());
    }
    const bool rocked = footPedal.Rocked(), parked = footPedal.Parked();
    if (rocked || parked) { // the wah comes on under the foot, and goes off when left at the heel
        const int slot = wah != nullptr && wah->FootSwitches() && !tunerOpen.load() ? board.FindEffect(wah) : -1;
        if (slot >= 0 && board.IsEnabled(slot) != rocked) {
            board.ToggleSlot(slot);
        }
    }

    // Footswitch N toggles the effect that is currently in position N; so does a tap on its box.
    // Not while tuning: with no sound, a switch caught by accident would go unnoticed.
    const bool tuning = tunerOpen.load(std::memory_order_relaxed);
    const uint8_t touchToggles = pendingTouchToggles.exchange(0);
    for (int i = 0; i < GuitarPedalBoard::kFootswitchCount; i++) {
        if ((hardware.switches[i].RisingEdge() || (touchToggles & (1 << i))) && !tuning) {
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

    // The guitar comes in on the left input and goes to both outputs.
    for (size_t i = 0; i < size; i++) {
        float left;
        float right;
        if (tuning) {
            tuner.Write(in[0][i]);
        }
        const float target = tuning ? 0.0f : 1.0f;
        muteGain += muteGain < target ? kMuteStep : (muteGain > target ? -kMuteStep : 0.0f);
        muteGain = muteGain < 0.0f ? 0.0f : (muteGain > 1.0f ? 1.0f : muteGain);
        board.Process(in[0][i] * muteGain, in[0][i] * muteGain, left, right);
        out[0][i] = left * muteGain;
        out[1][i] = right * muteGain;
    }

    for (int i = 0; i < GuitarPedalBoard::kLedCount; i++) {
        hardware.SetLed(i, board.GetLedBrightness(i));
    }
    const int fault = screenFault.load(std::memory_order_relaxed);
    if (fault > 0 && System::GetNow() % 500 < 250) { // the screen won't start: which light blinks says why
        hardware.SetLed(fault - 1, board.GetLedBrightness(fault - 1) > 0.5f ? 0.0f : 1.0f);
    }
    hardware.UpdateLeds();
    cpuLoad.OnBlockEnd();
}

// Restart into the Daisy bootloader, waiting for new firmware over the Seed's USB for as long as it takes: the
// same as tapping RESET and then BOOT. (System::BootloaderMode::STM would be the chip's own one, which
// can't take our .bin.) Taking the power off and on again leaves it.
static void WaitForNewFirmware() {
    hardware.seed.StopAudio();
    for (int blink = 0; blink < 6; blink++) { // the pedal's lights blink three times
        for (int ms = 0; ms < 150; ms++) {
            for (int i = 0; i < GuitarPedalBoard::kLedCount; i++) {
                hardware.SetLed(i, blink % 2 == 0 ? 1.0f : 0.0f);
            }
            hardware.UpdateLeds();
            System::Delay(1);
        }
    }
    System::ResetToBootloader(System::BootloaderMode::DAISY_INFINITE_TIMEOUT);
}

// Both preset switches held down while the power comes on.
static bool BothPresetSwitchesHeld() {
    for (int i = 0; i < 20; i++) {
        System::Delay(5);
        backSwitch.Debounce();
        forwardSwitch.Debounce();
    }
    return backSwitch.Pressed() && forwardSwitch.Pressed();
}

int main(void) {
    const size_t blockSize = 48;
    const bool boost = true; // 480 MHz instead of 400 MHz

    hardware.Init(blockSize, boost);
    screen::HoldOff(); // until there is something to show
    // To ground, with the Seed's internal pull-ups.
    backSwitch.Init(seed::D23, 0.f, Switch::TYPE_MOMENTARY, Switch::POLARITY_INVERTED);
    forwardSwitch.Init(seed::D0, 0.f, Switch::TYPE_MOMENTARY, Switch::POLARITY_INVERTED);
    // Before anything else is set up, so that firmware with a fault later on, or a dead screen, can still be
    // replaced without opening the case.
    if (BothPresetSwitchesHeld()) {
        WaitForNewFirmware();
    }
    const float sampleRate = hardware.AudioSampleRate();
    // (Memory in the SDRAM isn't set up by itself, so the tuner is made here, not at its definition.)
    new (&tuner) Tuner();
    tuner.Init(sampleRate);

    // Which five effects the Startup preset gets when it is first made; after that, the board starts with whatever
    // is saved in it. Build with `make PEDALBOARD=1 LINEUP=1` (or 2) for another lineup.
    //   0: Compressor, Overdrive, Metal, Delay, Reverb           (the default)
    //   1: Overdrive, Boost, Chorus, Delay, Reverb               (boost after the drive, for solos)
    //   3: Phaser, Flanger, Chorus, Metal, Reverb                (modulation comparison)
    //   2: Overdrive, Metal, Chorus, Delay, Reverb               (Metal Zone style test: the overdrive tightens, then metal)
    // Every effect in the menu is created and initialised once; the lineup picks five of them.
    effect_menu::Init(sampleRate);
    wah = static_cast<WahModule *>(effect_menu::Find("Wah"));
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
    startingEffects[2] = effect_menu::Find("Metal");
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
        if (effect_menu::RingsOut(effect_menu::Get(i))) {
            board.SetRingsOut(effect_menu::Get(i)); // switched off, its echoes carry on and die away
        }
    }

    // The board starts with the Startup preset (called STANDARD on the screen). At the very first start there is none yet: then it is made from
    // the lineup above, with everything switched off, so that powering up gives a clean sound.
    preset_store::Init(&hardware.seed.qspi);
    last_preset::Init(&hardware.seed.qspi);
    int startup = preset_store::Startup();
    uint8_t startingMask = 0;
    if (startup >= 0) {
        preset_store::Lineup(*preset_store::Get(startup), startingEffects);
        startingMask = preset_store::Get(startup)->enabledMask;
    }
    board.Init(sampleRate, hardware.SupportsStereo(), startingEffects, startingMask);
    board.SetTempo(120); // changes the delays' knobs, so before the saved ones
    if (startup >= 0) {
        const preset_store::Preset &p = *preset_store::Get(startup);
        for (int i = 0; i < SlotBoard::kSlotCount; i++) {
            BaseEffectModule *effect = startingEffects[i];
            for (int k = 0; effect != nullptr && k < p.paramCount[i] && k < effect->GetParameterCount(); k++) {
                effect->SetParameterRaw(k, p.raw[i][k]);
            }
        }
    } else {
        startup = preset_store::Add(board, preset_store::kStartupName);
    }
    board.BeginFadeIn(0.15f); // hide any power-up thump while the codec and analogue stage settle

    // CPU load report over USB serial (does not wait for a terminal to be open).
    hardware.seed.StartLog(false);
    cpuLoad.Init(sampleRate, blockSize);

    AdcChannelConfig footConfig;
    footConfig.InitSingle(seed::D21);
    hardware.seed.adc.Init(&footConfig, 1);
    hardware.seed.adc.Start();
    settings_store::Init(&hardware.seed.qspi);
    footPedal.SetEnds(settings_store::Get().footHeel, settings_store::Get().footToe); // refused if never set up

    hardware.StartAudio(AudioCallback);

    // Main loop: the screen. The audio runs in its callback, so slow SPI drawing here cannot glitch it.
    // The screen has its own power feed, so it may not be ready when the Seed starts: keep retrying.
    // Twice a second, print the audio CPU load in tenths of a percent (500 = 50.0%) over USB serial.
    // Over 800 means little headroom; at 1000 the audio will crackle or drop out.
    PedalView view;
    view.SetPictureStore(&hardware.seed.qspi); // pictures are saved in flash and drawn only once
    set_store::Init(&hardware.seed.qspi);

    // Presets. Each tap of a preset switch goes back or forward one: its name fills the screen at once
    // (keep tapping to skip on), and 1 s after the last tap the sound changes and the pedals come
    // back. The first tap after switching on, if it is the left one, goes to the preset used last before
    // the power went off. While a set list is running they step through that instead, stopping at each end. Holding
    // either for 3 s opens the tuner; a tap of either, or of the screen, closes it.
    constexpr uint32_t kPresetSettleMs = 1000;
    constexpr uint32_t kNoPresetsShowMs = 1500;
    constexpr uint32_t kSetEndGuardMs = 500;
    int currentPreset = startup, pendingPreset = -1;
    if (startup >= 0) {
        view.SetPresetName(startup, preset_store::Get(startup)->name);
    }
    bool offerLast = true; // since switching on, only Startup has been on the board: the left switch goes to the last preset used
    int pendingSong = -1; // the song pendingPreset belongs to, with a set list running
    uint32_t lastPresetStep = 0, overlayHideAt = 0, setEndShownAt = 0;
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
    bool screenTried = false, splashShown = false;
    constexpr uint32_t kSplashMs = 4000; // at least this long: time to tap Update
    // Touch:
    //  - tap a knob: the slider bar opens across the top for that knob (drag the track or tap - / +;
    //    DONE or 5 s without a change closes it);
    //  - tap the round button in a pedal's top right corner (pedals with more than four knobs): a page of
    //    all its knobs, until DONE;
    //  - tap a card from the name band down: switch that pedal on or off, like its footswitch;
    //  - tap CHOOSE PEDALS (top bar): the pedal picker covers the screen with the board's pedals already
    //    numbered; tap pedals to choose up to five (numbered in the order tapped, tap again to drop one),
    //    RESET drops them all. DONE puts them on the board in that order, fewer than five spread out with
    //    gaps (pedals already on keep their on/off state, new ones start off); CANCEL
    //    leaves the board as it was;
    //  - tap Update on the start-up picture: the page for putting new firmware on;
    //  - touch one card and lift off over another: move that pedal there (the others slide along).
    // The panel is read only after it signals new data, plus every 25 ms while a finger is down.
    // If the panel stops answering (I2C errors), touch is restarted rather than left dead.
    enum class TouchTarget { None, Card, Knob, Track, SliderButton, Picker, Choose, Presets, PresetsButton, Keyboard, SetEnd, Tuner, PageKnob, Search, Expand, FlashPage, FootSetup };
    uint32_t lastTouchPoll = 0;
    uint32_t lastTouchReport = 0;
    uint32_t lastTouchCheck = 0;
    uint32_t lastTouchRestart = 0;
    int touchFailures = 0;
    TouchTarget touchTarget = TouchTarget::None;
    int touchStartSlot = -1, touchStartKnob = -1, touchStartPick = PedalView::kPickNone, touchStartPreset = PedalView::kPresetNone;
    int touchStartKey = PedalView::kKeyNone;
    int naming = -1; // what the keyboard is naming: a preset, or a set list on that tab; -1 = a new one
    int touchLastX = 0, touchLastY = 0;
    int touchStartX = 0, touchStartY = 0;
    float footHeel = 0.0f; // the reading at the heel end, while setting the foot pedal up
    uint32_t lastFootDrawn = 0;
    bool touchMoved = false; // moved more than a wobble since it went down
    bool fingerDown = false;
    uint32_t lastSliderUse = 0;
    constexpr uint32_t kSliderIdleCloseMs = 5000;

    auto sendSliderValue = [&](float value) {
        QueueParamChange(view.SliderEffect(), view.SliderParam(), value);
        lastSliderUse = System::GetNow();
    };
    // Add a preset to the set list being edited: after the chosen song (which moves on to the new one), or
    // at the end.
    auto addSong = [&](int preset) {
        const int set = view.EditedPreset(), song = view.ChosenSong();
        const int at = song >= 0 ? song + 1 : set_store::Get(set)->count;
        if (set_store::InsertSong(set, at, preset)) {
            if (song >= 0) {
                view.ChooseSong(at);
            } else {
                view.SongsChanged(at);
            }
        }
    };
    // The end-of-set-list page: back to song 1, or stop the set list and keep the last song's sound.
    auto leaveSetEnd = [&](bool restart) {
        if (restart && set_store::Start(set_store::Running())) {
            applyPreset(set_store::PresetOf(set_store::Running(), 0));
        } else {
            set_store::Stop();
        }
        view.HidePresetName(board);
    };

    // The tuner covers whatever was showing; the end-of-set-list page comes back afterwards.
    constexpr uint32_t kTunerEveryMs = 50, kTunerKeepMs = 1500;
    bool setEndUnderTuner = false;
    TunerNeedle tunerNeedle;
    bool tunerHasNote = false;
    uint32_t lastTunerRead = 0, lastTunerHeard = 0;
    auto openTuner = [&]() {
        setEndUnderTuner = view.SetEndShown();
        if (view.PickerOpen()) {
            view.ClosePicker(board);
        }
        if (view.PresetsOpen()) {
            view.ClosePresets(board);
        }
        view.CloseKnobPage(board);
        view.CloseSlider();
        tunerHasNote = false;
        tunerNeedle.Reset();
        tuner.Reset();
        tunerOpen.store(true);
        view.ShowTuner();
    };
    auto closeTuner = [&]() {
        tunerOpen.store(false);
        if (setEndUnderTuner) {
            view.ShowSetEnd();
        } else {
            view.HidePresetName(board);
        }
    };

    while (1) {
        const uint32_t now = System::GetNow();
        if (!screen::Ready() && (!screenTried || now - lastScreenTry > 2000)) {
            const bool triedBefore = screenTried;
            screenTried = true;
            if (screen::Init()) {
                screenFault.store(0);
                hardware.seed.PrintLine("screen ready");
                view.ForgetPicker();
                view.ForgetArt();
                bool touchStarted = false, update = false;
                if (!splashShown) { // only at switch-on, not when the screen comes back later
                    splashShown = true;
                    splash::Show();
                    screen::LightOn();
                    const uint32_t shownAt = System::GetNow();
                    touchStarted = screen::TouchStart();
                    // A tap while a picture loads is not lost: the panel keeps its first report until it is read.
                    auto updateTapped = [&]() {
                        int x = 0, y = 0;
                        return touchStarted && screen::TouchEvent() && screen::ReadTouch(x, y) > 0 && splash::UpdateAt(x, y);
                    };
                    for (int i = 0; i < SlotBoard::kSlotCount && !update; i++) {
                        view.PrepareArt(board, i); // the pedals' pictures load behind it
                        update = updateTapped();
                    }
                    while (!update && System::GetNow() - shownAt < kSplashMs) {
                        System::Delay(5);
                        update = updateTapped();
                    }
                }
                if (update) {
                    view.ShowFlashPage(false); // CANCEL goes on to the board
                } else {
                    view.DrawAll(board, cpuLoad.GetAvgCpuLoad());
                }
                if (view.SetEndShown()) {
                    view.ShowSetEnd();
                }
                screen::LightOn(); // already on after the splash
                hardware.seed.PrintLine(touchStarted || screen::TouchStart() ? "touch ready" : "touch not answering");
            } else {
                if (triedBefore) { // once is normal while the power comes up
                    screenFault.store(screen::Fault());
                }
                hardware.seed.PrintLine("screen not answering (powered?), fault %d, retrying", screen::Fault());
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
                    if (view.FootSetup() != PedalView::FootStep::None) {
                        touchTarget = TouchTarget::FootSetup;
                        touchStartPreset = view.FootSetupHitAt(x, y);
                    } else if (view.FlashPageShown()) {
                        touchTarget = TouchTarget::FlashPage;
                        touchStartPreset = view.FlashPageHitAt(x, y);
                    } else if (view.TunerShown()) {
                        touchTarget = TouchTarget::Tuner;
                    } else if (view.SetEndShown()) {
                        touchTarget = TouchTarget::SetEnd;
                        touchStartPreset = view.SetEndHitAt(x, y);
                    } else if (view.PresetNameShown()) {
                        touchTarget = TouchTarget::None; // a preset name covers the screen: touch waits
                    } else if (view.KeyboardOpen()) {
                        touchTarget = TouchTarget::Keyboard;
                        touchStartKey = view.KeyboardHitAt(x, y);
                    } else if (view.SearchOpen()) {
                        touchTarget = TouchTarget::Search;
                        touchStartPreset = view.SearchHitAt(x, y);
                    } else if (view.PresetsOpen()) {
                        touchTarget = TouchTarget::Presets;
                        touchStartPreset = view.PresetsHitAt(x, y);
                    } else if (view.PickerOpen()) {
                        touchTarget = TouchTarget::Picker;
                        touchStartPick = view.PickerHitAt(x, y);
                    } else if (view.KnobPageOpen() && view.SliderHitAt(x, y) == PedalView::SliderHit::None) {
                        touchTarget = TouchTarget::PageKnob;
                        touchStartKnob = view.KnobPageHitAt(x, y);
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
                        } else if (view.ExpandAt(board, x, y) >= 0) {
                            touchTarget = TouchTarget::Expand;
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
                            view.ClosePicker(board);
                        } else if (pick == PedalView::kPickCancel) {
                            view.ClosePicker(board);
                        } else if (pick == PedalView::kPickReset) {
                            view.PickerClear();
                        } else if (pick >= 0) {
                            view.PickerToggle(pick);
                        }
                    }
                    break;
                }
                case TouchTarget::SetEnd: {
                    const int hit = view.SetEndHitAt(touchLastX, touchLastY);
                    if (hit == touchStartPreset && hit != PedalView::kPresetNone) {
                        leaveSetEnd(hit == PedalView::kSetRestart);
                    }
                    break;
                }
                case TouchTarget::Search: {
                    const int hit = view.SearchHitAt(touchLastX, touchLastY);
                    if (hit != touchStartPreset || hit == PedalView::kSearchNone) {
                        break;
                    }
                    if (hit == PedalView::kSearchBack) {
                        view.CloseSearch();
                    } else if (hit >= PedalView::kSearchFound) {
                        const int preset = hit - PedalView::kSearchFound;
                        if (view.EditedPreset() < 0) {
                            applyPreset(preset);
                            view.ClosePresets(board);
                        } else { // building a set list: add it, as a tap on the set page would
                            addSong(preset);
                            view.CloseSearch();
                        }
                    } else if (hit >= PedalView::kPresetEdit) {
                        view.EditPreset(hit - PedalView::kPresetEdit);
                    } else {
                        view.SearchPress(hit);
                    }
                    break;
                }
                case TouchTarget::Presets: {
                    const int hit = view.PresetsHitAt(touchLastX, touchLastY);
                    if (hit == touchStartPreset) {
                        const int edited = view.EditedPreset();
                        if (hit == PedalView::kPresetBack) {
                            if (edited >= 0) {
                                view.EditPreset(-1);
                            } else {
                                view.ClosePresets(board);
                            }
                        } else if (hit == PedalView::kTabPresets || hit == PedalView::kTabSets) {
                            view.ShowSets(hit == PedalView::kTabSets);
                        } else if (hit == PedalView::kPresetSearch) {
                            view.OpenSearch();
                        } else if (hit == PedalView::kPresetNextPage || hit == PedalView::kSetPresetPage) {
                            view.NextPresetPage();
                        } else if (hit == PedalView::kPresetSaveNew) {
                            naming = -1; // saved once it has a name; CANCEL saves nothing
                            view.OpenKeyboard("");
                        } else if (hit >= PedalView::kPresetEdit && hit < PedalView::kSetAdd) {
                            view.EditPreset(hit - PedalView::kPresetEdit);
                        } else if (view.SetsShown()) {
                            // Set lists.
                            const int song = view.ChosenSong();
                            if (hit == PedalView::kPresetRename) {
                                naming = edited;
                                view.OpenKeyboard(set_store::Get(edited)->name);
                            } else if (hit == PedalView::kPresetDelete) {
                                if (view.ConfirmPresetAction(hit) && set_store::Delete(edited)) {
                                    view.EditPreset(-1);
                                }
                            } else if (hit == PedalView::kSetStop) {
                                set_store::Stop();
                                view.DrawPresets();
                            } else if (hit >= PedalView::kSetSong) {
                                const int tapped = hit - PedalView::kSetSong;
                                view.ChooseSong(tapped == song ? -1 : tapped);
                            } else if (hit >= PedalView::kSetAdd) {
                                addSong(hit - PedalView::kSetAdd);
                            } else if (hit == PedalView::kSetEarlier || hit == PedalView::kSetLater) {
                                const int step = hit == PedalView::kSetLater ? 1 : -1;
                                if (set_store::MoveSong(edited, song, step)) {
                                    view.ChooseSong(song + step);
                                }
                            } else if (hit == PedalView::kSetRemove) {
                                if (set_store::RemoveSong(edited, song)) {
                                    view.ChooseSong(-1);
                                }
                            } else if (hit == PedalView::kSetSongPage) {
                                view.NextSongPage();
                            } else if (hit >= 0) {
                                if (set_store::Start(hit)) {
                                    applyPreset(set_store::PresetOf(hit, 0));
                                    view.ClosePresets(board);
                                } else {
                                    view.EditPreset(hit); // no songs in it yet: add some
                                }
                            }
                        } else if (hit == PedalView::kPresetRename) {
                            const preset_store::Preset *p = preset_store::Get(edited);
                            if (p != nullptr) {
                                naming = edited;
                                view.OpenKeyboard(p->name);
                            }
                        } else if (hit == PedalView::kPresetReplace) {
                            if (view.ConfirmPresetAction(hit) && preset_store::Replace(edited, board)) {
                                // The board now is this preset.
                                currentPreset = edited;
                                view.SetPresetName(edited, preset_store::Get(edited)->name);
                                view.ClosePresets(board);
                            }
                        } else if (hit == PedalView::kPresetDelete) {
                            if (view.ConfirmPresetAction(hit)) {
                                set_store::DropPreset(edited);
                                preset_store::Delete(edited);
                                if (edited == currentPreset) {
                                    currentPreset = -1; // the pedals stay as they are, but no longer have a name
                                    view.SetPresetName(-1, nullptr);
                                } else if (edited < currentPreset) {
                                    currentPreset--;
                                }
                                view.SetCurrentPreset(currentPreset);
                                view.EditPreset(-1);
                            }
                        } else if (hit >= 0) {
                            applyPreset(hit);
                            view.ClosePresets(board);
                        }
                    }
                    break;
                }
                case TouchTarget::Keyboard: {
                    const int key = view.KeyboardHitAt(touchLastX, touchLastY);
                    if (key == touchStartKey) {
                        if (key == PedalView::kKeyDone) {
                            // Saving a new preset goes back to the board, renaming to the list.
                            const char *typed = view.KeyboardText();
                            char name[preset_store::kNameLength + 4];
                            if (view.SetsShown()) {
                                // A new set list opens straight away, ready for its songs.
                                if (naming < 0) {
                                    if (typed[0] != 0) {
                                        snprintf(name, sizeof(name), "%s", typed);
                                    } else {
                                        snprintf(name, sizeof(name), "SETLIST %d", set_store::Count() + 1);
                                    }
                                    naming = set_store::Add(name);
                                } else if (typed[0] != 0) {
                                    set_store::Rename(naming, typed);
                                }
                                view.EditPreset(naming);
                            } else if (naming < 0) {
                                if (typed[0] != 0) {
                                    snprintf(name, sizeof(name), "%s", typed);
                                } else {
                                    snprintf(name, sizeof(name), "PRESET %d", preset_store::Count() + 1);
                                }
                                // Called STANDARD: it goes over the one there is.
                                const int startup = preset_store::IsStartupName(name) ? preset_store::Startup() : -1;
                                const int saved = startup < 0 ? preset_store::Add(board, name) : (preset_store::Replace(startup, board) ? startup : -1);
                                if (saved >= 0) {
                                    currentPreset = saved;
                                    view.SetPresetName(saved, name);
                                }
                                view.ClosePresets(board);
                            } else {
                                // An empty name keeps the one it had, and there is only one STANDARD.
                                if (typed[0] != 0 && !preset_store::IsStartupName(typed) && preset_store::Rename(naming, typed) && naming == currentPreset) {
                                    view.SetPresetName(currentPreset, typed);
                                }
                                view.EditPreset(-1); // closes the keyboard too
                            }
                        } else if (key == PedalView::kKeyCancel) {
                            view.CloseKeyboard();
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
                case TouchTarget::Tuner:
                    if (view.TunerShown()) {
                        closeTuner();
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
                        if (view.KnobPageOpen()) {
                            view.CloseKnobPage(board);
                        }
                        view.CloseSlider();
                        break;
                    default:
                        break;
                    }
                    break;
                case TouchTarget::FootSetup: {
                    const int hit = view.FootSetupHitAt(touchLastX, touchLastY);
                    if (hit != touchStartPreset) {
                        break;
                    }
                    if (hit == PedalView::kFootCancel) { // whatever was set up before still counts
                        view.HidePresetName(board);
                    } else if (hit == PedalView::kFootNext) {
                        switch (view.FootSetup()) {
                        case PedalView::FootStep::Heel:
                            footHeel = footPedal.Reading();
                            view.ShowFootSetup(PedalView::FootStep::Toe);
                            break;
                        case PedalView::FootStep::Toe: {
                            settings_store::Settings settings = settings_store::Get();
                            const float toe = footPedal.Reading();
                            if (footPedal.SetEnds(footHeel, toe)) {
                                settings.footHeel = footHeel;
                                settings.footToe = toe;
                                settings_store::Save(settings);
                                view.ShowFootSetup(PedalView::FootStep::Done);
                            } else {
                                footPedal.SetEnds(settings.footHeel, settings.footToe); // as it was before
                                view.ShowFootSetup(PedalView::FootStep::NoPedal);
                            }
                            break;
                        }
                        case PedalView::FootStep::NoPedal:
                            view.ShowFootSetup(PedalView::FootStep::Heel);
                            break;
                        default:
                            view.HidePresetName(board);
                            break;
                        }
                    }
                    break;
                }
                case TouchTarget::FlashPage: {
                    const int hit = view.FlashPageHitAt(touchLastX, touchLastY);
                    if (hit != touchStartPreset) {
                        break;
                    }
                    if (hit == PedalView::kFlashCancel) {
                        view.HidePresetName(board);
                    } else if (hit == PedalView::kFlashStart) {
                        tunerOpen.store(true); // fades the sound out
                        view.ShowFlashPage(true);
                        System::Delay(50);
                        WaitForNewFirmware();
                    }
                    break;
                }
                case TouchTarget::Expand:
                    if (touchStartSlot >= 0 && view.ExpandAt(board, touchLastX, touchLastY) == touchStartSlot) {
                        view.OpenKnobPage(board, touchStartSlot);
                    }
                    break;
                case TouchTarget::PageKnob:
                    if (view.KnobPageHitAt(touchLastX, touchLastY) != touchStartKnob) {
                        break;
                    }
                    if (touchStartKnob == PedalView::kKnobPageFoot) {
                        view.CloseKnobPage(board);
                        view.ShowFootSetup(PedalView::FootStep::Heel);
                    } else {
                        view.ChooseKnob(touchStartKnob);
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

        if (view.SliderOpen() && !view.KnobPageOpen() && !fingerDown && now - lastSliderUse > kSliderIdleCloseMs) {
            view.CloseSlider();
        }

        // Preset switches.
        auto stepPreset = [&](int step) {
            if (view.PickerOpen()) {
                view.ClosePicker(board);
            }
            if (view.PresetsOpen()) {
                view.ClosePresets(board);
            }
            view.CloseKnobPage(board);
            view.CloseSlider();
            lastPresetStep = now;
            overlayHideAt = 0;
            char heading[40];
            const set_store::SetList *set = set_store::Get(set_store::Running());
            const int presetCount = preset_store::Count();
            const int last = offerLast && step < 0 && set == nullptr ? preset_store::IndexOf(last_preset::Id()) : -1;
            offerLast = false;
            if (last >= 0) {
                pendingPreset = last;
                snprintf(heading, sizeof(heading), "LAST USED");
            } else if (set != nullptr) {
                const int to = (pendingSong >= 0 ? pendingSong : set_store::Song()) + step;
                if (to >= set->count) {
                    if (pendingPreset >= 0) { // songs were skipped quickly: the last one loads now
                        set_store::SetSong(pendingSong);
                        applyPreset(pendingPreset);
                        pendingSong = pendingPreset = -1;
                    }
                    view.ShowSetEnd(); // stays until RESTART or EXIT
                    setEndShownAt = System::GetNow();
                    return;
                }
                pendingSong = to > 0 ? to : 0;
                pendingPreset = set_store::PresetOf(set_store::Running(), pendingSong);
                snprintf(heading, sizeof(heading), "SONG %d OF %d", pendingSong + 1, set->count);
            } else if (presetCount == 0) {
                view.ShowPresetName(nullptr, "No presets yet");
                overlayHideAt = now + kNoPresetsShowMs;
                return;
            } else {
                const int from = pendingPreset >= 0 ? pendingPreset : currentPreset;
                pendingPreset = from < 0 ? (step > 0 ? 0 : presetCount - 1) : (from + step + presetCount) % presetCount;
                snprintf(heading, sizeof(heading), "PRESET %d OF %d", pendingPreset + 1, presetCount);
            }
            const preset_store::Preset *p = preset_store::Get(pendingPreset);
            view.ShowPresetName(heading, p != nullptr ? p->name : "?");
        };
        auto settlePreset = [&]() {
            if (pendingSong >= 0) {
                set_store::SetSong(pendingSong);
                pendingSong = -1;
            }
            applyPreset(pendingPreset);
            pendingPreset = -1;
        };
        PresetSwitches::Event event;
        uint32_t at = 0;
        while (!screen::Ready() && presetPresses.Next(event, at)) { // no screen yet: don't save presses up for later
        }
        if (screen::Ready()) {
            while (presetPresses.Next(event, at)) {
                const int step = event == PresetSwitches::Event::Back ? -1 : +1;
                if (view.TunerShown()) {
                    closeTuner();
                } else if (event == PresetSwitches::Event::Hold) {
                    if (pendingPreset >= 0) { // tapped just before: that preset loads first
                        settlePreset();
                    }
                    overlayHideAt = 0;
                    openTuner();
                } else if (!view.SetEndShown()) {
                    stepPreset(step);
                } else if ((int32_t)(at - setEndShownAt) >= (int32_t)kSetEndGuardMs) {
                    // Each switch works the button on its side: left RESTART, right EXIT. Tapping quickly
                    // through the songs can overshoot, so not in the page's first half second.
                    leaveSetEnd(step < 0);
                }
            }
            if (pendingPreset >= 0 && now - lastPresetStep >= kPresetSettleMs) {
                settlePreset();
                view.HidePresetName(board);
            }
            if (pendingPreset < 0 && overlayHideAt != 0 && (int32_t)(now - overlayHideAt) >= 0) {
                overlayHideAt = 0;
                view.HidePresetName(board);
            }
        }

        // Whatever way a preset came onto the board. (Startup doesn't count: it is there every time.)
        if (const preset_store::Preset *p = preset_store::Get(currentPreset); p != nullptr && !preset_store::IsStartupName(p->name)) {
            last_preset::Remember(preset_store::IdOf(currentPreset));
            offerLast = false;
        }

        if (footPedal.Settled() && wah != nullptr) {
            QueueParamChange(wah, WahModule::POSITION, footPedal.Position()); // for the knob on the screen, and presets
            if (view.SliderOpen() && view.SliderEffect() == wah && view.SliderParam() == WahModule::POSITION) {
                view.SetSliderValue(footPedal.Position());
            }
        }
        if (view.FootSetup() != PedalView::FootStep::None && now - lastFootDrawn >= 50) {
            lastFootDrawn = now;
            view.UpdateFootSetup(footPedal.Reading());
        }

        if (view.TunerShown() && now - lastTunerRead >= kTunerEveryMs) {
            lastTunerRead = now;
            const Tuner::Reading reading = tuner.Read();
            if (reading.heard) {
                tunerNeedle.Add(reading);
                tunerHasNote = true;
                lastTunerHeard = now;
            } else if (now - lastTunerHeard >= kTunerKeepMs) {
                tunerHasNote = false; // the note has died away
                tunerNeedle.Reset();
            }
            view.UpdateTuner(tunerHasNote ? Tuner::NoteName(tunerNeedle.Note()) : nullptr, tunerNeedle.Cents());
        }

        if (screen::Ready()) {
            view.Update(board);
            // While nothing is being touched, draw the picker ahead of time, one piece per pass.
            // Then the other pedals' pictures, one at a time (about a second each, so only after two
            // seconds with no finger on the screen; the audio is never held up).
            if (!fingerDown && !view.PickerOpen() && !view.PresetsOpen() && !view.PresetNameShown() && !view.PreparePickerStep() && !view.SliderOpen() &&
                now - lastTouchReport >= 2000 && now - lastPresetStep >= 2000) {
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
