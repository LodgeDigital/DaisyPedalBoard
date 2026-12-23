#pragma once
#include <atomic>
#include <stdint.h>

namespace bkshepherd {

/** Guitar tuner. The audio callback hands it the guitar with Write(), which only filters and stores a
    quarter of the samples; the pitch is worked out in the main loop by Read(). It finds how far the
    waveform has to slide along to line up with itself again (McLeod's normalised autocorrelation),
    then measures that over several cycles for accuracy. Works from about 40 Hz to 1 kHz. */
class Tuner {
  public:
    struct Reading {
        bool heard = false; // false: too quiet, or not one clear note
        int note = 0;       // MIDI note number (69 = A at 440 Hz)
        float cents = 0.0f; // how far off that note: -50 (flat) to +50 (sharp)
        float hz = 0.0f;
    };

    /** Before audio starts. */
    void Init(float sampleRate);
    /** Main loop: forget what was heard before (when the tuner is opened). */
    void Reset();
    /** Audio callback: one sample of the guitar. */
    void Write(float in);
    /** Main loop: the note now. Takes a few milliseconds, so call it 20 times a second or so. */
    Reading Read();

    /** Name of a MIDI note, without its octave: "A", "A#"... */
    static const char *NoteName(int note);

  private:
    static constexpr int kDecimate = 4;
    static constexpr int kWindow = 1024;    // samples compared, about 85 ms
    static constexpr int kMaxSlide = 720;   // furthest slide used
    static constexpr int kSamples = kWindow + kMaxSlide;
    static constexpr uint32_t kRing = 4096; // a power of two, well over kSamples

    struct LowPass { // second order
        float b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void Set(float hz, float q, float sampleRate);
        float Process(float in);
    };
    float Match(int slide) const;
    bool PeakNear(float slide, int reach, float &at, float &height) const;

    LowPass m_low[2];
    float m_dc = 0.0f, m_dcRate = 0.0f;
    int m_skip = 0;
    float m_rate = 12000.0f; // of the stored samples
    float m_ring[kRing] = {};
    std::atomic<uint32_t> m_written{0};
    uint32_t m_from = 0;     // samples before this belong to an earlier session
    float m_line[kSamples] = {};
    float m_match[kMaxSlide + 2] = {};
};

/** Steadies the tuner's needle. A string's pitch wavers a few cents all the time: near the note the needle takes
    a slow average of that, but it hurries when the reading stays off to one side, as when a peg is turned. */
class TunerNeedle {
  public:
    void Reset() { m_count = m_side = 0; }
    /** Each reading that was heard, about every 50 ms. */
    void Add(const Tuner::Reading &reading);
    int Note() const { return m_note; }
    float Cents() const { return m_at - 100.0f * (float)m_note; } // can pass 50 a little, so the note doesn't flicker

  private:
    static constexpr int kKept = 5;
    void JumpTo(float at);

    float m_last[kKept] = {}; // hundredths of a semitone, MIDI note 0 = 0
    int m_count = 0, m_note = 0;
    int m_side = 0; // how many readings in a row were above (+) or below (-) the needle
    float m_at = 0.0f;
};

} // namespace bkshepherd
