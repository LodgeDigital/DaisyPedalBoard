// Host-side tests of the wah and of the foot pedal reading.
#include "../../Effect-Modules/wah_module.h"
#include "../expression_pedal.h"
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace bkshepherd;
static int g_failures = 0;
#define CHECK(cond, msg)                                                                                                                 \
    do {                                                                                                                                 \
        if (!(cond)) {                                                                                                                   \
            std::printf("FAIL: %s  (%s:%d)\n", msg, __FILE__, __LINE__);                                                                \
            g_failures++;                                                                                                                \
        }                                                                                                                                \
    } while (0)

constexpr float kSR = 48000.0f;

static float Response(WahModule &w, float hz) { // how much of a quiet sine comes through
    double sum = 0;
    for (int i = 0; i < 9600; i++) {
        w.ProcessMono(0.01f * std::sin(2 * M_PI * hz * i / kSR));
        if (i >= 4800) {
            sum += w.GetAudioLeft() * w.GetAudioLeft();
        }
    }
    return std::sqrt(sum / 4800) / (0.01f * std::sqrt(0.5f));
}

static float PeakHz(WahModule &w) {
    float best = 0, at = 0;
    for (float hz = 100; hz < 6000; hz *= 1.03f) {
        const float r = Response(w, hz);
        if (r > best) {
            best = r;
            at = hz;
        }
    }
    return at;
}

// A plucked low E chord: harmonics falling away with frequency, dying over a second or so.
static float Chord(int i) {
    float s = 0;
    const float t = i / kSR;
    for (float base : {82.4f, 123.5f, 164.8f, 207.7f}) {
        for (int h = 1; h <= 14; h++) {
            s += std::sin(2 * M_PI * base * h * t + h) / std::pow((float)h, 1.1f);
        }
    }
    return 0.08f * s * std::exp(-1.5f * t);
}

static float Loudness(WahModule *w) {
    double sum = 0;
    for (int i = 0; i < 48000; i++) {
        const float in = Chord(i);
        if (w != nullptr) {
            w->ProcessMono(in);
        }
        const float out = w != nullptr ? w->GetAudioLeft() : in;
        sum += out * out;
    }
    return std::sqrt(sum / 48000);
}

static void TestSweep() {
    WahModule w;
    w.Init(kSR);
    w.SetFoot(0);
    const float heel = PeakHz(w);
    w.SetFoot(1);
    const float toe = PeakHz(w);
    std::printf("  heel %.0f Hz, toe %.0f Hz\n", heel, toe);
    CHECK(heel > 300 && heel < 400 && toe > 2000 && toe < 2400, "the peak covers the usual range");
    w.SetParameterAsFloat(WahModule::POSITION, 0.0f);
    CHECK(PeakHz(w) < 400, "the knob takes it back");
    const float clean = Loudness(nullptr);
    for (float reso : {0.0f, 0.5f, 1.0f}) {
        w.SetParameterAsFloat(WahModule::Q, reso);
        for (float at : {0.0f, 0.5f, 1.0f}) {
            w.SetFoot(at);
            const float db = 20 * std::log10(Loudness(&w) / clean);
            std::printf("  resonance %.1f position %.1f: %+.1f dB\n", reso, at, db);
            CHECK(db > -10 && db < 5, "about as loud as without it");
        }
    }
}

static void TestSteady() {
    WahModule w;
    w.Init(kSR);
    w.SetParameterAsFloat(WahModule::Q, 1.0f);
    w.SetParameterAsFloat(WahModule::LEVEL, 1.0f);
    float worst = 0;
    for (int i = 0; i < 480000; i++) { // the foot thrown from end to end 20 times a second, very loud guitar
        if (i % 48 == 0) {
            w.SetFoot((i / 1200) % 2 ? 1.0f : 0.0f);
        }
        w.ProcessMono(2.0f * std::sin(2 * M_PI * (80 + i * 0.01f) * i / kSR));
        worst = std::fmax(worst, std::fabs(w.GetAudioLeft()));
        if (!std::isfinite(w.GetAudioLeft())) {
            break;
        }
    }
    CHECK(worst < 1.0f, "never runs away or clips");
    // A jump of the foot makes no click: with a steady low note, no sudden step.
    WahModule s;
    s.Init(kSR);
    float last = 0, step = 0;
    for (int i = 0; i < 48000; i++) {
        if (i == 24000) {
            s.SetFoot(1.0f);
        }
        s.ProcessMono(0.2f * std::sin(2 * M_PI * 110 * i / kSR));
        if (i > 4800) {
            step = std::fmax(step, std::fabs(s.GetAudioLeft() - last));
        }
        last = s.GetAudioLeft();
    }
    CHECK(step < 0.02f, "no click");
}

