#include "pedal_art.h"
#include "pedal_art_text.h"
#include <math.h>
#include <string.h>

namespace pedal_art {
namespace {

constexpr int S = kSuper;
constexpr int SW = kW * S, SH = kH * S, N = SW * SH;

// The surface being built (all in scratch memory).
struct Surface {
    float *h, *ar, *ag, *ab, *spec, *shine, *tmp1, *tmp2, *tmp3;
};

// A rectangle of the scaled picture to work on (inclusive start, exclusive end), so each part only
// touches the pixels near it: the Seed is far slower than a PC, and most of the time went on whole-
// picture passes for small parts like knobs.
struct Area {
    int i0, j0, i1, j1;
};

// Area covering card pixels x0..x1, y0..y1 plus a margin, clipped to the picture.
inline Area Around(float x0, float y0, float x1, float y1, float margin) {
    auto clip = [](int v, int hi) { return v < 0 ? 0 : (v > hi ? hi : v); };
    return {clip((int)floorf((x0 - margin) * S), SW), clip((int)floorf((y0 - margin) * S), SH),
            clip((int)ceilf((x1 + margin + 1) * S), SW), clip((int)ceilf((y1 + margin + 1) * S), SH)};
}
constexpr Area kAll = {0, 0, SW, SH};

inline float Clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
inline float Smooth(float t) {
    t = Clamp01(t);
    return t * t * (3 - 2 * t);
}

// Signed distance (unscaled pixels) to a rounded rectangle with inclusive corners, negative inside.
inline float RRect(float x, float y, float x0, float y0, float x1, float y1, float r) {
    const float cx = (x0 + x1 + 1) * 0.5f, cy = (y0 + y1 + 1) * 0.5f;
    const float hx = (x1 - x0 + 1) * 0.5f - r, hy = (y1 - y0 + 1) * 0.5f - r;
    const float qx = fabsf(x - cx) - hx, qy = fabsf(y - cy) - hy;
    const float ox = qx > 0 ? qx : 0, oy = qy > 0 ? qy : 0;
    const float in = qx > qy ? qx : qy;
    return sqrtf(ox * ox + oy * oy) + (in < 0 ? in : 0) - r;
}

inline float Circle(float x, float y, float cx, float cy, float r) { return sqrtf((x - cx) * (x - cx) + (y - cy) * (y - cy)) - r; }

// Pixel centre in unscaled card coordinates.
inline float PX(int i) { return (i + 0.5f) / S; }

// Small deterministic random numbers (the picture must look the same every start-up).
struct Rng {
    uint32_t s;
    float Uniform() {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return (s >> 8) * (1.0f / 16777216.0f);
    }
    float Normal() { // sum of 4 uniforms: close enough to a bell curve for paint grain
        return (Uniform() + Uniform() + Uniform() + Uniform() - 2.0f) * 1.732f;
    }
};

// One box-blur pass along a line of n values with stride, radius r (in place, using line buffer).
void BoxLine(float *p, int n, int stride, int r, float *line) {
    if (r <= 0) {
        return;
    }
    for (int i = 0; i < n; i++) {
        line[i] = p[i * stride];
    }
    float sum = 0;
    const float inv = 1.0f / (2 * r + 1);
    for (int i = -r; i <= r; i++) {
        sum += line[i < 0 ? 0 : (i >= n ? n - 1 : i)];
    }
    for (int i = 0; i < n; i++) {
        p[i * stride] = sum * inv;
        const int add = i + r + 1, sub = i - r;
        sum += line[add >= n ? n - 1 : add] - line[sub < 0 ? 0 : sub];
    }
}

// One vertical box-blur pass over an area, working a row at a time (columns would jump through
// memory, which is slow from the Seed's SDRAM). copy: scratch the size of the picture.
void BoxRows(float *p, const Area &a, int r, float *copy, float *sum) {
    if (r <= 0) {
        return;
    }
    const int w = a.i1 - a.i0, h = a.j1 - a.j0;
    for (int j = 0; j < h; j++) {
        memcpy(copy + j * w, p + (a.j0 + j) * SW + a.i0, sizeof(float) * w);
    }
    auto row = [&](int j) { return copy + (j < 0 ? 0 : (j >= h ? h - 1 : j)) * w; };
    memset(sum, 0, sizeof(float) * w);
    for (int j = -r; j <= r; j++) {
        const float *src = row(j);
        for (int i = 0; i < w; i++) {
            sum[i] += src[i];
        }
    }
    const float inv = 1.0f / (2 * r + 1);
    for (int j = 0; j < h; j++) {
        float *dst = p + (a.j0 + j) * SW + a.i0;
        const float *add = row(j + r + 1), *sub = row(j - r);
        for (int i = 0; i < w; i++) {
            dst[i] = sum[i] * inv;
            sum[i] += add[i] - sub[i];
        }
    }
}

// Gaussian blur (three box passes) with sigma in scaled pixels along x and y, over an area.
// line: max(SW, SH) floats; copy: a picture's worth.
void Blur(float *p, float sx, float sy, float *line, float *copy, const Area &a = kAll) {
    const int rx = (int)(sqrtf(12 * sx * sx / 3 + 1) / 2), ry = (int)(sqrtf(12 * sy * sy / 3 + 1) / 2);
    float sum[SW];
    for (int pass = 0; pass < 3; pass++) {
        for (int y = a.j0; y < a.j1; y++) {
            BoxLine(p + y * SW + a.i0, a.i1 - a.i0, 1, rx, line);
        }
        BoxRows(p, a, ry, copy, sum);
    }
}

void Paint(Surface &s, int i, float r, float g, float b, float spec, float shine) {
    s.ar[i] = r;
    s.ag[i] = g;
    s.ab[i] = b;
    s.spec[i] = spec;
    s.shine[i] = shine;
}

// Soft shadow cast by a raised shape (given by its distance function) onto everything around it.
// box: the shape's extent in card pixels (x0, y0, x1, y1).
template <typename Shape>
void CastShadow(Surface &s, Shape shape, const float box[4], float dx, float dy, float blur, float strength, float *line) {
    const Area a = Around(box[0], box[1], box[2] + dx, box[3] + dy, blur * 3 + 2);
    for (int j = a.j0; j < a.j1; j++) {
        for (int i = a.i0; i < a.i1; i++) {
            s.tmp1[j * SW + i] = shape(PX(i) - dx, PX(j) - dy) < 0 ? 1.0f : 0.0f;
        }
    }
    Blur(s.tmp1, blur * S, blur * S, line, s.tmp3, a);
    for (int j = a.j0; j < a.j1; j++) {
        for (int i = a.i0; i < a.i1; i++) {
            if (shape(PX(i), PX(j)) >= 0) {
                const float k = 1 - strength * s.tmp1[j * SW + i];
                s.ar[j * SW + i] *= k;
                s.ag[j * SW + i] *= k;
                s.ab[j * SW + i] *= k;
            }
        }
    }
}

} // namespace

int KnobX(int k, int count) { return kW / 2 + (int)((k - (count - 1) * 0.5f) * 58); }

void Render(uint8_t r8, uint8_t g8, uint8_t b8, int knobs, bool expand, uint16_t *out, float *scratch) {
    Surface s;
    float *p = scratch;
    s.h = p, p += N;
    s.ar = p, p += N;
    s.ag = p, p += N;
    s.ab = p, p += N;
    s.spec = p, p += N;
    s.shine = p, p += N;
    s.tmp1 = p, p += N;
    s.tmp2 = p, p += N;
    s.tmp3 = p;
    float line[SW > SH ? SW : SH];
    memset(s.h, 0, sizeof(float) * N);
    memset(s.ar, 0, sizeof(float) * N * 3);
    memset(s.spec, 0, sizeof(float) * N);
    for (int i = 0; i < N; i++) {
        s.shine[i] = 30;
    }

    const float cr = r8 / 255.0f, cg = g8 / 255.0f, cb = b8 / 255.0f;
    Rng rng{0x2468ACE1u};

    // Painted metal body: bevelled edge, slightly lighter towards the top, a little grain.
    for (int j = 0; j < SH; j++) {
        const float y = PX(j), grad = 1.08f - 0.16f * y / kH;
        for (int i = 0; i < SW; i++) {
            const int k = j * SW + i;
            const float d = RRect(PX(i), y, 0, 0, kW - 1, kH - 1, 14);
            if (d < 0) {
                s.h[k] += Smooth(-d / 7) * 6 * S;
                const float grain = rng.Normal() * 0.012f;
                Paint(s, k, Clamp01(cr * grad + grain), Clamp01(cg * grad + grain), Clamp01(cb * grad + grain), 0.55f, 60);
            }
        }
    }

    // Name plate: a black plate set into the body, with four rivets.
    const Area plate = Around(10, 117, kW - 11, 171, 1);
    for (int j = plate.j0; j < plate.j1; j++) {
        for (int i = plate.i0; i < plate.i1; i++) {
            const int k = j * SW + i;
            const float x = PX(i), y = PX(j);
            const float d = RRect(x, y, 10, 117, kW - 11, 171, 6);
            if (d < 0) {
                s.h[k] -= Smooth(-d / 2.5f) * 3 * S;
                Paint(s, k, 14 / 255.f, 14 / 255.f, 17 / 255.f, 0.35f, 25);
                static const float rx[2] = {17, kW - 18}, ry[2] = {123, 165};
                for (float cx : rx) {
                    for (float cy : ry) {
                        const float dr = Circle(x, y, cx, cy, 2.2f);
                        if (dr < 0) {
                            s.h[k] += Smooth(-dr / 2) * 1.5f * S;
                            Paint(s, k, 120 / 255.f, 120 / 255.f, 126 / 255.f, 0.8f, 40);
                        }
                    }
                }
            }
        }
    }

    // Footplate: raised brushed metal, casting a shadow, with a recessed ribbed rubber pad and two screws.
    auto foot = [](float x, float y) { return RRect(x, y, 10, 180, kW - 11, 288, 8); };
    static const float kFootBox[4] = {10, 180, kW - 11, 288};
    CastShadow(s, foot, kFootBox, 2, 3, 3, 0.55f, line);
    // Brushing: noise smeared out sideways (only over the footplate).
    const Area fa = Around(10, 180, kW - 11, 288, 1);
    for (int j = fa.j0; j < fa.j1; j++) {
        for (int i = fa.i0; i < fa.i1; i++) {
            s.tmp2[j * SW + i] = rng.Normal();
        }
    }
    Blur(s.tmp2, 18.0f * S, 0.4f * S, line, s.tmp3, fa);
    {
        double sum2 = 0;
        for (int j = fa.j0; j < fa.j1; j++) {
            for (int i = fa.i0; i < fa.i1; i++) {
                sum2 += s.tmp2[j * SW + i] * s.tmp2[j * SW + i];
            }
        }
        const int count = (fa.i1 - fa.i0) * (fa.j1 - fa.j0);
        const float scale = 0.035f / sqrtf((float)(sum2 / count) + 1e-12f); // same strength as the mockup
        for (int j = fa.j0; j < fa.j1; j++) {
            for (int i = fa.i0; i < fa.i1; i++) {
                s.tmp2[j * SW + i] *= scale;
            }
        }
    }
    for (int j = fa.j0; j < fa.j1; j++) {
        for (int i = fa.i0; i < fa.i1; i++) {
            const int k = j * SW + i;
            const float x = PX(i), y = PX(j);
            const float d = foot(x, y);
            if (d >= 0) {
                continue;
            }
            s.h[k] += Smooth(-d / 3) * 5 * S;
            const float m = Clamp01(0.66f + s.tmp2[k] * 0.25f - 0.10f * (y - 180) / 108);
            Paint(s, k, m, m, Clamp01(m * 1.03f), 0.9f, 35);
            const float dp = RRect(x, y, 20, 190, kW - 21, 254, 4);
            if (dp < 0) {
                const float ribs = 0.5f + 0.5f * sinf((y - 190) / 9.0f * 2 * 3.14159265f);
                s.h[k] -= Smooth(-dp / 2) * 2.5f * S - ribs * 1.6f * S;
                Paint(s, k, 30 / 255.f, 30 / 255.f, 33 / 255.f, 0.25f, 12);
            }
            static const float kScrewX[2] = {19.0f, kW - 20.0f};
            for (float sx : kScrewX) {
                const float ds = Circle(x, y, sx, 275, 5);
                if (ds < 0) {
                    s.h[k] += Smooth(-ds / 3) * 2 * S;
                    Paint(s, k, 150 / 255.f, 150 / 255.f, 156 / 255.f, 0.9f, 40);
                    if (fabsf(y - 275) < 0.8f && fabsf(x - sx) < 3.5f) {
                        s.h[k] -= 1.2f * S;
                    }
                }
            }
        }
    }

    // LED: chrome ring around a dark lens (the light itself is drawn live).
    auto ledOuter = [](float x, float y) { return Circle(x, y, kLedX, kLedY, 11); };
    static const float kLedBox[4] = {kLedX - 11, kLedY - 11, kLedX + 11, kLedY + 11};
    CastShadow(s, ledOuter, kLedBox, 1, 2, 1.5f, 0.5f, line);
    const Area la = Around(kLedBox[0], kLedBox[1], kLedBox[2], kLedBox[3], 1);
    for (int j = la.j0; j < la.j1; j++) {
        for (int i = la.i0; i < la.i1; i++) {
            const int k = j * SW + i;
            const float d = Circle(PX(i), PX(j), kLedX, kLedY, kLedLensR);
            if (d < 0) {
                Paint(s, k, 70 / 255.f, 8 / 255.f, 8 / 255.f, 0, 10);
            } else if (ledOuter(PX(i), PX(j)) < 0) {
                s.h[k] += 2 * S;
                Paint(s, k, 170 / 255.f, 170 / 255.f, 176 / 255.f, 0.9f, 50);
            }
        }
    }

    // Knobs: knurled skirt and domed cap (the pointer is drawn live).
    for (int n = 0; n < knobs; n++) {
        const float kx = (float)KnobX(n, knobs);
        auto outer = [kx](float x, float y) { return Circle(x, y, kx, kKnobY, kKnobR); };
        const float box[4] = {kx - kKnobR, kKnobY - kKnobR, kx + kKnobR, kKnobY + kKnobR};
        CastShadow(s, outer, box, 3, 4, 3, 0.7f, line);
        const Area ka = Around(box[0], box[1], box[2], box[3], 1);
        for (int j = ka.j0; j < ka.j1; j++) {
            for (int i = ka.i0; i < ka.i1; i++) {
                const int k = j * SW + i;
                const float x = PX(i), y = PX(j);
                const float d = outer(x, y);
                if (d >= 0) {
                    continue;
                }
                const float rr = sqrtf((x - kx) * (x - kx) + (y - kKnobY) * (y - kKnobY));
                s.h[k] += Smooth(-d / 2) * 9 * S;
                Paint(s, k, 24 / 255.f, 24 / 255.f, 26 / 255.f, 0.6f, 30);
                if (rr > kKnobCapR + 0.5f) {
                    const float ang = atan2f(y - kKnobY, x - kx);
                    s.h[k] += (0.5f + 0.5f * cosf(ang * 36)) * 0.8f * S;
                }
                if (rr < kKnobCapR) {
                    const float t = rr / kKnobCapR;
                    s.h[k] += (sqrtf(Clamp01(1 - t * t)) * 3 + 1) * S;
                    Paint(s, k, 34 / 255.f, 34 / 255.f, 37 / 255.f, 0.9f, 45);
                }
            }
        }
    }

    // Expand button: a black domed push button in a chrome ring, the LED's twin (arrows added by Card).
    if (expand) {
        auto rim = [](float x, float y) { return Circle(x, y, kExpandX + 0.5f, kExpandY + 0.5f, kExpandR + 0.5f); };
        const float box[4] = {kExpandX - kExpandR, kExpandY - kExpandR, kExpandX + kExpandR, kExpandY + kExpandR};
        CastShadow(s, rim, box, 1.5f, 2.5f, 2, 0.65f, line);
        const Area a = Around(box[0], box[1], box[2], box[3], 1);
        for (int j = a.j0; j < a.j1; j++) {
            for (int i = a.i0; i < a.i1; i++) {
                const int k = j * SW + i;
                const float d = rim(PX(i), PX(j));
                if (d >= 0) {
                    continue;
                }
                s.h[k] += 2 * S;
                Paint(s, k, 170 / 255.f, 170 / 255.f, 176 / 255.f, 0.9f, 50);
                if (d < -2.5f) {
                    s.h[k] += Smooth((-d - 2.5f) / 3) * 5 * S - 1.5f * S;
                    Paint(s, k, 30 / 255.f, 30 / 255.f, 33 / 255.f, 0.6f, 30);
                }
            }
        }
    }

    // Light it: normals from the height map, diffuse + gloss, ambient occlusion.
    const float lx = -0.45f, ly = -0.65f, lz = 0.62f;
    const float ll = sqrtf(lx * lx + ly * ly + lz * lz);
    const float Lx = lx / ll, Ly = ly / ll, Lz = lz / ll;
    float hx = Lx, hy = Ly, hz = Lz + 1;
    const float hl = sqrtf(hx * hx + hy * hy + hz * hz);
    hx /= hl, hy /= hl, hz /= hl;
    memcpy(s.tmp1, s.h, sizeof(float) * N);
    Blur(s.tmp1, 6.0f * S, 6.0f * S, line, s.tmp3);
    float lastNh = -1, lastShine = -1, lastPow = 0;
    for (int j = 0; j < SH; j++) {
        for (int i = 0; i < SW; i++) {
            const int k = j * SW + i;
            const float gx = 0.5f * (s.h[j * SW + (i < SW - 1 ? i + 1 : i)] - s.h[j * SW + (i > 0 ? i - 1 : i)]) * (i > 0 && i < SW - 1 ? 1.0f : 2.0f);
            const float gy = 0.5f * (s.h[(j < SH - 1 ? j + 1 : j) * SW + i] - s.h[(j > 0 ? j - 1 : j) * SW + i]) * (j > 0 && j < SH - 1 ? 1.0f : 2.0f);
            float nx = -gx, ny = -gy, nz = 1;
            const float nl = sqrtf(nx * nx + ny * ny + 1);
            nx /= nl, ny /= nl, nz /= nl;
            const float diff = fmaxf(nx * Lx + ny * Ly + nz * Lz, 0);
            const float nh = fmaxf(nx * hx + ny * hy + nz * hz, 0);
            // Flat areas give the same nh pixel after pixel: reuse the last power (powf is slow on the Seed).
            float spec = 0;
            if (s.spec[k] > 0) {
                if (nh != lastNh || s.shine[k] != lastShine) {
                    lastNh = nh, lastShine = s.shine[k], lastPow = powf(nh, lastShine);
                }
                spec = lastPow * s.spec[k];
            }
            float ao = 1 - (s.tmp1[k] - s.h[k]) * 0.06f / S;
            ao = ao < 0.55f ? 0.55f : (ao > 1 ? 1 : ao);
            const float lit = (0.45f + 0.9f * diff) * ao;
            s.ar[k] = Clamp01(s.ar[k] * lit + spec);
            s.ag[k] = Clamp01(s.ag[k] * lit + spec);
            s.ab[k] = Clamp01(s.ab[k] * lit + spec);
        }
    }

    // Scale down (average each S x S block) to RGB565.
    for (int y = 0; y < kH; y++) {
        for (int x = 0; x < kW; x++) {
            float r = 0, g = 0, b = 0;
            for (int dy = 0; dy < S; dy++) {
                for (int dx = 0; dx < S; dx++) {
                    const int k = (y * S + dy) * SW + x * S + dx;
                    r += s.ar[k], g += s.ag[k], b += s.ab[k];
                }
            }
            const float inv = 1.0f / (S * S);
            const int R = (int)(r * inv * 255 + 0.5f), G = (int)(g * inv * 255 + 0.5f), B = (int)(b * inv * 255 + 0.5f);
            out[y * kW + x] = (uint16_t)(((R >> 3) << 11) | ((G >> 2) << 5) | (B >> 3));
        }
    }
}

namespace {

// Blend a run-length coded coverage mask, centred on (cx, cy), onto the card in colour ink.
void Letter(uint16_t *card, const TextMask &m, int cx, int cy, uint16_t ink) {
    const int x0 = cx - m.w / 2, y0 = cy - m.h / 2;
    const int ir = ink >> 11, ig = (ink >> 5) & 63, ib = ink & 31;
    int pos = 0;
    for (const uint8_t *p = m.rle; pos < m.w * m.h; p++) {
        const int alpha = *p >> 4, run = (*p & 15) + 1;
        for (int n = 0; n < run; n++, pos++) {
            if (alpha == 0) {
                continue;
            }
            const int x = x0 + pos % m.w, y = y0 + pos / m.w;
            if (x < 0 || y < 0 || x >= kW || y >= kH) {
                continue;
            }
            uint16_t &c = card[y * kW + x];
            const int r = c >> 11, g = (c >> 5) & 63, b = c & 31;
            c = (uint16_t)(((r + (ir - r) * alpha / 15) << 11) | ((g + (ig - g) * alpha / 15) << 5) | (b + (ib - b) * alpha / 15));
        }
    }
}

// Two arrows pointing away from each other, up right and down left, on the expand button.
void DrawExpandArrows(uint16_t *card) {
    constexpr int kSub = 4;
    constexpr float kTip = 5.5f, kHead = 4.6f, kHalfLine = 0.85f;
    for (int y = kExpandY - 7; y <= kExpandY + 7; y++) {
        for (int x = kExpandX - 7; x <= kExpandX + 7; x++) {
            int covered = 0;
            for (int n = 0; n < kSub * kSub; n++) {
                float u = x - kExpandX - 0.5f + (n % kSub + 0.5f) / kSub, v = kExpandY + 0.5f - y - (n / kSub + 0.5f) / kSub;
                if (u + v < 0) { // the other arrow is the same one turned round
                    u = -u;
                    v = -v;
                }
                const bool head = u <= kTip && v <= kTip && u + v >= 2 * kTip - kHead;
                const bool shaft = fabsf(u - v) <= kHalfLine * 1.414f && u + v >= 2 && u + v <= 2 * kTip - 1.5f;
                covered += head || shaft ? 1 : 0;
            }
            uint16_t &c = card[y * kW + x];
            const int r = c >> 11, g = (c >> 5) & 63, b = c & 31, all = kSub * kSub;
            c = (uint16_t)(((r + (30 - r) * covered / all) << 11) | ((g + (61 - g) * covered / all) << 5) | (b + (30 - b) * covered / all));
        }
    }
}

} // namespace

bool DrawName(uint16_t *card, const char *effectName) {
    for (int i = 0; i < kNameCount; i++) {
        if (strcmp(kNames[i].text, effectName) == 0) {
            Letter(card, kNames[i], kW / 2, 144, 0xF7BE); // near-white, as in the mockup
            return true;
        }
    }
    return false;
}

bool DrawLabel(uint16_t *card, const char *label, int cx, int cy, uint16_t ink) {
    for (int i = 0; i < kLabelCount; i++) {
        if (strcmp(kLabels[i].text, label) == 0) {
            Letter(card, kLabels[i], cx, cy, ink);
            return true;
        }
    }
    return false;
}

bool BodyFor(const char *effectName, uint8_t *r, uint8_t *g, uint8_t *b, bool *darkText) {
    for (int i = 0; i < kBodyCount; i++) {
        if (strcmp(kBodies[i].name, effectName) == 0) {
            *r = kBodies[i].r;
            *g = kBodies[i].g;
            *b = kBodies[i].b;
            *darkText = kBodies[i].darkText;
            return true;
        }
    }
    return false;
}

bool Card(const char *effectName, int knobs, const char *const *labels, bool expand, uint16_t *out, float *scratch) {
    uint8_t r, g, b;
    bool dark;
    if (!BodyFor(effectName, &r, &g, &b, &dark)) {
        return false;
    }
    Render(r, g, b, knobs, expand, out, scratch);
    if (expand) {
        DrawExpandArrows(out);
    }
    DrawName(out, effectName);
    const uint16_t ink = dark ? 0x10A2 : 0xEF7D; // (20,20,20) or (240,240,240), as in the mockup
    for (int k = 0; k < knobs; k++) {
        DrawLabel(out, labels[k], KnobX(k, knobs), kLabelY, ink);
    }
    return true;
}

} // namespace pedal_art
