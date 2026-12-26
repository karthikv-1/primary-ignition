#pragma once
// Primary Ignition v2 — Core Math, Wave 1.5 Frozen Palette, Deterministic Noise,
// Starfield, Exact Blender 5.2.2 LTS OCIO AgX Base Rec.1886 Tonemapper,
// Separable Bloom + Horizontal Anamorphic Flare, Global-Frame 35mm Grain, and PNG Writer.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <zlib.h>

namespace pi {

static constexpr float PI = 3.14159265358979323846f;
static constexpr float TAU = 6.28318530717958647692f;

// Wave 1.5 frozen deterministic seeds
static constexpr uint32_t STAR_SEED = 19770525u;
static constexpr uint32_t STATION_SEED = 420101u;
static constexpr uint32_t PLANET_SEED = 773409u;
static constexpr uint32_t FX_SEED = 880813u;
static constexpr uint32_t GRAIN_SEED_BASE = 24091977u;

// Film constants
static constexpr int FPS = 24;
static constexpr float EXPOSURE_EV = 0.0f;
static constexpr float LOG_CONTRAST = 1.10;
static constexpr float WB_R = 1.0f;
static constexpr float WB_G = 1.0f;
static constexpr float WB_B = 1.015f;
static constexpr float VIGNETTE = 0.18f;
static constexpr float GRAIN_STRENGTH = 0.0095f;
static constexpr float BLOOM_THRESHOLD = 2.6f;
static constexpr float BLOOM_STRENGTH = 0.068f;
static constexpr float ANAMORPHIC_THRESHOLD = 14.5f;
static constexpr float ANAMORPHIC_STRENGTH = 0.065f;

// ---------------------------------------------------------------------------
// Scalar helpers
// ---------------------------------------------------------------------------
inline float clampf(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float clamp01(float x) { return clampf(x, 0.0f, 1.0f); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float smoothstep(float e0, float e1, float x) {
    float t = clamp01((x - e0) / (e1 - e0));
    return t * t * (3.0f - 2.0f * t);
}
inline float maxf(float a, float b) { return a > b ? a : b; }
inline float minf(float a, float b) { return a < b ? a : b; }
inline float absf(float a) { return a < 0.0f ? -a : a; }
inline float safe_pow(float b, float e) { return b > 0.0f ? std::pow(b, e) : 0.0f; }

inline double clampd(double x, double lo, double hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline double clamp01d(double x) { return clampd(x, 0.0, 1.0); }
inline double mixd(double a, double b, double t) { return a + (b - a) * t; }

// ---------------------------------------------------------------------------
// Vector 3
// ---------------------------------------------------------------------------
struct V3 {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    V3() = default;
    constexpr V3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}
    V3 operator+(const V3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    V3 operator-(const V3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    V3 operator-() const { return {-x, -y, -z}; }
    V3 operator*(float s) const { return {x * s, y * s, z * s}; }
    V3 operator*(const V3& o) const { return {x * o.x, y * o.y, z * o.z}; }
    V3& operator+=(const V3& o) { x += o.x; y += o.y; z += o.z; return *this; }
    V3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
};

inline V3 operator*(float s, const V3& v) { return {v.x * s, v.y * s, v.z * s}; }
inline float dot(const V3& a, const V3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(const V3& a, const V3& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float len2(const V3& a) { return dot(a, a); }
inline float len(const V3& a) { return std::sqrt(len2(a)); }
inline V3 unit(const V3& a) {
    float l = len(a);
    return l > 1.0e-7f ? a * (1.0f / l) : V3(0.0f, 1.0f, 0.0f);
}
inline V3 lerp3(const V3& a, const V3& b, float t) {
    return {lerpf(a.x, b.x, t), lerpf(a.y, b.y, t), lerpf(a.z, b.z, t)};
}
inline float max3(const V3& c) { return maxf(c.x, maxf(c.y, c.z)); }

// Rotate vector v around unit axis k by angle (Rodrigues)
inline V3 rotate_axis(const V3& v, const V3& k, float ang) {
    float c = std::cos(ang), s = std::sin(ang);
    return v * c + cross(k, v) * s + k * (dot(k, v) * (1.0f - c));
}

// ---------------------------------------------------------------------------
// Frozen Wave 1.5 Global Lighting & Palette (Display-Linear Rec.709)
// ---------------------------------------------------------------------------
inline V3 sun_dir() { return unit(V3(0.96f, 0.21f, 0.16f)); }
inline V3 sun_radiance() { return V3(3.15f, 2.98f, 2.74f); }
inline V3 space_fill() { return V3(0.011f, 0.015f, 0.024f); }
inline V3 fill_dir() { return unit(V3(-0.82f, -0.20f, -0.53f)); }

inline V3 col_hull_light() { return V3(0.155f, 0.166f, 0.184f); }
inline V3 col_hull_mid() { return V3(0.088f, 0.096f, 0.110f); }
inline V3 col_hull_dark() { return V3(0.030f, 0.035f, 0.044f); }
inline V3 col_viewport_warm() { return V3(4.2f, 2.75f, 1.05f); }
inline V3 col_viewport_cool() { return V3(1.25f, 2.05f, 3.10f); }
inline V3 col_strobe_red() { return V3(8.5f, 0.42f, 0.18f); }
inline V3 col_strobe_amber() { return V3(7.5f, 2.85f, 0.22f); }
inline V3 col_ion_blue() { return V3(1.2f, 3.4f, 7.5f); }

inline V3 col_ocean_deep() { return V3(0.005f, 0.028f, 0.125f); }
inline V3 col_ocean_shelf() { return V3(0.012f, 0.095f, 0.155f); }
inline V3 col_land_low() { return V3(0.032f, 0.072f, 0.026f); }
inline V3 col_land_arid() { return V3(0.145f, 0.102f, 0.052f); }
inline V3 col_land_rock() { return V3(0.095f, 0.090f, 0.084f); }
inline V3 col_ice() { return V3(0.46f, 0.52f, 0.60f); }
inline V3 col_cloud() { return V3(0.58f, 0.61f, 0.66f); }
inline V3 col_rayleigh() { return V3(0.12f, 0.42f, 1.15f); }

inline V3 col_beam_core() { return V3(14.0f, 18.0f, 14.5f); }
inline V3 col_beam_emerald() { return V3(0.10f, 6.8f, 1.25f); }
inline V3 col_beam_halo() { return V3(0.015f, 0.95f, 0.24f); }

inline V3 col_magma_hot() { return V3(14.5f, 7.6f, 1.85f); }
inline V3 col_magma_mid() { return V3(4.8f, 0.92f, 0.07f); }
inline V3 col_magma_cool() { return V3(0.48f, 0.05f, 0.01f); }
inline V3 col_shock_core() { return V3(9.0f, 10.5f, 11.4f); }
inline V3 col_shock_outer() { return V3(0.78f, 1.95f, 2.95f); }

// ---------------------------------------------------------------------------
// Deterministic Hashes & 3D Procedural Noise
// ---------------------------------------------------------------------------
inline uint32_t hash_u32(uint32_t x) {
    x ^= (x >> 16);
    x *= 0x7feb352du;
    x ^= (x >> 15);
    x *= 0x846ca68bu;
    x ^= (x >> 16);
    return x;
}

inline float hash_f32(uint32_t seed) {
    return float(hash_u32(seed) >> 8) * (1.0f / 16777216.0f);
}

inline float hash2(int ix, int iy, uint32_t seed) {
    uint32_t h = uint32_t(ix) * 374761393u
               ^ uint32_t(iy) * 668265263u
               ^ seed * 1274126177u;
    return hash_f32(h);
}

inline float hash3(int ix, int iy, int iz, uint32_t seed) {
    uint32_t h = uint32_t(ix) * 374761393u
               ^ uint32_t(iy) * 668265263u
               ^ uint32_t(iz) * 2147483647u
               ^ seed * 1274126177u;
    return hash_f32(h);
}

inline float vnoise3(const V3& p, uint32_t seed) {
    float fx = std::floor(p.x), fy = std::floor(p.y), fz = std::floor(p.z);
    int ix = int(fx), iy = int(fy), iz = int(fz);
    float ux = p.x - fx, uy = p.y - fy, uz = p.z - fz;
    float sx = ux * ux * (3.0f - 2.0f * ux);
    float sy = uy * uy * (3.0f - 2.0f * uy);
    float sz = uz * uz * (3.0f - 2.0f * uz);

    float n000 = hash3(ix, iy, iz, seed);
    float n100 = hash3(ix + 1, iy, iz, seed);
    float n010 = hash3(ix, iy + 1, iz, seed);
    float n110 = hash3(ix + 1, iy + 1, iz, seed);
    float n001 = hash3(ix, iy, iz + 1, seed);
    float n101 = hash3(ix + 1, iy, iz + 1, seed);
    float n011 = hash3(ix, iy + 1, iz + 1, seed);
    float n111 = hash3(ix + 1, iy + 1, iz + 1, seed);

    float nx00 = lerpf(n000, n100, sx);
    float nx10 = lerpf(n010, n110, sx);
    float nx01 = lerpf(n001, n101, sx);
    float nx11 = lerpf(n011, n111, sx);
    return lerpf(lerpf(nx00, nx10, sy), lerpf(nx01, nx11, sy), sz);
}

inline float fbm3(const V3& p, int octaves, uint32_t seed) {
    float sum = 0.0f, amp = 0.5f, norm = 0.0f;
    V3 q = p;
    for (int o = 0; o < octaves; ++o) {
        sum += amp * vnoise3(q, seed + uint32_t(o) * 97u);
        norm += amp;
        amp *= 0.5f;
        q = V3(q.x * 2.03f + 17.1f, q.y * 2.01f - 11.7f, q.z * 2.05f + 5.3f);
    }
    return norm > 0.0f ? sum / norm : 0.0f;
}

inline float fbm3_ridge(const V3& p, int octaves, uint32_t seed) {
    float sum = 0.0f, amp = 0.5f, norm = 0.0f;
    V3 q = p;
    for (int o = 0; o < octaves; ++o) {
        float n = 1.0f - absf(vnoise3(q, seed + uint32_t(o) * 131u) * 2.0f - 1.0f);
        sum += amp * n * n;
        norm += amp;
        amp *= 0.5f;
        q = V3(q.x * 2.07f - 9.2f, q.y * 2.03f + 13.4f, q.z * 2.05f - 3.7f);
    }
    return norm > 0.0f ? sum / norm : 0.0f;
}

// 3D Voronoi cell returning (f1, f2, f1_cell_hash) for tectonic plates & fracture cracks!
struct VoronoiRes { float f1, f2, cell_hash; V3 cell_dir; };
inline VoronoiRes voronoi3(const V3& p, uint32_t seed) {
    float fx = std::floor(p.x), fy = std::floor(p.y), fz = std::floor(p.z);
    int ix = int(fx), iy = int(fy), iz = int(fz);
    float f1 = 1.0e9f, f2 = 1.0e9f;
    float best_h = 0.0f;
    V3 best_c(0, 0, 0);
    for (int dz = -1; dz <= 1; ++dz) {
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                int cx = ix + dx, cy = iy + dy, cz = iz + dz;
                float jx = hash3(cx, cy, cz, seed + 11u);
                float jy = hash3(cx, cy, cz, seed + 37u);
                float jz = hash3(cx, cy, cz, seed + 73u);
                V3 pt(float(cx) + 0.14f + 0.72f * jx,
                      float(cy) + 0.14f + 0.72f * jy,
                      float(cz) + 0.14f + 0.72f * jz);
                float d = len(pt - p);
                if (d < f1) {
                    f2 = f1;
                    f1 = d;
                    best_h = hash3(cx, cy, cz, seed + 139u);
                    best_c = pt;
                } else if (d < f2) {
                    f2 = d;
                }
            }
        }
    }
    return {f1, f2, best_h, unit(best_c)};
}

// ---------------------------------------------------------------------------
// Camera & Analytic Intersections
// ---------------------------------------------------------------------------
struct Camera {
    V3 eye, target, right, up, fwd;
    float fov_y_deg = 40.0f;
    float tan_half = 0.36397f;
    static Camera look_at(const V3& eye_, const V3& target_, const V3& world_up, float fov_y_deg_) {
        Camera c;
        c.eye = eye_;
        c.target = target_;
        c.fwd = unit(target_ - eye_);
        c.right = unit(cross(c.fwd, world_up));
        c.up = cross(c.right, c.fwd);
        c.fov_y_deg = fov_y_deg_;
        c.tan_half = std::tan(fov_y_deg_ * PI / 360.0f);
        return c;
    }
    V3 ray(float px, float py, float w, float h) const {
        float aspect = w / h;
        float ndc_x = ((px + 0.5f) / w * 2.0f - 1.0f) * aspect * tan_half;
        float ndc_y = (1.0f - (py + 0.5f) / h * 2.0f) * tan_half;
        return unit(fwd + right * ndc_x + up * ndc_y);
    }
};

inline bool ray_sphere(const V3& ro, const V3& rd, const V3& center, float radius, float& t0, float& t1) {
    V3 oc = ro - center;
    float b = dot(oc, rd);
    float c = dot(oc, oc) - radius * radius;
    float disc = b * b - c;
    if (disc < 0.0f) return false;
    float s = std::sqrt(disc);
    t0 = -b - s;
    t1 = -b + s;
    return t1 >= 0.0f;
}

inline void ray_segment_dist(const V3& ro, const V3& rd, const V3& a, const V3& b, float& dist, float& s_out, float& t_out) {
    V3 ab = b - a;
    float ab_len2 = dot(ab, ab);
    if (ab_len2 < 1.0e-8f) {
        V3 ao = a - ro;
        float t = maxf(0.0f, dot(ao, rd));
        dist = len(ro + rd * t - a);
        s_out = 0.0f;
        t_out = t;
        return;
    }
    V3 ao = ro - a;
    float d1 = dot(ab, rd);
    float d2 = dot(ab, ao);
    float d3 = dot(rd, ao);
    float denom = ab_len2 - d1 * d1;
    float s = denom > 1.0e-6f ? clamp01((d2 - d1 * d3) / denom) : 0.0f;
    float t = dot((a + ab * s) - ro, rd);
    if (t < 0.0f) {
        t = 0.0f;
        s = clamp01(d2 / ab_len2);
    }
    dist = len((ro + rd * t) - (a + ab * s));
    s_out = s;
    t_out = t;
}

// ---------------------------------------------------------------------------
// Locked Wave 1.5 Deep-Space Starfield (with optional solar orb glint off/on)
// ---------------------------------------------------------------------------
inline V3 starfield(const V3& rd, bool include_sun_glint = false) {
    V3 gal_n = unit(V3(-0.34f, 0.86f, 0.38f));
    float gal_dist = absf(dot(rd, gal_n));
    float band = std::exp(-gal_dist * gal_dist * 14.0f);
    float dust = fbm3(rd * 5.5f, 3, STAR_SEED + 71u);
    float dust_fine = vnoise3(rd * 16.0f, STAR_SEED + 193u);
    float milk = band * dust * (0.6f + 0.4f * dust_fine);
    V3 col(0.0018f + milk * 0.0075f, 0.0023f + milk * 0.0095f, 0.0036f + milk * 0.014f);

    // Dense faint stars
    V3 s1 = rd * 210.0f;
    int cx1 = int(std::floor(s1.x)), cy1 = int(std::floor(s1.y)), cz1 = int(std::floor(s1.z));
    float h1 = hash3(cx1, cy1, cz1, STAR_SEED);
    if (h1 > 0.962f) {
        float jx = hash3(cx1, cy1, cz1, STAR_SEED + 11u);
        float jy = hash3(cx1, cy1, cz1, STAR_SEED + 23u);
        float jz = hash3(cx1, cy1, cz1, STAR_SEED + 37u);
        float dx = (s1.x - cx1) - (0.20f + 0.60f * jx);
        float dy = (s1.y - cy1) - (0.20f + 0.60f * jy);
        float dz = (s1.z - cz1) - (0.20f + 0.60f * jz);
        float d2 = dx * dx + dy * dy + dz * dz;
        float br = (h1 - 0.962f) / 0.038f;
        float pt = std::exp(-d2 * 185.0f) * br * br * 1.15f;
        float temp = hash3(cx1, cy1, cz1, STAR_SEED + 53u);
        V3 tint = temp < 0.3f ? V3(0.76f, 0.86f, 1.0f) : (temp > 0.78f ? V3(1.0f, 0.88f, 0.74f) : V3(0.96f, 0.97f, 1.0f));
        col += tint * pt;
    }

    // Bright hero stars
    V3 s2 = rd * 115.0f;
    int cx2 = int(std::floor(s2.x)), cy2 = int(std::floor(s2.y)), cz2 = int(std::floor(s2.z));
    float h2 = hash3(cx2, cy2, cz2, STAR_SEED + 999u);
    if (h2 > 0.990f) {
        float jx = hash3(cx2, cy2, cz2, STAR_SEED + 1013u);
        float jy = hash3(cx2, cy2, cz2, STAR_SEED + 1021u);
        float jz = hash3(cx2, cy2, cz2, STAR_SEED + 1033u);
        float dx = (s2.x - cx2) - (0.22f + 0.56f * jx);
        float dy = (s2.y - cy2) - (0.22f + 0.56f * jy);
        float dz = (s2.z - cz2) - (0.22f + 0.56f * jz);
        float d2 = dx * dx + dy * dy + dz * dz;
        float mag = 0.75f + 2.0f * ((h2 - 0.990f) / 0.010f);
        float core = std::exp(-d2 * 400.0f) * mag;
        float halo = std::exp(-d2 * 58.0f) * mag * 0.055f;
        float temp = hash3(cx2, cy2, cz2, STAR_SEED + 1061u);
        V3 tint = temp < 0.4f ? V3(0.70f, 0.84f, 1.0f) : (temp > 0.8f ? V3(1.0f, 0.86f, 0.68f) : V3(0.98f, 0.98f, 1.0f));
        col += tint * (core + halo);
    }

    if (include_sun_glint) {
        float sd = dot(rd, sun_dir());
        if (sd > 0.996f) {
            float core = smoothstep(0.9994f, 0.99985f, sd) * 9.0f;
            float corona = safe_pow(clamp01((sd - 0.996f) / 0.004f), 6.0f) * 1.4f;
            col += V3(1.0f, 0.95f, 0.86f) * (core + corona);
        }
    }
    return col;
}

// ---------------------------------------------------------------------------
// Exact Blender 5.2.2 LTS OCIO AgX Base Rec.1886 (matches Bloodshot cinema_math.blood!)
// ---------------------------------------------------------------------------
struct RgbD { double r, g, b; };

inline double agx_ocio_hue(const RgbD& c) {
    double mx = std::max(c.r, std::max(c.g, c.b));
    double mn = std::min(c.r, std::min(c.g, c.b));
    double d = mx - mn;
    if (d <= 0.0) return 0.0;
    double raw = (mx == c.r) ? (c.g - c.b) / d : ((mx == c.g) ? (c.b - c.r) / d + 2.0 : (c.r - c.g) / d + 4.0);
    double h = raw / 6.0;
    return h - std::floor(h);
}

inline double agx_ocio_curve(double x) {
    constexpr double xp = 0.6060606060606061;
    constexpr double yp = 0.4894370895738783;
    double s = (x < xp) ? -0.5656756066543746 : 0.7151982862790444;
    double t = clampd(2.4 * (x - xp) / s, 0.0, 1.0e12);
    return s * (t / std::pow(1.0 + t * std::sqrt(t), 2.0 / 3.0)) + yp;
}

inline double agx_ocio_ch(double v, double slope) {
    constexpr double log2_floor = 1.0e-10;
    constexpr double log2_offset = 12.473931188332412;
    constexpr double log2_range = 16.5;
    constexpr double pivot = 10.0 / 16.5;
    constexpr double log2_clamp = 10.0;
    constexpr double gamma = 2.4;
    double safe = v > log2_floor ? v : log2_floor;
    double l0 = (std::log2(safe) + log2_offset) / log2_range;
    double l = clampd(slope != 1.0 ? (l0 - pivot) * slope + pivot : l0, -log2_clamp, log2_clamp);
    double s = agx_ocio_curve(l);
    return s > 0.0 ? std::pow(s, gamma) : 0.0;
}

inline double agx_ocio_lum(const RgbD& c) {
    return c.r * 0.210351141 + c.g * 0.649797770 + c.b * 0.139851089;
}

inline double agx_ocio_tri(double h6, double off) {
    double m = (h6 + off) - std::floor((h6 + off) / 6.0) * 6.0;
    return clamp01d(std::abs(m - 3.0) - 1.0);
}

inline RgbD agx_ocio_forward(const RgbD& x, double slope) {
    constexpr double hue_keep = 0.4;
    constexpr double guard_pow = 0.08;
    RgbD pos{std::max(0.0, x.r), std::max(0.0, x.g), std::max(0.0, x.b)};
    // Inset (column-major c0, c1, c2)
    RgbD c{
        0.544812996 * pos.r + 0.373796137 * pos.g + 0.081390866 * pos.b,
        0.140415538 * pos.r + 0.754143246 * pos.g + 0.105441215 * pos.b,
        0.088811903 * pos.r + 0.178885106 * pos.g + 0.732302991 * pos.b
    };
    double pre_h = agx_ocio_hue(c);
    RgbD y{agx_ocio_ch(c.r, slope), agx_ocio_ch(c.g, slope), agx_ocio_ch(c.b, slope)};
    double mx = std::max(y.r, std::max(y.g, y.b));
    double mn = std::min(y.r, std::min(y.g, y.b));
    double d = mx - mn;
    if (d > 1.0e-12 && mx > 0.0) {
        double post_h = agx_ocio_hue(y);
        double dh = post_h - pre_h;
        if (dh > 0.5) post_h -= 1.0;
        else if (dh < -0.5) post_h += 1.0;
        double hm = pre_h + hue_keep * (post_h - pre_h);
        double h6 = (hm - std::floor(hm)) * 6.0;
        y = {mn + agx_ocio_tri(h6, 0.0) * d, mn + agx_ocio_tri(h6, 4.0) * d, mn + agx_ocio_tri(h6, 2.0) * d};
    }
    // Outset
    y = {
        1.964894029 * y.r - 0.856007909 * y.g - 0.108886120 * y.b,
        -0.299309079 * y.r + 1.326391892 * y.g - 0.027082813 * y.b,
        -0.164356444 * y.r - 0.238207402 * y.g + 1.402563846 * y.b
    };
    double y_mn = std::min(y.r, std::min(y.g, y.b));
    if (y_mn < 0.0) {
        double yy = agx_ocio_lum(y);
        double a = yy > 0.0 ? clamp01d(std::pow(yy, guard_pow)) : 0.0;
        yy = mixd(2.0 * yy - y_mn, yy, a);
        RgbD yo{y.r - y_mn, y.g - y_mn, y.b - y_mn};
        double yn = agx_ocio_lum(yo);
        double ao = yn > 0.0 ? clamp01d(std::pow(yn, guard_pow)) : 0.0;
        yn = mixd(2.0 * yn, yn, ao);
        double ratio = yn > yy ? yy / (yn > 1.0e-12 ? yn : 1.0e-12) : 1.0;
        y = {yo.r * ratio, yo.g * ratio, yo.b * ratio};
    }
    return {clamp01d(y.r), clamp01d(y.g), clamp01d(y.b)};
}

inline double linear_to_srgb(double c) {
    c = clamp01d(c);
    return (c <= 0.0031308) ? (12.92 * c) : (1.055 * std::pow(c, 1.0 / 2.4) - 0.055);
}

// ---------------------------------------------------------------------------
// Unified HDR Post-Processing (Bloom + Anamorphic Streak + AgX + Grain)
// ---------------------------------------------------------------------------
inline std::vector<uint8_t> post_and_tonemap_agx(
    const std::vector<float>& hdr,
    int w, int h,
    uint64_t global_frame,
    float extra_exposure_ev = 0.0f,
    V3 anamorphic_tint = V3(0.55f, 1.05f, 1.30f)
) {
    const float exp_lin = std::pow(2.0f, EXPOSURE_EV + extra_exposure_ev);
    const int bw = (w + 3) / 4;
    const int bh = (h + 3) / 4;
    const int bn = bw * bh;

    std::vector<float> br(bn, 0.0f), bg(bn, 0.0f), bb(bn, 0.0f);
    #pragma omp parallel for schedule(static)
    for (int by = 0; by < bh; ++by) {
        int y0 = by * 4;
        for (int bx = 0; bx < bw; ++bx) {
            int x0 = bx * 4;
            float sr = 0, sg = 0, sb = 0, cnt = 0;
            for (int dy = 0; dy < 4 && (y0 + dy) < h; ++dy) {
                int row = (y0 + dy) * w;
                for (int dx = 0; dx < 4 && (x0 + dx) < w; ++dx) {
                    int idx = (row + x0 + dx) * 3;
                    float hr = hdr[idx], hg = hdr[idx + 1], hb = hdr[idx + 2];
                    if (std::isfinite(hr) && hr > 0.0f) sr += std::min(hr, 1.0e4f) * exp_lin * WB_R;
                    if (std::isfinite(hg) && hg > 0.0f) sg += std::min(hg, 1.0e4f) * exp_lin * WB_G;
                    if (std::isfinite(hb) && hb > 0.0f) sb += std::min(hb, 1.0e4f) * exp_lin * WB_B;
                    cnt += 1.0f;
                }
            }
            if (cnt > 0.0f) {
                float r = sr / cnt, g = sg / cnt, b = sb / cnt;
                float mx = maxf(r, maxf(g, b));
                float knee = maxf(0.0f, mx - BLOOM_THRESHOLD) / maxf(mx, 1.0e-4f);
                int bi = by * bw + bx;
                br[bi] = r * knee; bg[bi] = g * knee; bb[bi] = b * knee;
            }
        }
    }

    // Separable tight isotropic bloom
    std::vector<float> tr(bn, 0.0f), tg(bn, 0.0f), tb(bn, 0.0f);
    std::vector<float> ir(bn, 0.0f), ig(bn, 0.0f), ib(bn, 0.0f);
    const int rad_iso = 8;
    #pragma omp parallel for schedule(static)
    for (int by = 0; by < bh; ++by) {
        int row = by * bw;
        for (int bx = 0; bx < bw; ++bx) {
            float sr = 0, sg = 0, sb = 0, sw = 0;
            for (int k = -rad_iso; k <= rad_iso; ++k) {
                int xx = bx + k;
                if (xx >= 0 && xx < bw) {
                    float wt = std::exp(-float(k * k) / 14.0f);
                    sr += br[row + xx] * wt; sg += bg[row + xx] * wt; sb += bb[row + xx] * wt;
                    sw += wt;
                }
            }
            tr[row + bx] = sr / sw; tg[row + bx] = sg / sw; tb[row + bx] = sb / sw;
        }
    }
    #pragma omp parallel for schedule(static)
    for (int by = 0; by < bh; ++by) {
        for (int bx = 0; bx < bw; ++bx) {
            float sr = 0, sg = 0, sb = 0, sw = 0;
            for (int k = -rad_iso; k <= rad_iso; ++k) {
                int yy = by + k;
                if (yy >= 0 && yy < bh) {
                    float wt = std::exp(-float(k * k) / 14.0f);
                    int idx = yy * bw + bx;
                    sr += tr[idx] * wt; sg += tg[idx] * wt; sb += tb[idx] * wt;
                    sw += wt;
                }
            }
            int oi = by * bw + bx;
            ir[oi] = sr / sw; ig[oi] = sg / sw; ib[oi] = sb / sw;
        }
    }

    // Separable thin horizontal anamorphic lens flare streak
    std::vector<float> at_r(bn, 0.0f), at_g(bn, 0.0f), at_b(bn, 0.0f);
    std::vector<float> ar(bn, 0.0f), ag(bn, 0.0f), ab(bn, 0.0f);
    #pragma omp parallel for schedule(static)
    for (int by = 0; by < bh; ++by) {
        for (int bx = 0; bx < bw; ++bx) {
            float sr = 0, sg = 0, sb = 0, sw = 0;
            for (int k = -1; k <= 1; ++k) {
                int yy = by + k;
                if (yy >= 0 && yy < bh) {
                    float wt = std::exp(-float(k * k) / 0.85f);
                    int idx = yy * bw + bx;
                    float r = br[idx], g = bg[idx], b = bb[idx];
                    float mx = maxf(r, maxf(g, b));
                    float ex = maxf(0.0f, mx - (ANAMORPHIC_THRESHOLD - BLOOM_THRESHOLD)) / maxf(mx, 1.0e-4f);
                    sr += r * wt * ex; sg += g * wt * ex; sb += b * wt * ex;
                    sw += wt;
                }
            }
            int oi = by * bw + bx;
            at_r[oi] = sr / sw; at_g[oi] = sg / sw; at_b[oi] = sb / sw;
        }
    }
    const int rad_ana = std::min(72, bw / 2);
    #pragma omp parallel for schedule(static)
    for (int by = 0; by < bh; ++by) {
        int row = by * bw;
        for (int bx = 0; bx < bw; ++bx) {
            float sr = 0, sg = 0, sb = 0, sw = 0;
            for (int k = -rad_ana; k <= rad_ana; ++k) {
                int xx = bx + k;
                if (xx >= 0 && xx < bw) {
                    float wt = std::exp(-float(std::abs(k)) / 24.0f);
                    sr += at_r[row + xx] * wt; sg += at_g[row + xx] * wt; sb += at_b[row + xx] * wt;
                    sw += wt;
                }
            }
            int oi = row + bx;
            ar[oi] = (sr / sw) * anamorphic_tint.x;
            ag[oi] = (sg / sw) * anamorphic_tint.y;
            ab[oi] = (sb / sw) * anamorphic_tint.z;
        }
    }

    std::vector<uint8_t> out(size_t(w) * size_t(h) * 3u);
    const uint32_t frame_seed = GRAIN_SEED_BASE ^ hash_u32(uint32_t(global_frame) + 1u);
    const float wf = float(w), hf = float(h), aspect = wf / hf;

    #pragma omp parallel for schedule(static)
    for (int y = 0; y < h; ++y) {
        float v = (float(y) + 0.5f) / hf;
        float fv = v * float(bh - 1);
        int by0 = int(clampf(std::floor(fv), 0.0f, float(bh - 1)));
        int by1 = std::min(by0 + 1, bh - 1);
        float fy = fv - float(by0);
        for (int x = 0; x < w; ++x) {
            float u = (float(x) + 0.5f) / wf;
            float fu = u * float(bw - 1);
            int bx0 = int(clampf(std::floor(fu), 0.0f, float(bw - 1)));
            int bx1 = std::min(bx0 + 1, bw - 1);
            float fx = fu - float(bx0);

            int i00 = by0 * bw + bx0, i10 = by0 * bw + bx1;
            int i01 = by1 * bw + bx0, i11 = by1 * bw + bx1;
            float bl_r = lerpf(lerpf(ir[i00], ir[i10], fx), lerpf(ir[i01], ir[i11], fx), fy);
            float bl_g = lerpf(lerpf(ig[i00], ig[i10], fx), lerpf(ig[i01], ig[i11], fx), fy);
            float bl_b = lerpf(lerpf(ib[i00], ib[i10], fx), lerpf(ib[i01], ib[i11], fx), fy);
            float an_r = lerpf(lerpf(ar[i00], ar[i10], fx), lerpf(ar[i01], ar[i11], fx), fy);
            float an_g = lerpf(lerpf(ag[i00], ag[i10], fx), lerpf(ag[i01], ag[i11], fx), fy);
            float an_b = lerpf(lerpf(ab[i00], ab[i10], fx), lerpf(ab[i01], ab[i11], fx), fy);

            float dx = (u - 0.5f) * aspect;
            float dy = v - 0.5f;
            float r2 = (dx * dx + dy * dy) / (0.25f * aspect * aspect + 0.25f);
            float vig = 1.0f - VIGNETTE * r2;

            size_t idx = (size_t(y) * size_t(w) + size_t(x)) * 3u;
            float hr = hdr[idx], hg = hdr[idx + 1], hb = hdr[idx + 2];
            if (!std::isfinite(hr) || hr < 0.0f) hr = 0.0f;
            if (!std::isfinite(hg) || hg < 0.0f) hg = 0.0f;
            if (!std::isfinite(hb) || hb < 0.0f) hb = 0.0f;
            hr = std::min(hr, 1.0e4f);
            hg = std::min(hg, 1.0e4f);
            hb = std::min(hb, 1.0e4f);

            double lr = (hr * exp_lin * WB_R + bl_r * BLOOM_STRENGTH + an_r * ANAMORPHIC_STRENGTH) * vig;
            double lg = (hg * exp_lin * WB_G + bl_g * BLOOM_STRENGTH + an_g * ANAMORPHIC_STRENGTH) * vig;
            double lb = (hb * exp_lin * WB_B + bl_b * BLOOM_STRENGTH + an_b * ANAMORPHIC_STRENGTH) * vig;

            RgbD agx = agx_ocio_forward({lr, lg, lb}, LOG_CONTRAST);
            double sr = linear_to_srgb(agx.r);
            double sg = linear_to_srgb(agx.g);
            double sb = linear_to_srgb(agx.b);

            // Subtle cinema toe lift so gunmetal shadows stay sculpted (never crushed flat black)
            constexpr double lift = 0.007;
            sr += lift * (1.0 - sr) * 0.85;
            sg += lift * (1.0 - sg) * 0.95;
            sb += lift * (1.0 - sb) * 1.15;

            // Global-frame-indexed 35mm film grain
            float g_luma = (hash2(x, y, frame_seed) - 0.5f) * 2.0f;
            float g_c = (hash2(x, y, frame_seed + 7919u) - 0.5f) * 2.0f;
            double lum = 0.2126 * sr + 0.7152 * sg + 0.0722 * sb;
            double gw = double(GRAIN_STRENGTH) * (0.45 + 0.55 * (1.0 - lum));
            sr += gw * (g_luma + 0.14 * g_c);
            sg += gw * (g_luma - 0.05 * g_c);
            sb += gw * (g_luma - 0.14 * g_c);

            out[idx + 0] = uint8_t(clamp01(float(sr)) * 255.0f + 0.5f);
            out[idx + 1] = uint8_t(clamp01(float(sg)) * 255.0f + 0.5f);
            out[idx + 2] = uint8_t(clamp01(float(sb)) * 255.0f + 0.5f);
        }
    }
    return out;
}

// ---------------------------------------------------------------------------
// Minimal Zero-Dependency PNG Writer (via system zlib)
// ---------------------------------------------------------------------------
inline uint32_t png_crc32(uint32_t crc, const uint8_t* data, size_t len) {
    return uint32_t(crc32(crc, data, uInt(len)));
}
inline void png_put_be32(std::vector<uint8_t>& buf, uint32_t v) {
    buf.push_back(uint8_t((v >> 24) & 0xff));
    buf.push_back(uint8_t((v >> 16) & 0xff));
    buf.push_back(uint8_t((v >> 8) & 0xff));
    buf.push_back(uint8_t(v & 0xff));
}
inline void png_chunk(std::vector<uint8_t>& out, const char type[4], const uint8_t* data, size_t len) {
    png_put_be32(out, uint32_t(len));
    size_t start = out.size();
    out.insert(out.end(), type, type + 4);
    if (len > 0) out.insert(out.end(), data, data + len);
    uint32_t crc = png_crc32(0u, out.data() + start, 4 + len);
    png_put_be32(out, crc);
}
inline bool write_png_rgb(const std::string& path, int w, int h, const std::vector<uint8_t>& rgb) {
    std::vector<uint8_t> raw;
    raw.reserve(size_t(h) * (1u + size_t(w) * 3u));
    for (int y = 0; y < h; ++y) {
        raw.push_back(0); // filter: none
        const uint8_t* row = rgb.data() + size_t(y) * size_t(w) * 3u;
        raw.insert(raw.end(), row, row + size_t(w) * 3u);
    }
    uLongf zlen = compressBound(uLong(raw.size()));
    std::vector<uint8_t> zbuf(zlen);
    if (compress2(zbuf.data(), &zlen, raw.data(), uLong(raw.size()), 1) != Z_OK) return false;
    zbuf.resize(zlen);

    std::vector<uint8_t> out;
    const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    out.insert(out.end(), sig, sig + 8);
    std::vector<uint8_t> ihdr;
    png_put_be32(ihdr, uint32_t(w));
    png_put_be32(ihdr, uint32_t(h));
    ihdr.push_back(8); // bit depth
    ihdr.push_back(2); // RGB
    ihdr.push_back(0); // compression
    ihdr.push_back(0); // filter
    ihdr.push_back(0); // interlace
    png_chunk(out, "IHDR", ihdr.data(), ihdr.size());
    png_chunk(out, "IDAT", zbuf.data(), zbuf.size());
    png_chunk(out, "IEND", nullptr, 0);

    FILE* fp = std::fopen(path.c_str(), "wb");
    if (!fp) return false;
    size_t wr = std::fwrite(out.data(), 1, out.size(), fp);
    std::fclose(fp);
    return wr == out.size();
}

} // namespace pi
