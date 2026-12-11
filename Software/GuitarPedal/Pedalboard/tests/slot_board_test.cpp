// Host-side tests for SlotBoard. Build and run with ./run_tests.sh
#include "../jog_navigator.h"
#include "../slot_board.h"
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

static void test_jog_navigator() {
    MathEffect a(1, 0), b2(1, 0), c(1, 0), d(1, 0), e(1, 0);
    BaseEffectModule *fx[5] = {&a, &b2, &c, &d, &e};
    SlotBoard board;
    board.Init(kSR, true, fx);
    JogNavigator jog;
    jog.Init(kSR);
    const size_t blk = 48;

    CHECK(!jog.IsAwake(), "selection starts asleep");
    jog.Update(+1, false, blk, board);
    CHECK(jog.IsAwake() && jog.Selected() == 0, "first turn only wakes the selection");
    jog.Update(+1, false, blk, board);
    jog.Update(+1, false, blk, board);
    CHECK(jog.Selected() == 2, "turning moves the selection");
    jog.Update(+1, false, blk, board);
    jog.Update(+1, false, blk, board);
    jog.Update(+1, false, blk, board);
    CHECK(jog.Selected() == 4, "selection stops at the last slot");
    jog.Update(-1, false, blk, board);
    CHECK(jog.Selected() == 3, "and moves back");

    // Press and turn carries the effect.
    jog.Update(-1, true, blk, board);
    CHECK(jog.Selected() == 2, "selection follows a carried effect");
    runSettled(board, 0.0f);
    CHECK(board.GetEffectAt(2) == &d && board.GetEffectAt(3) == &c, "pressed turn moved the effect from 3 to 2");

    // Edge: pressed turn at the end of the row does nothing.
    for (int i = 0; i < 4; i++) jog.Update(-1, false, blk, board);
    CHECK(jog.Selected() == 0, "selection reaches the first slot");
    jog.Update(-1, true, blk, board);
    CHECK(jog.Selected() == 0 && !board.IsBusy(), "no move off the end of the row");

    // LED flash only while awake and only on the selected slot.
    bool sawHigh = false, sawLow = false;
    for (int i = 0; i < 400; i++) {
        jog.Update(0, false, blk, board);
        float v = jog.LedLevel(0, 0.5f);
        if (v == 1.0f) sawHigh = true;
        if (v == 0.0f) sawLow = true;
        NEAR(jog.LedLevel(3, 0.5f), 0.5f, "other LEDs keep their normal level");
        if (!jog.IsAwake()) break;
    }
    CHECK(sawHigh && sawLow, "selected LED flashes while awake");
    for (int i = 0; i < 4000 && jog.IsAwake(); i++) jog.Update(0, false, blk, board);
    CHECK(!jog.IsAwake(), "selection falls asleep after about two seconds");
    NEAR(jog.LedLevel(0, 0.5f), 0.5f, "asleep: LEDs show plain state");

    // A pressed turn on a sleeping selection must not move anything.
    jog.Update(+1, true, blk, board);
    CHECK(jog.Selected() == 0 && !board.IsBusy(), "pressed turn on a sleeping selection only wakes it");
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
    test_jog_navigator();
    if (g_failures == 0) std::printf("All SlotBoard and JogNavigator tests passed\n");
    return g_failures == 0 ? 0 : 1;
}
