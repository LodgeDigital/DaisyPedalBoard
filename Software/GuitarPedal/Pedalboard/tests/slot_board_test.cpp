// Host-side tests for SlotBoard. Build and run with ./run_tests.sh
#include "../slot_board.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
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
#define NEAR(a, b, msg) CHECK(std::fabs((a) - (b)) < 1e-4f, msg)

constexpr float kSR = 48000.0f;

// out = in * gain + offset, so the order of effects changes the result.
class MathEffect : public BaseEffectModule {
  public:
    MathEffect(float gain, float offset) : m_gain(gain), m_offset(offset) {}
    void ProcessMono(float in) override { m_audioLeft = m_audioRight = in * m_gain + m_offset; }
    void ProcessStereo(float inL, float inR) override {
        m_audioLeft = inL * m_gain + m_offset;
        m_audioRight = inR * m_gain + m_offset;
    }
    int processCalls = 0;
    void CountAndProcess(float in) { processCalls++; ProcessMono(in); }

  private:
    float m_gain, m_offset;
};

// Counts Process calls so we can prove bypassed slots are skipped.
class CountingEffect : public MathEffect {
  public:
    using MathEffect::MathEffect;
    void ProcessMono(float in) override { processCalls++; MathEffect::ProcessMono(in); }
    int processCalls = 0;
};

static float runSettled(SlotBoard &b, float in, int samples = 6000) {
    float l = 0, r = 0;
    for (int i = 0; i < samples; i++) b.Process(in, in, l, r);
    return l;
}

static void test_series_order_and_move() {
    MathEffect dbl(2.0f, 0.0f), plus1(1.0f, 1.0f);
    BaseEffectModule *fx[5] = {&dbl, &plus1, nullptr, nullptr, nullptr};
    SlotBoard b;
    b.Init(kSR, false, fx, 0b00011);
    NEAR(runSettled(b, 1.0f), 3.0f, "dbl then +1: 1*2+1 = 3");

    CHECK(b.RequestMove(1, 0), "move accepted");
    NEAR(runSettled(b, 1.0f), 4.0f, "after move +1 then dbl: (1+1)*2 = 4");
    CHECK(b.GetEffectAt(0) == &plus1 && b.GetEffectAt(1) == &dbl, "positions swapped");
    CHECK(b.IsEnabled(0) && b.IsEnabled(1), "enabled state travels with effects");
}

static void test_move_insert_semantics() {
    MathEffect a(1, 0), bb(1, 0), c(1, 0), d(1, 0), e(1, 0);
    BaseEffectModule *fx[5] = {&a, &bb, &c, &d, &e};
    SlotBoard b;
    b.Init(kSR, false, fx);
    b.RequestMove(0, 3);
    runSettled(b, 0.0f);
    CHECK(b.GetEffectAt(0) == &bb && b.GetEffectAt(1) == &c && b.GetEffectAt(2) == &d && b.GetEffectAt(3) == &a && b.GetEffectAt(4) == &e,
          "move 0->3 shifts the middle left");
    b.RequestMove(4, 1);
    runSettled(b, 0.0f);
    CHECK(b.GetEffectAt(0) == &bb && b.GetEffectAt(1) == &e && b.GetEffectAt(2) == &c && b.GetEffectAt(3) == &d && b.GetEffectAt(4) == &a,
          "move 4->1 shifts the middle right");
}

static void test_toggle_and_travelling_state() {
    MathEffect dbl(2.0f, 0.0f), plus1(1.0f, 1.0f);
    BaseEffectModule *fx[5] = {&dbl, &plus1, nullptr, nullptr, nullptr};
    SlotBoard b;
    b.Init(kSR, false, fx, 0);
    NEAR(runSettled(b, 1.0f), 1.0f, "all off = clean pass-through");

    b.ToggleSlot(0);
    NEAR(runSettled(b, 1.0f), 2.0f, "switch 1 turns on the effect in position 1");
    CHECK(dbl.IsEnabled() && !plus1.IsEnabled(), "SetEnabled forwarded to the effect");

    b.RequestMove(0, 1); // dbl (on) moves behind plus1 (off)
    runSettled(b, 1.0f);
    CHECK(b.IsEnabled(1) && !b.IsEnabled(0), "on state moved with the effect");
    b.ToggleSlot(0); // switch 1 now controls plus1
    NEAR(runSettled(b, 1.0f), 4.0f, "switch 1 now toggles whatever sits first: (1+1)*2");

    b.ToggleSlot(2); // empty slot: no effect, no crash
    b.ToggleSlot(9);
    b.ToggleSlot(-1);
    NEAR(runSettled(b, 1.0f), 4.0f, "toggling empty or invalid slots is ignored");
}

