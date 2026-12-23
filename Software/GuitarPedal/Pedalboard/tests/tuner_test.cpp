// Host-side test of the tuner's pitch detection, on made-up guitar strings.
#include "../tuner.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

using bkshepherd::Tuner;
static int g_failures = 0;
#define CHECK(cond, ...) \
    do { if (!(cond)) { g_failures++; std::printf("FAIL line %d: ", __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static Tuner s_tuner;

// A plucked string: harmonics that die away, the higher ones quicker, plus hiss and mains hum.
// `first` is the strength of the fundamental (a pickup near the bridge hears little of it).
static Tuner::Reading Play(double hz, double level, double first, double hiss, double hum, double seconds = 0.5) {
    s_tuner.Init(48000);
    s_tuner.Reset();
    for (int i = 0; i < (int)(48000 * seconds); i++) {
        const double t = i / 48000.0;
        double v = 0;
        for (int h = 1; h <= 12 && h * hz < 20000; h++) {
            v += (h == 1 ? first : 1.0 / h) * std::exp(-t * 0.8 * h) * std::sin(6.283185307 * hz * h * t + h * h);
        }
        v = v * level + hiss * (std::rand() / (double)RAND_MAX * 2 - 1) + hum * std::sin(6.283185307 * 50 * t) + 0.01;
        s_tuner.Write((float)v);
    }
    return s_tuner.Read();
}

using bkshepherd::TunerNeedle;
static double Random() { return std::rand() / (double)RAND_MAX * 2 - 1; }
static Tuner::Reading At(double note) {
    Tuner::Reading r;
    r.heard = true;
    r.note = (int)std::floor(note + 0.5);
    r.cents = (float)((note - r.note) * 100);
    return r;
}
static double Shown(const TunerNeedle &n) { return n.Note() + n.Cents() / 100.0; }

static void TestNeedle() {
    // Wavering 6 cents either way (what the bench showed as 1 cm), at several speeds, plus a cent of noise.
    double most = 0, before = 0;
    for (double speed : {0.7, 1.0, 2.0, 3.0, 5.0, 7.0}) {
        TunerNeedle n;
        double old = 0;
        for (int i = 0; i < 400; i++) {
            const double cents = 6 * std::sin(6.283185307 * speed * i * 0.05 + 0.3) + Random();
            n.Add(At(45 + cents / 100));
            old += 0.4 * (cents - old);
            if (i > 60) {
                most = std::fmax(most, std::fabs(Shown(n) - 45) * 100);
                before = std::fmax(before, std::fabs(old));
            }
        }
    }
    std::printf("Needle: a 6 cent waver shows as %.1f (%.1f before)\n", most, before);
    CHECK(most < 2.5, "waver shows as %.2f cents", most);

    // Turning a peg: how long until the needle is within 2 cents of where the string now is.
    for (double step : {-40.0, -15.0, 8.0, 4.0}) {
        TunerNeedle n;
        for (int i = 0; i < 100; i++) {
            n.Add(At(45 + step / 100 + Random() / 100));
        }
        int took = 0;
        for (int i = 1; i <= 100; i++) {
            n.Add(At(45 + Random() / 100));
            took = std::fabs(Shown(n) - 45) * 100 > 2 ? i : took;
        }
        std::printf("Needle: %+.0f cents takes %.2f s\n", step, (took + 1) * 0.05);
        CHECK(took < 24, "%.0f cents took %d readings", step, took);
    }
    // Winding steadily, 15 cents a second: it keeps up.
    TunerNeedle n;
    double behind = 0;
    for (int i = 0; i < 80; i++) {
        const double note = 44.6 + i * 0.0075;
        n.Add(At(note));
        behind = i > 30 ? std::fmax(behind, std::fabs(note - Shown(n)) * 100) : 0;
    }
    std::printf("Needle: %.1f cents behind while winding\n", behind);
    CHECK(behind < 5 && n.Note() == 45, "%.1f behind", behind);
    const double was = Shown(n);
    n.Add(At(57));
    CHECK(std::fabs(Shown(n) - was) < 0.03, "one wild reading does nothing");
    n.Add(At(50.1));
    n.Add(At(50.1));
    CHECK(n.Note() == 50 && std::fabs(n.Cents() - 10) < 0.1, "the next string shows at once");
    n.Reset();
    n.Add(At(40.2));
    CHECK(n.Note() == 40, "and after a silence");
    int changes = 0, last = 40;
    for (int i = 0; i < 400; i++) {
        n.Add(At(40.5 + 0.04 * std::sin(i * 0.3)));
        changes += n.Note() != last;
        last = n.Note();
    }
    CHECK(changes <= 1, "the note doesn't flicker half way between two: %d", changes);
}

int main() {
    TestNeedle();
    double worst = 0;
    // Low B of a seven-string up to the high E's 12th fret, each up to 45 cents out either way.
    const int notes[] = {35, 36, 38, 39, 40, 45, 50, 55, 59, 64, 69, 76};
    for (int note : notes) {
        for (int cents = -45; cents <= 45; cents += 5) {
            for (double first : {1.0, 0.3}) {
                for (double level : {0.3, 0.02}) {
                    const double hz = 440 * std::pow(2, (note - 69 + cents / 100.0) / 12);
                    const Tuner::Reading r = Play(hz, level, first, level * 0.02, 0.0005);
                    const double off = std::fabs(r.cents - cents);
                    CHECK(r.heard && r.note == note && off < 1.5, "note %d %+d cents, level %.2f: heard %d note %d %+.2f", note, cents, level,
                          r.heard, r.note, r.cents);
                    if (r.heard && r.note == note && off > worst) {
                        worst = off;
                    }
                }
            }
        }
    }
    CHECK(!Play(110, 0, 1, 0, 0).heard, "silence");
    CHECK(!Play(110, 0, 1, 0.02, 0).heard, "hiss is not a note");
    CHECK(!Play(110, 0, 1, 0.0005, 0.0005).heard, "faint hum is not a note");
    CHECK(!Play(110, 0.3, 1, 0, 0, 0.05).heard, "waits for enough sound");
    s_tuner.Reset();
    CHECK(!s_tuner.Read().heard, "starts afresh when opened again");
    CHECK(!std::strcmp(Tuner::NoteName(40), "E") && !std::strcmp(Tuner::NoteName(70), "A#"), "names");
    if (g_failures == 0) {
        std::printf("All tuner tests passed (worst error %.2f cents)\n", worst);
    }
    return g_failures != 0;
}
