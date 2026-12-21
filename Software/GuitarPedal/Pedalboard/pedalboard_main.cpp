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
#include "pedal_view.h"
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

static void AudioCallback(AudioHandle::InputBuffer in, AudioHandle::OutputBuffer out, size_t size) {
    cpuLoad.OnBlockStart();
    hardware.ProcessDigitalControls();

    // Footswitch N toggles the effect that is currently in position N; so does a tap on its box.
    const uint8_t touchToggles = pendingTouchToggles.exchange(0);
    for (int i = 0; i < GuitarPedalBoard::kFootswitchCount; i++) {
        if (hardware.switches[i].RisingEdge() || (touchToggles & (1 << i))) {
            board.ToggleSlot(i);
        }
    }

    // Jog wheel: turn to select, press and turn to carry the selected effect along the row.
    Encoder &wheel = hardware.encoders[GuitarPedalBoard::kJogWheelIndex];
    jog.Update(wheel.Increment(), wheel.Pressed(), size, board);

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
    const float sampleRate = hardware.AudioSampleRate();

    // Which five effects the board starts with. Build with `make PEDALBOARD=1 LINEUP=1` (or 2) for another lineup.
    //   0: Compressor, Overdrive, Chorus, Delay, Reverb          (the default)
    //   1: Overdrive, Boost, Chorus, Delay, Reverb               (boost after the drive, for solos)
    //   3: Phaser, Flanger, Chorus, Metal, Reverb                (modulation comparison)
    //   2: Overdrive, Metal, Chorus, Delay, Reverb               (Metal Zone style test: the overdrive tightens, then metal)
#if PEDALBOARD_LINEUP == 5
    startingEffects[0] = new OverdriveModule();
    startingEffects[1] = new BoostModule();
    startingEffects[2] = new ChorusModule();
    startingEffects[3] = new ReverbModule();
    startingEffects[4] = new DelayModule();
#elif PEDALBOARD_LINEUP == 4
    startingEffects[0] = new CompressorModule();
    startingEffects[1] = new OverdriveModule();
    startingEffects[2] = new BoostModule();
    startingEffects[3] = new DelayModule();
    startingEffects[4] = new ReverbModule();
#elif PEDALBOARD_LINEUP == 3
    startingEffects[0] = new PhaserModule();
    startingEffects[1] = new FlangerModule();
    startingEffects[2] = new ChorusModule();
    startingEffects[3] = new MetalModule();
    startingEffects[4] = new ReverbModule();
#elif PEDALBOARD_LINEUP == 2
    startingEffects[0] = new OverdriveModule();
    startingEffects[1] = new MetalModule();
    startingEffects[2] = new ChorusModule();
    startingEffects[3] = new DelayModule();
    startingEffects[4] = new ReverbModule();
#elif PEDALBOARD_LINEUP == 1
    startingEffects[0] = new OverdriveModule();
    startingEffects[1] = new BoostModule();
    startingEffects[2] = new ChorusModule();
    startingEffects[3] = new DelayModule();
    startingEffects[4] = new ReverbModule();
#else
    startingEffects[0] = new CompressorModule();
    startingEffects[1] = new OverdriveModule();
    startingEffects[2] = new ChorusModule();
    startingEffects[3] = new DelayModule();
    startingEffects[4] = new ReverbModule();
#endif

    for (int i = 0; i < SlotBoard::kSlotCount; i++) {
        startingEffects[i]->Init(sampleRate);
    }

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

    // Heavy effects (a big reverb such as CloudSeed, neural amp models) will be registered here with
    // board.SetStandalone(effect) once they are added to the pedal. None of the five starting effects needs it.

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
    uint32_t lastScreenTry = 0;
    uint32_t lastCpu = System::GetNow();
    [[maybe_unused]] uint32_t lastCpuDrawn = 0;
    bool screenTried = false;
    // Touch: a tap on a box toggles it; touching one box and lifting off over another moves the
    // effect there (the others slide along, as with the jog wheel). The panel is read only after it
    // signals new data, plus every 25 ms while a finger is down so a lift-off is never missed.
    uint32_t lastTouchPoll = 0;
    int touchStartSlot = -1;
    int touchLastX = 0, touchLastY = 0;
    bool fingerDown = false;
    while (1) {
        const uint32_t now = System::GetNow();
        if (!screen::Ready() && (!screenTried || now - lastScreenTry > 2000)) {
            screenTried = true;
            if (screen::Init()) {
                hardware.seed.PrintLine("screen ready");
                view.DrawAll(board, jog.Selected(), cpuLoad.GetAvgCpuLoad());
                hardware.seed.PrintLine(screen::TouchStart() ? "touch ready" : "touch not answering");
            } else {
                hardware.seed.PrintLine("screen not answering (powered?), retrying");
            }
            lastScreenTry = System::GetNow();
        }
        const bool touchEvent = screen::Ready() && screen::TouchEvent();
        if (touchEvent || (fingerDown && now - lastTouchPoll >= 25)) {
            lastTouchPoll = now;
            int x = 0, y = 0;
            const int fingers = screen::ReadTouch(x, y);
            if (fingers > 0) {
                if (!fingerDown) {
                    fingerDown = true;
                    touchStartSlot = PedalView::SlotAt(x, y);
                }
                touchLastX = x;
                touchLastY = y;
            } else if (fingers == 0 && fingerDown) {
                fingerDown = false;
                const int endSlot = PedalView::SlotAt(touchLastX, touchLastY);
                if (touchStartSlot >= 0 && endSlot == touchStartSlot) {
                    pendingTouchToggles.fetch_or((uint8_t)(1 << touchStartSlot));
                } else if (touchStartSlot >= 0 && endSlot >= 0) {
                    board.RequestMove(touchStartSlot, endSlot);
                }
            }
        }
        if (screen::Ready()) {
            view.Update(board, jog.Selected());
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