static void test_bypassed_slot_not_processed() {
    CountingEffect fx1(2.0f, 0.0f);
    BaseEffectModule *fx[5] = {&fx1, nullptr, nullptr, nullptr, nullptr};
    SlotBoard b;
    b.Init(kSR, false, fx, 0);
    runSettled(b, 1.0f, 1000);
    CHECK(fx1.processCalls == 0, "off effect costs no CPU");
    b.ToggleSlot(0);
    runSettled(b, 1.0f, 1000);
    CHECK(fx1.processCalls > 900, "on effect is processed every sample");
}

static void test_no_clicks() {
    // Constant input through a 2x effect: the output step per sample must stay small
    // during a toggle and during a reorder.
    MathEffect dbl(2.0f, 0.0f), plus1(1.0f, 1.0f);
    BaseEffectModule *fx[5] = {&dbl, &plus1, nullptr, nullptr, nullptr};
    SlotBoard b;
    b.Init(kSR, false, fx, 0b11);
    runSettled(b, 1.0f);

    float l = 0, r = 0, prev = 3.0f, maxStep = 0.0f;
    auto run = [&](int n) {
        for (int i = 0; i < n; i++) {
            b.Process(1.0f, 1.0f, l, r);
            maxStep = std::fmax(maxStep, std::fabs(l - prev));
            prev = l;
        }
    };
    b.ToggleSlot(0);
    run(4000);
    CHECK(maxStep < 0.01f, "toggle fade is click-free");

    maxStep = 0.0f;
    b.RequestMove(0, 1);
    run(4000);
    CHECK(maxStep < 0.02f, "reorder dip is click-free");
    CHECK(!b.IsBusy(), "board idle after the reorder");
}

static void test_startup_fade_in() {
    MathEffect dbl(2.0f, 0.0f);
    BaseEffectModule *fx[5] = {&dbl, nullptr, nullptr, nullptr, nullptr};
    SlotBoard b;
    b.Init(kSR, false, fx, 0b1);
    b.BeginFadeIn(0.1f);

    float l = 0, r = 0, prev = 0.0f, maxStep = 0.0f, first = -1.0f;
    bool rising = true;
    for (int i = 0; i < 4800; i++) { // 100 ms
        b.Process(1.0f, 1.0f, l, r);
        if (first < 0.0f) first = l;
        maxStep = std::fmax(maxStep, std::fabs(l - prev));
        if (l < prev - 1e-6f) rising = false;
        prev = l;
    }
    CHECK(first < 0.01f, "starts almost silent");
    CHECK(rising, "output only rises during the fade-in");
    CHECK(maxStep < 0.001f, "start-up fade is click-free");
    NEAR(l, 2.0f, "reaches full level after the fade");

    // A move requested during the fade waits, then still works.
    SlotBoard b2;
    MathEffect plus1(1.0f, 1.0f);
    BaseEffectModule *fx2[5] = {&dbl, &plus1, nullptr, nullptr, nullptr};
    b2.Init(kSR, false, fx2, 0b11);
    b2.BeginFadeIn(0.1f);
    b2.RequestMove(1, 0);
    CHECK(b2.IsBusy(), "board is busy during the start-up fade");
    NEAR(runSettled(b2, 1.0f, 20000), 4.0f, "move applied after the fade: (1+1)*2");
}

static void test_assign_and_duplicates() {
    MathEffect a(2, 0), c(1, 5);
    BaseEffectModule *fx[5] = {&a, nullptr, nullptr, nullptr, nullptr};
    SlotBoard b;
    b.Init(kSR, false, fx, 0b1);
    runSettled(b, 1.0f);

    b.RequestAssign(2, &c);
    runSettled(b, 1.0f);
    CHECK(b.GetEffectAt(2) == &c && !b.IsEnabled(2), "assigned effect arrives switched off");
    CHECK(b.FindEffect(&c) == 2 && b.FindEffect(&a) == 0, "FindEffect reports positions");

    b.RequestAssign(3, &a); // already in position 0
    runSettled(b, 1.0f);
    CHECK(b.GetEffectAt(3) == nullptr, "duplicate effect refused");

    b.RequestAssign(0, nullptr);
    runSettled(b, 1.0f);
    CHECK(b.GetEffectAt(0) == nullptr && !a.IsEnabled(), "empty slot passes audio through and old effect is switched off");

    // Init also refuses duplicates
    BaseEffectModule *dup[5] = {&a, &a, nullptr, nullptr, nullptr};
    SlotBoard b2;
    b2.Init(kSR, false, dup, 0b11);
    CHECK(b2.GetEffectAt(0) == &a && b2.GetEffectAt(1) == nullptr, "Init drops a duplicate");
}