static void TestAuto() {
    WahModule w;
    w.Init(kSR);
    w.SetParameterAsMagnitude(WahModule::MODE, 0.75f);
    w.SetParameterAsFloat(WahModule::POSITION, 0.0f);
    auto play = [&](float loud, float seconds) {
        float top = 0;
        for (int i = 0; i < seconds * kSR; i++) {
            w.ProcessMono(loud * Chord(i % 48000));
            top = std::fmax(top, w.Frequency());
        }
        return top;
    };
    play(0, 1); // glides there from half way
    const float rest = play(0, 1), soft = play(0.1f, 0.5f);
    play(0, 1);
    const float hard = play(1.0f, 0.5f);
    play(0, 2);
    std::printf("  auto: resting %.0f Hz, soft %.0f Hz, hard %.0f Hz\n", rest, soft, hard);
    CHECK(soft > rest * 1.2f && hard > soft * 1.4f && w.Frequency() < rest * 1.1f, "opens with the playing, then closes");
}

static void TestFoot() {
    ExpressionPedal p;
    uint32_t t = 0;
    float noise = 0;
    auto hold = [&](float reading, int ms) { // true if it moved the wah at any time
        bool moved = false;
        for (int i = 0; i < ms; i++) {
            noise = noise > 0 ? -0.003f : 0.003f;
            moved |= p.Update(reading + noise, t++);
        }
        return moved;
    };
    CHECK(!hold(0.2f, 100) && !hold(0.9f, 100) && !p.Settled(), "ignored until it is set up");
    CHECK(!p.SetEnds(0.5f, 0.55f) && !p.Ready(), "ends too close: not a pedal");
    CHECK(p.SetEnds(0.9f, 0.05f) && p.Ready(), "either way round");
    CHECK(!hold(0.9f, 1000), "says nothing until it moves");
    CHECK(hold(0.475f, 200) && std::fabs(p.Position() - 0.5f) < 0.02f, "half way");
    CHECK(hold(0.88f, 200) && p.Position() == 0.0f && hold(0.07f, 200) && p.Position() == 1.0f, "both ends are reached");
    CHECK(!p.Settled(), "still moving");
    hold(0.07f, 400);
    CHECK(p.Settled() && !p.Settled() && !hold(0.07f, 2000), "at rest: told once, and wobble does nothing");
}

static void TestFootSwitch() {
    ExpressionPedal p;
    uint32_t t = 0;
    p.SetEnds(0.1f, 0.9f);
    auto run = [&](float at, int ms) {
        std::string seen;
        for (int i = 0; i < ms; i++) {
            p.Update(0.1f + 0.8f * at, t++);
            seen += p.Rocked() ? "R" : "";
            seen += p.Parked() ? "P" : "";
        }
        return seen;
    };
    CHECK(run(0, 3000).empty(), "resting at the heel from the start: nothing, so a preset with the wah on keeps it on");
    CHECK(run(0.6f, 500) == "R", "rocked");
    CHECK(run(0, 700).find('P') == std::string::npos && run(0.8f, 500).find('P') == std::string::npos, "sweeping through the heel doesn't switch it off");
    run(0, 200);
    CHECK(run(0, 3000) == "P", "left at the heel: once");
    CHECK(run(0.5f, 1000) == "R" && run(0.5f, 5000).empty(), "resting half way keeps it on");
    CHECK(run(0.7f, 500) == "R", "moved again after a rest");
    WahModule w;
    w.Init(kSR);
    CHECK(w.FootSwitches(), "on to begin with");
    w.SetParameterAsMagnitude(WahModule::MODE, 0.75f);
    CHECK(!w.FootSwitches(), "not in AUTO");
    w.SetParameterAsMagnitude(WahModule::MODE, 0.25f);
    w.SetParameterAsMagnitude(WahModule::FOOT_SWITCH, 0.0f);
    CHECK(!w.FootSwitches(), "can be turned off");
}

int main() {
    TestFootSwitch();
    TestSweep();
    TestSteady();
    TestAuto();
    TestFoot();
    if (g_failures == 0) {
        std::printf("All wah tests passed\n");
    }
    return g_failures != 0;
}
