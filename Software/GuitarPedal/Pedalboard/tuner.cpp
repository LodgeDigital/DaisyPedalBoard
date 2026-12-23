#include "tuner.h"
#include <math.h>

namespace bkshepherd {

namespace {
constexpr float kLowestHz = 38.0f, kHighestHz = 1050.0f;
// Quieter than this (RMS, 1 = full scale) counts as silence. A guess, to set on the bench.
constexpr float kQuietest = 0.0015f;
// How well the waveform must line up with itself (1 = perfectly) to count as one clear note.
constexpr float kClearest = 0.90f;
} // namespace

void Tuner::LowPass::Set(float hz, float q, float sampleRate) {
    const float w = 2.0f * 3.14159265f * hz / sampleRate, alpha = sinf(w) / (2.0f * q), c = cosf(w), a0 = 1.0f + alpha;
    b0 = b2 = (1.0f - c) * 0.5f / a0;
    b1 = (1.0f - c) / a0;
    a1 = -2.0f * c / a0;
    a2 = (1.0f - alpha) / a0;
    z1 = z2 = 0.0f;
}

float Tuner::LowPass::Process(float in) {
    const float out = b0 * in + z1;
    z1 = b1 * in - a1 * out + z2;
    z2 = b2 * in - a2 * out;
    return out;
}

void Tuner::Init(float sampleRate) {
    m_rate = sampleRate / (float)kDecimate;
    // Together a fourth-order Butterworth: takes off the harmonics and hiss that aren't needed.
    m_low[0].Set(1200.0f, 0.5412f, sampleRate);
    m_low[1].Set(1200.0f, 1.3066f, sampleRate);
    m_dcRate = 2.0f * 3.14159265f * 15.0f / sampleRate;
}

void Tuner::Reset() { m_from = m_written.load(std::memory_order_acquire); }

void Tuner::Write(float in) {
    m_dc += (in - m_dc) * m_dcRate;
    const float out = m_low[1].Process(m_low[0].Process(in - m_dc));
    if (++m_skip < kDecimate) {
        return;
    }
    m_skip = 0;
    const uint32_t at = m_written.load(std::memory_order_relaxed);
    m_ring[at % kRing] = out;
    m_written.store(at + 1, std::memory_order_release);
}

// How well the samples line up with themselves `slide` samples later: 1 = perfectly, 0 = not at all.
float Tuner::Match(int slide) const {
    float product = 0.0f, power = 0.0f;
    const float *a = m_line, *b = m_line + slide;
    for (int i = 0; i < kWindow; i++) {
        product += a[i] * b[i];
        power += a[i] * a[i] + b[i] * b[i];
    }
    return power > 0.0f ? 2.0f * product / power : 0.0f;
}

// The best match within `reach` of a slide, placed between samples by fitting a curve to its neighbours.
bool Tuner::PeakNear(float slide, int reach, float &at, float &height) const {
    const int middle = (int)(slide + 0.5f);
    if (middle - reach - 1 < 0 || middle + reach + 1 > kMaxSlide) {
        return false;
    }
    int best = middle - reach;
    float left = Match(best - 1), here = Match(best), right = Match(best + 1);
    float bestLeft = left, bestHere = here, bestRight = right;
    for (int s = best + 1; s <= middle + reach; s++) {
        left = here;
        here = right;
        right = Match(s + 1);
        if (here > bestHere) {
            best = s;
            bestLeft = left;
            bestHere = here;
            bestRight = right;
        }
    }
    const float curve = bestLeft - 2.0f * bestHere + bestRight;
    if (bestHere < bestLeft || bestHere < bestRight || curve >= 0.0f) {
        return false; // still climbing at the edge: not a peak
    }
    const float shift = 0.5f * (bestLeft - bestRight) / curve;
    at = (float)best + shift;
    height = bestHere - 0.25f * (bestLeft - bestRight) * shift;
    return true;
}

Tuner::Reading Tuner::Read() {
    Reading reading;
    const uint32_t end = m_written.load(std::memory_order_acquire);
    if (end - m_from < (uint32_t)kSamples) {
        return reading;
    }
    float power = 0.0f;
    for (int i = 0; i < kSamples; i++) {
        m_line[i] = m_ring[(end - kSamples + (uint32_t)i) % kRing];
        power += m_line[i] * m_line[i];
    }
    if (power < kQuietest * kQuietest * (float)kSamples) {
        return reading;
    }

    // One cycle: the first good match after the waveform has slid clear of itself. "Good" is nearly as
    // good as the best, so that the match two cycles along (an octave down) is not taken instead.
    const int longest = (int)(m_rate / kLowestHz), shortest = (int)(m_rate / kHighestHz);
    float best = 0.0f;
    bool clear = false;
    for (int s = 1; s <= longest + 1; s++) {
        m_match[s] = Match(s);
        clear = clear || m_match[s] < 0.0f;
        if (clear && s >= shortest && m_match[s] > best) {
            best = m_match[s];
        }
    }
    if (best < kClearest) {
        return reading;
    }
    int first = 0;
    clear = false;
    for (int s = 1; s <= longest && first == 0; s++) {
        clear = clear || m_match[s] < 0.0f;
        if (clear && s >= shortest && m_match[s] >= 0.93f * best && m_match[s] >= m_match[s - 1] && m_match[s] > m_match[s + 1]) {
            first = s;
        }
    }
    float cycle = 0.0f, height = 0.0f;
    if (first == 0 || !PeakNear((float)first, 1, cycle, height)) {
        return reading;
    }
    // The same over 2, 4, 8... cycles: the error is shared between them.
    for (int cycles = 2; (float)cycles * cycle < (float)(kMaxSlide - 4); cycles *= 2) {
        float at = 0.0f;
        if (!PeakNear((float)cycles * cycle, 2, at, height) || height < 0.8f) {
            break;
        }
        cycle = at / (float)cycles;
    }

    reading.hz = m_rate / cycle;
    const float exact = 69.0f + 12.0f * log2f(reading.hz / 440.0f);
    reading.note = (int)floorf(exact + 0.5f);
    reading.cents = (exact - (float)reading.note) * 100.0f;
    reading.heard = true;
    return reading;
}

void TunerNeedle::JumpTo(float at) {
    m_at = at;
    m_note = (int)floorf(at / 100.0f + 0.5f);
    m_side = 0;
}

void TunerNeedle::Add(const Tuner::Reading &reading) {
    const float now = 100.0f * (float)reading.note + reading.cents;
    for (int i = kKept - 1; i > 0; i--) {
        m_last[i] = m_last[i - 1];
    }
    m_last[0] = now;
    if (m_count < kKept) {
        m_count++;
    }
    if (m_count == 1) {
        JumpTo(now);
        return;
    }
    // Another string: two readings that agree with each other, but are far from the needle.
    if (fabsf(now - m_at) > 70.0f && fabsf(now - m_last[1]) < 30.0f) {
        m_count = 2;
        JumpTo(now);
        return;
    }
    // The middle one of the last few, so that a single wild reading does nothing.
    float sorted[kKept];
    for (int i = 0; i < m_count; i++) {
        int j = i;
        for (; j > 0 && sorted[j - 1] > m_last[i]; j--) {
            sorted[j] = sorted[j - 1];
        }
        sorted[j] = m_last[i];
    }
    const float off = sorted[m_count / 2] - m_at;
    m_side = off > 0.0f ? (m_side > 0 ? m_side + 1 : 1) : (m_side < 0 ? m_side - 1 : -1);

    // The share of the way to go each time: a little near the note, more when far off or off to one side for long.
    const float far = (fabsf(off) - 7.0f) / 13.0f, longFor = ((float)(m_side < 0 ? -m_side : m_side) - 10.0f) / 10.0f;
    float hurry = far > longFor ? far : longFor;
    hurry = hurry < 0.0f ? 0.0f : (hurry > 1.0f ? 1.0f : hurry);
    m_at += off * (0.05f + 0.35f * hurry);
    if (fabsf(Cents()) > 55.0f) {
        m_note = (int)floorf(m_at / 100.0f + 0.5f);
    }
}

const char *Tuner::NoteName(int note) {
    static const char *const kNames[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return kNames[((note % 12) + 12) % 12];
}

} // namespace bkshepherd