static void test_queue_and_stereo() {
    MathEffect a(1, 0), c(1, 0);
    BaseEffectModule *fx[5] = {&a, &c, nullptr, nullptr, nullptr};
    SlotBoard b;
    b.Init(kSR, true, fx, 0);
    int accepted = 0;
    for (int i = 0; i < 20; i++) accepted += b.RequestMove(0, 1) ? 1 : 0;
    CHECK(accepted == 8, "queue holds 8 commands, extra requests are refused");
    CHECK(!b.RequestMove(0, 0) && !b.RequestMove(-1, 2) && !b.RequestMove(0, 5), "bad positions refused");
    CHECK(!b.RequestAssign(7, &a), "bad assign position refused");
    for (int i = 0; i < 30000; i++) { float l, r; b.Process(0, 0, l, r); }
    CHECK(!b.IsBusy(), "queue drains");
    CHECK(b.GetEffectAt(0) == &a && b.GetEffectAt(1) == &c, "8 swaps of the same pair end where they began");

    float l = 0, r = 0;
    for (int i = 0; i < 100; i++) b.Process(0.25f, -0.5f, l, r);
    NEAR(l, 0.25f, "stereo left passes through");
    NEAR(r, -0.5f, "stereo right passes through");
}

// ---- Standalone effects ----

static void test_standalone_holds_the_chain() {
    CountingEffect comp(2.0f, 0.0f), drive(1.0f, 1.0f), big(1.0f, 10.0f), delay(1.0f, 0.0f), rev(1.0f, 0.0f);
    BaseEffectModule *fx[5] = {&comp, &drive, &big, &delay, &rev};
    SlotBoard b;
    CHECK(b.SetStandalone(&big), "register a standalone effect");
    b.Init(kSR, false, fx, 0b00011); // compressor and drive on, big off
    NEAR(runSettled(b, 1.0f), 3.0f, "normal effects chain as usual: 1*2+1");
    CHECK(!b.IsStandaloneActive() && !b.IsSuppressed(0), "nothing suppressed yet");

    CHECK(b.ToggleSlot(2), "switching the standalone effect on is accepted");
    float out = runSettled(b, 1.0f);
    NEAR(out, 11.0f, "standalone on: only it is heard (1+10), the others are out of the chain");
    CHECK(b.IsStandaloneActive(), "standalone is reported active");
    CHECK(b.IsSuppressed(0) && b.IsSuppressed(1) && b.IsSuppressed(3) && b.IsSuppressed(4), "the other slots are reported suppressed");
    CHECK(!b.IsSuppressed(2), "the standalone slot itself is not suppressed");
    CHECK(b.IsEnabled(0) && b.IsEnabled(1), "suppressed effects keep their own on state");
    NEAR(b.GetLedBrightness(0), 0.0f, "suppressed LED goes dark");

    // Suppressed effects are skipped entirely.
    int before = comp.processCalls;
    runSettled(b, 1.0f, 1000);
    CHECK(comp.processCalls == before, "suppressed effects use no CPU");

    // A normal effect cannot be pressed while the standalone effect is on.
    CHECK(!b.ToggleSlot(3), "pressing a normal slot is ignored");
    CHECK(!b.IsEnabled(3), "and it did not turn on");

    // Switching the standalone effect off brings the chain back exactly as it was.
    CHECK(b.ToggleSlot(2), "standalone off");
    NEAR(runSettled(b, 1.0f), 3.0f, "compressor and drive come back");
    CHECK(!b.IsStandaloneActive() && !b.IsSuppressed(0), "nothing suppressed afterwards");
    CHECK(b.ToggleSlot(3), "normal slots can be pressed again");
}

static void test_standalone_never_overlaps_and_is_smooth() {
    CountingEffect comp(2.0f, 0.0f), big(1.0f, 10.0f);
    BaseEffectModule *fx[5] = {&comp, &big, nullptr, nullptr, nullptr};
    SlotBoard b;
    b.SetStandalone(&big);
    b.Init(kSR, false, fx, 0b00001);
    runSettled(b, 1.0f);

    bool overlap = false;
    float prev = 2.0f, l = 0, r = 0; // the compressor alone gives 1*2
    float maxStep = 0.0f;
    b.ToggleSlot(1); // standalone on
    for (int i = 0; i < 12000; i++) {
        b.Process(1.0f, 1.0f, l, r);
        if (b.GetLedBrightness(0) > 0.0f && b.GetLedBrightness(1) > 0.0f) overlap = true;
        maxStep = std::fmax(maxStep, std::fabs(l - prev));
        prev = l;
    }
    b.ToggleSlot(1); // and off again
    for (int i = 0; i < 12000; i++) {
        b.Process(1.0f, 1.0f, l, r);
        if (b.GetLedBrightness(0) > 0.0f && b.GetLedBrightness(1) > 0.0f) overlap = true;
        maxStep = std::fmax(maxStep, std::fabs(l - prev));
        prev = l;
    }
    CHECK(!overlap, "the standalone and normal effects are never audible at the same time");
    CHECK(maxStep < 0.01f, "the hand-over is smooth, with no jumps");
    NEAR(l, 2.0f, "back to the compressor alone at the end");
}

static void test_only_one_standalone() {
    MathEffect a(1.0f, 10.0f), c(1.0f, 20.0f), n(3.0f, 0.0f);
    BaseEffectModule *fx[5] = {&a, &c, &n, nullptr, nullptr};
    SlotBoard b;
    b.SetStandalone(&a);
    b.SetStandalone(&c);
    b.Init(kSR, false, fx, 0b100);
    NEAR(runSettled(b, 1.0f), 3.0f, "normal effect alone");

    b.ToggleSlot(0);
    NEAR(runSettled(b, 1.0f), 11.0f, "first standalone on");
    CHECK(b.ToggleSlot(1), "turning on a second standalone is accepted");
    float swapped = runSettled(b, 1.0f);
    CHECK(!b.IsEnabled(0) && b.IsEnabled(1), "the new one replaces the old one");
    NEAR(swapped, 21.0f, "only the second standalone is heard");
    b.ToggleSlot(1);
    NEAR(runSettled(b, 1.0f), 3.0f, "normal effect returns");
}

static void test_standalone_starting_state_and_moves() {
    MathEffect big(1.0f, 10.0f), n(3.0f, 0.0f), big2(1.0f, 20.0f);
    BaseEffectModule *fx[5] = {&n, &big, &big2, nullptr, nullptr};
    SlotBoard b;
    b.SetStandalone(&big);
    b.SetStandalone(&big2);
    b.Init(kSR, false, fx, 0b111); // everything asked to start on
    CHECK(b.IsEnabled(1) && !b.IsEnabled(2), "only the first standalone effect starts on");
    NEAR(runSettled(b, 1.0f), 11.0f, "starts with the standalone effect and the normal one held off");
    CHECK(b.IsEnabled(0), "the normal effect is still marked on, ready to come back");
    b.ToggleSlot(1);
    NEAR(runSettled(b, 1.0f), 3.0f, "turning the standalone off restores the normal effect");

    // The flag travels with the effect when it is moved.
    b.RequestMove(1, 3);
    runSettled(b, 1.0f);
    CHECK(b.GetEffectAt(3) == &big, "moved to position 3");
    b.ToggleSlot(3);
    NEAR(runSettled(b, 1.0f), 11.0f, "still standalone after the move");
    CHECK(b.IsSuppressed(0) && !b.IsSuppressed(3), "suppression follows the standalone effect");
    b.ToggleSlot(3);

    // And an effect assigned into a slot later is recognised too.
    MathEffect spare(1.0f, 30.0f);
    b.SetStandalone(&spare); // registered late, but before it is assigned
    b.RequestAssign(4, &spare);
    runSettled(b, 1.0f);
    b.ToggleSlot(4);
    NEAR(runSettled(b, 1.0f), 31.0f, "an assigned standalone effect also holds the chain");
}

static void test_standalone_registration_limits() {
    SlotBoard b;
    MathEffect list[20] = {MathEffect(1, 0), MathEffect(1, 0), MathEffect(1, 0), MathEffect(1, 0), MathEffect(1, 0),
                           MathEffect(1, 0), MathEffect(1, 0), MathEffect(1, 0), MathEffect(1, 0), MathEffect(1, 0),
                           MathEffect(1, 0), MathEffect(1, 0), MathEffect(1, 0), MathEffect(1, 0), MathEffect(1, 0),
                           MathEffect(1, 0), MathEffect(1, 0), MathEffect(1, 0), MathEffect(1, 0), MathEffect(1, 0)};
    CHECK(!b.SetStandalone(nullptr), "nullptr is refused");
    int accepted = 0;
    for (int i = 0; i < 20; i++) accepted += b.SetStandalone(&list[i]) ? 1 : 0;
    CHECK(accepted == 16, "the list holds 16 and then says no");
    CHECK(b.SetStandalone(&list[0]), "registering the same effect twice is harmless");
}

static void test_lineup() {
    MathEffect a(2, 0), c(1, 5), d(3, 1), e(1, -1);
    BaseEffectModule *fx[5] = {&a, &c, nullptr, nullptr, nullptr};
    SlotBoard b;
    b.Init(kSR, false, fx, 0b01); // a on, c off
    runSettled(b, 1.0f);

    BaseEffectModule *next[5] = {&d, &a, &d, nullptr, &e}; // d repeated, c left out
    CHECK(b.RequestLineup(next), "lineup queued");
    runSettled(b, 1.0f);
    CHECK(b.GetEffectAt(0) == &d && !b.IsEnabled(0), "new effect arrives switched off");
    CHECK(b.GetEffectAt(1) == &a && b.IsEnabled(1), "kept effect moves and stays on");
    CHECK(b.GetEffectAt(2) == nullptr, "repeated effect kept only once");
    CHECK(b.GetEffectAt(3) == nullptr && b.GetEffectAt(4) == &e, "empty and last positions");
    CHECK(b.FindEffect(&c) < 0 && !c.IsEnabled(), "left-out effect removed and switched off");
    NEAR(runSettled(b, 1.0f), 2.0f, "only a (x2) is on");
}

static void test_preset() {
    MathEffect a(2, 0), c(1, 5), d(3, 1);
    BaseEffectModule *fx[5] = {&a, &c, nullptr, nullptr, nullptr};
    SlotBoard b;
    b.Init(kSR, false, fx, 0b01); // a on, c off
    runSettled(b, 1.0f);
    BaseEffectModule *next[5] = {&c, nullptr, &d, &a, nullptr};
    CHECK(b.RequestPreset(next, 0b00101), "preset queued"); // c on, d on, a off
    runSettled(b, 1.0f);
    CHECK(b.GetEffectAt(0) == &c && b.IsEnabled(0) && c.IsEnabled(), "kept effect takes the preset's on state");
    CHECK(b.GetEffectAt(2) == &d && b.IsEnabled(2), "new effect can arrive switched on");
    CHECK(b.GetEffectAt(3) == &a && !b.IsEnabled(3) && !a.IsEnabled(), "kept effect takes the preset's off state");
}

// One echo after another, `gap` samples apart, each `feedback` times the last; plus the dry sound. Clears
// itself when switched on, as some of the real ones do.
class EchoEffect : public BaseEffectModule {
  public:
    EchoEffect(int gap, float feedback) : m_line(gap, 0.0f), m_feedback(feedback) {}
    void ProcessMono(float in) override {
        processCalls++;
        const float echo = m_line[m_at];
        m_line[m_at] = in + echo * m_feedback;
        m_at = (m_at + 1) % m_line.size();
        m_audioLeft = m_audioRight = in + echo;
    }
    void SetEnabled(bool on) override {
        if (on && !IsEnabled()) {
            std::fill(m_line.begin(), m_line.end(), 0.0f);
        }
        BaseEffectModule::SetEnabled(on);
    }
    int processCalls = 0;

  private:
    std::vector<float> m_line;
    size_t m_at = 0;
    float m_feedback;
};

static float runPeak(SlotBoard &b, float in, float seconds) {
    float l = 0, r = 0, peak = 0;
    for (int i = 0; i < (int)(seconds * kSR); i++) {
        b.Process(in, in, l, r);
        peak = std::fmax(peak, std::fabs(l));
    }
    return peak;
}

static void test_tails_ring_out() {
    EchoEffect echo(24000, 0.5f), forever(24000, 1.0f), cut(24000, 0.5f);
    BaseEffectModule *fx[5] = {&echo, nullptr, nullptr, nullptr, nullptr};
    SlotBoard b;
    CHECK(b.SetRingsOut(&echo) && b.SetRingsOut(&forever) && b.SetRingsOut(&echo) && !b.SetRingsOut(nullptr), "registered");
    b.Init(kSR, false, fx);
    b.ToggleSlot(0);
    runPeak(b, 0.0f, 0.2f);
    runPeak(b, 0.4f, 0.1f); // a short note
    b.ToggleSlot(0);
    NEAR(runPeak(b, 0.0f, 0.1f), 0.0f, "nothing until the first echo");
    CHECK(!b.IsEnabled(0), "off");
    NEAR(b.GetLedBrightness(0), 0.0f, "light out");
    CHECK(runPeak(b, 0.0f, 0.5f) > 0.39f, "the echo still comes");
    // New playing goes through dry and makes no new echo. (Let the second echo pass first.)
    runPeak(b, 0.0f, 0.5f);
    float l, r;
    b.Process(0.25f, 0.25f, l, r);
    CHECK(l >= 0.25f && l < 0.36f, "dry sound at full level under the tail");
    CHECK(echo.IsEnabled(), "not told it is off while it rings");
    runPeak(b, 0.0f, 12.0f);
    CHECK(!echo.IsEnabled(), "told once it has died away");
    const int calls = echo.processCalls;
    runPeak(b, 0.1f, 0.5f);
    CHECK(echo.processCalls == calls, "then costs nothing");

    // Back on in the middle of its echoes: they carry on.
    b.ToggleSlot(0);
    runPeak(b, 0.0f, 0.2f);
    runPeak(b, 0.4f, 0.1f);
    b.ToggleSlot(0);
    runPeak(b, 0.0f, 0.1f);
    b.ToggleSlot(0);
    CHECK(runPeak(b, 0.0f, 0.5f) > 0.39f, "switched on again: echoes not cleared");

    // A preset that has it off, in another place: rings on there.
    runPeak(b, 0.4f, 0.1f);
    BaseEffectModule *moved[5] = {nullptr, nullptr, &echo, nullptr, nullptr};
    b.RequestPreset(moved, 0);
    runPeak(b, 0.0f, 0.1f);
    CHECK(!b.IsEnabled(2) && runPeak(b, 0.0f, 0.6f) > 0.3f, "rings on through a preset change");

    // An echo that never dies away is faded out in the end; the ordinary kind is cut as before.
    BaseEffectModule *other[5] = {&forever, &cut, nullptr, nullptr, nullptr};
    b.RequestPreset(other, 1);
    runPeak(b, 0.0f, 0.2f);
    runPeak(b, 0.4f, 0.1f);
    b.ToggleSlot(0);
    CHECK(runPeak(b, 0.0f, 14.0f) > 0.39f, "still going");
    runPeak(b, 0.0f, 5.0f);
    NEAR(runPeak(b, 0.0f, 1.0f), 0.0f, "faded out");
    CHECK(!forever.IsEnabled(), "and off");
    b.ToggleSlot(1);
    runPeak(b, 0.0f, 0.2f);
    runPeak(b, 0.4f, 0.1f);
    b.ToggleSlot(1);
    runPeak(b, 0.0f, 0.06f);
    NEAR(runPeak(b, 0.0f, 1.0f), 0.0f, "not marked: cut when switched off");
}

// Switching an echo on and off never makes a jump bigger than the fade allows.
static void test_tails_are_smooth() {
    EchoEffect echo(9600, 0.6f);
    BaseEffectModule *fx[5] = {&echo, nullptr, nullptr, nullptr, nullptr};
    SlotBoard b;
    b.SetRingsOut(&echo);
    b.Init(kSR, false, fx);
    float last = 0, worst = 0;
    for (int i = 0; i < 48000 * 4; i++) {
        if (i % 7000 == 3000) {
            b.ToggleSlot(0);
        }
        const float in = 0.2f * std::sin(6.2831853f * 100.0f * i / kSR);
        float l, r;
        b.Process(in, in, l, r);
        worst = std::fmax(worst, std::fabs(l - last));
        last = l;
    }
    CHECK(worst < 0.02f, "no clicks");
}

int main() {
    test_series_order_and_move();
    test_move_insert_semantics();
    test_toggle_and_travelling_state();
    test_bypassed_slot_not_processed();
    test_no_clicks();
    test_startup_fade_in();
    test_assign_and_duplicates();
    test_queue_and_stereo();
    test_standalone_holds_the_chain();
    test_standalone_never_overlaps_and_is_smooth();
    test_only_one_standalone();
    test_standalone_starting_state_and_moves();
    test_standalone_registration_limits();
    test_lineup();
    test_preset();
    test_tails_ring_out();
    test_tails_are_smooth();
    if (g_failures == 0) std::printf("All SlotBoard tests passed\n");
    return g_failures == 0 ? 0 : 1;
}
