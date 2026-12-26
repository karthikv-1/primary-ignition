#pragma once
// Primary Ignition v2 — Dynamic Energy, Lightning Arcs, Beam Chase Velocity FX,
// 3D Volumetric Molten Core Rupture, Planar Shockwave Ring & Craggy Ember Debris.

#include "pi_core.hpp"
#include "pi_station.hpp"

namespace pi {

// Crisp horizontal anamorphic lens-flare streak emitted by a bright 3D focal point
inline V3 point_anamorphic_streak(
    const V3& ro, const V3& rd, const V3& pt,
    const V3& cam_right, float scale_r, const V3& tint,
    float intensity, float t_max_occlude
) {
    if (intensity <= 0.001f) return V3(0, 0, 0);
    V3 po = pt - ro;
    float tp = dot(po, rd);
    if (tp <= 0.0f || tp > t_max_occlude) return V3(0, 0, 0);
    V3 delta = (ro + rd * tp) - pt;
    float dx = absf(dot(delta, cam_right)) / maxf(scale_r * 16.0f, 1.0e-4f);
    V3 up_d = delta - cam_right * dot(delta, cam_right);
    float dy = len(up_d) / maxf(scale_r * 0.24f, 1.0e-4f);
    if (dy > 4.5f || dx > 4.5f) return V3(0, 0, 0);
    float streak = std::exp(-dy * dy * 1.8f) * std::exp(-dx * 1.75f);
    return tint * (streak * intensity);
}

// Jagged midpoint-displaced plasma lightning bolt between `a` and `b`
// Uses 6 animated polyline segments with crackling emerald corona & white-hot core.
inline V3 eval_jagged_arc(
    const V3& ro, const V3& rd, const V3& a, const V3& b,
    float core_r, float intensity, float amp, float t_s, uint32_t seed, float t_max_occlude
) {
    if (intensity <= 0.001f) return V3(0, 0, 0);
    V3 ab = b - a;
    float ab_len = len(ab);
    V3 dir = ab * (1.0f / maxf(ab_len, 1.0e-5f));
    V3 ref = absf(dir.y) < 0.9f ? V3(0, 1, 0) : V3(1, 0, 0);
    V3 u = unit(cross(dir, ref));
    V3 v = cross(dir, u);

    // Smooth rapid plasma crawl (energetic motion while WCAG 2.3.1 flash-safe <=2 Hz!)
    float q_t = std::floor(t_s * 4.0f);
    float smooth_t = t_s * 4.0f - q_t;
    smooth_t = smooth_t * smooth_t * (3.0f - 2.0f * smooth_t);
    uint32_t k0 = seed + uint32_t(q_t) * 197u;
    uint32_t k1 = seed + uint32_t(q_t + 1.0f) * 197u;

    const int SEGS = 6;
    V3 pts[SEGS + 1];
    pts[0] = a;
    pts[SEGS] = b;
    for (int i = 1; i < SEGS; ++i) {
        float s = float(i) / float(SEGS);
        float env = std::sin(s * PI); // zero displacement at endpoints
        float jx0 = (hash_f32(k0 + uint32_t(i) * 31u) - 0.5f) * 2.0f;
        float jy0 = (hash_f32(k0 + uint32_t(i) * 53u) - 0.5f) * 2.0f;
        float jx1 = (hash_f32(k1 + uint32_t(i) * 31u) - 0.5f) * 2.0f;
        float jy1 = (hash_f32(k1 + uint32_t(i) * 53u) - 0.5f) * 2.0f;
        float jx = lerpf(jx0, jx1, smooth_t);
        float jy = lerpf(jy0, jy1, smooth_t);
        float wave = std::sin(s * 12.0f - t_s * 9.5f + float(seed % 7u)) * 0.22f;
        pts[i] = a + ab * s + (u * (jx + wave) + v * jy) * (amp * env);
    }

    float best_d = 1.0e9f, best_s = 0.0f, best_t = 1.0e9f;
    for (int i = 0; i < SEGS; ++i) {
        float d, s_loc, t_ray;
        ray_segment_dist(ro, rd, pts[i], pts[i + 1], d, s_loc, t_ray);
        if (t_ray < t_max_occlude && d < best_d) {
            best_d = d;
            best_s = (float(i) + s_loc) / float(SEGS);
            best_t = t_ray;
        }
    }
    if (best_t >= t_max_occlude) return V3(0, 0, 0);
    float r = best_d / maxf(core_r, 1.0e-4f);
    if (r > 7.5f) return V3(0, 0, 0);
    float surge = 0.72f + 0.35f * (0.5f + 0.5f * std::sin(best_s * 14.0f - t_s * 10.0f + float(seed % 11u)));
    float core = std::exp(-r * r * 6.5f);
    float sheath = std::exp(-r * r * 1.45f);
    float halo = std::exp(-r * 1.25f) * 0.20f;
    return (col_beam_core() * (core * 1.30f) + col_beam_emerald() * (sheath * 1.12f) + col_beam_halo() * halo) * (intensity * surge);
}

// Turbulent volumetric beam segment with twisting helical emerald plasma sheath & shock collars
inline V3 eval_turbulent_beam(
    const V3& ro, const V3& rd, const V3& a, const V3& b,
    float core_r, float intensity, float t_s, float t_max_occlude, bool helical_sheath = true
) {
    if (intensity <= 0.0001f) return V3(0, 0, 0);
    float d, s, t_ray;
    ray_segment_dist(ro, rd, a, b, d, s, t_ray);
    if (t_ray > t_max_occlude) return V3(0, 0, 0);

    float r = d / maxf(core_r, 1.0e-4f);
    if (r > 8.0f) return V3(0, 0, 0);

    V3 ab = b - a;
    float ab_len = maxf(len(ab), 1.0e-5f);
    V3 dir = ab * (1.0f / ab_len);
    V3 p_closest = ro + rd * t_ray;
    V3 p_axis = a + ab * s;
    V3 radial = p_closest - p_axis;
    V3 ref = absf(dir.y) < 0.9f ? V3(0, 1, 0) : V3(1, 0, 0);
    V3 u = unit(cross(dir, ref));
    V3 v = cross(dir, u);
    float theta = std::atan2(dot(radial, v), dot(radial, u));

    float z_w = s * ab_len;
    // Steady sizzling incandescent spine (no rapid strobe oscillation)
    float core_pulse = 0.96f + 0.06f * std::sin(z_w * 3.8f - t_s * 8.5f);

    float core = std::exp(-r * r * 7.5f) * core_pulse;
    float inner = std::exp(-r * r * 1.7f);
    float halo = std::exp(-r * 1.35f) * 0.14f * (1.0f - smoothstep(3.8f, 8.0f, r));

    V3 col = col_beam_core() * (core * 1.55f) + col_beam_emerald() * (inner * 0.95f) + col_beam_halo() * halo;

    if (helical_sheath && r > 0.35f && r < 5.5f) {
        // Double twisting helical plasma ribbons flowing forward (<=1.6 Hz local flicker, broadcast-safe!)
        float helix1 = std::sin(theta * 2.0f + z_w * 1.8f - t_s * 7.8f);
        float helix2 = std::sin(theta * 3.0f - z_w * 2.4f + t_s * 6.2f);
        float rib = smoothstep(0.42f, 0.96f, maxf(helix1, helix2));
        float r_env = std::exp(-((r - 1.55f) * (r - 1.55f)) / 0.72f);
        float turb = 0.78f + 0.35f * vnoise3(V3(theta * 1.8f, z_w * 1.1f - t_s * 5.0f, t_s * 0.9f), FX_SEED + 331u);
        col += col_beam_emerald() * (rib * r_env * turb * 1.25f);
        col += col_beam_core() * (rib * r_env * 0.25f);

        // Smooth forward-racing shock collars (~1.3 Hz local pass rate -> WCAG 2.3.1 compliant!)
        float collar_phase = std::fmod(z_w * 0.14f - t_s * 1.35f, 1.0f);
        if (collar_phase < 0.0f) collar_phase += 1.0f;
        float collar = std::exp(-((collar_phase - 0.5f) * (collar_phase - 0.5f)) / 0.0085f);
        float ring_r = std::exp(-((r - 2.25f) * (r - 2.25f)) / 0.62f);
        col += col_beam_emerald() * (collar * ring_r * 1.55f);
        col += col_beam_core() * (collar * ring_r * 0.32f);
    }

    return col * intensity;
}

// High-speed streaking parallax stars & space dust for Proof 02 beam-chase shot
inline V3 eval_speed_warp_stars(const V3& ro, const V3& rd, const Camera& cam, float t_s, float speed_k) {
    if (speed_k <= 0.01f) return V3(0, 0, 0);
    V3 acc(0, 0, 0);

    // 1. Delicate razor-thin radial star warp streaks rushing outward from vanishing point
    V3 rel = rd - cam.fwd * dot(rd, cam.fwd);
    float rad = len(rel);
    if (rad > 0.025f) {
        float ang = std::atan2(dot(rel, cam.up), dot(rel, cam.right));
        float streak_u = (ang + PI) / TAU;
        const int BANDS = 220;
        float bi = std::floor(streak_u * float(BANDS));
        float bf = absf(streak_u * float(BANDS) - bi - 0.5f);
        float h = hash_f32(STAR_SEED + uint32_t(bi) * 733u);
        if (h > 0.78f && bf < 0.14f) {
            float spd = (1.5f + 2.6f * hash_f32(STAR_SEED + uint32_t(bi) * 997u)) * speed_k;
            float phase = std::fmod(h * 17.0f + t_s * spd, 1.0f);
            float r_head = 0.06f + 0.92f * phase * phase;
            float tail_len = (0.09f + 0.18f * speed_k) * (0.4f + 0.8f * phase);
            float r_tail = maxf(0.03f, r_head - tail_len);
            if (rad > r_tail && rad < r_head) {
                float along = (rad - r_tail) / maxf(r_head - r_tail, 1.0e-4f);
                // Smooth feathered optical taper at BOTH tail and head (zero blunt sticks!)
                float env_len = std::sin(along * PI) * (0.35f + 0.65f * along);
                float sharp = std::exp(-bf * bf * 320.0f);
                float bright = (0.18f + 0.65f * ((h - 0.78f) / 0.22f)) * env_len * speed_k;
                float temp = hash_f32(STAR_SEED + uint32_t(bi) * 313u);
                V3 tint = temp < 0.35f ? V3(0.55f, 0.88f, 1.0f) : (temp > 0.75f ? V3(0.45f, 0.95f, 0.72f) : V3(0.92f, 0.96f, 1.0f));
                acc += tint * (sharp * bright * 0.95f);
            }
        }
    }

    // 2. Close-passing ionized plasma ember streaks whipping past camera parallel to beam
    for (int i = 0; i < 42; ++i) {
        uint32_t si = FX_SEED + uint32_t(i) * 431u;
        float r_cyl = 0.32f + 1.15f * hash_f32(si + 1u);
        float th = hash_f32(si + 2u) * TAU;
        float z_cyc = 18.0f;
        float z0 = std::fmod(hash_f32(si + 3u) * z_cyc - t_s * (18.0f + 15.0f * hash_f32(si + 4u)), z_cyc);
        if (z0 < 0.0f) z0 += z_cyc;
        z0 += 0.8f;
        V3 p_head = ro + cam.fwd * z0 + cam.right * (std::cos(th) * r_cyl) + cam.up * (std::sin(th) * r_cyl * 0.65f);
        V3 p_tail = p_head + cam.fwd * (0.85f + 1.1f * speed_k);
        float d, s, t_ray;
        ray_segment_dist(ro, rd, p_head, p_tail, d, s, t_ray);
        if (t_ray > 0.4f && d < 0.022f) {
            float g = std::exp(-d * d * 18000.0f) * std::sin(s * PI) * smoothstep(18.0f, 3.0f, z0);
            bool em = (i % 3 != 0);
            acc += (em ? col_beam_emerald() : V3(1.6f, 2.0f, 2.3f)) * (g * 0.48f * speed_k);
        }
    }
    return acc;
}

// ---------------------------------------------------------------------------
// 3D Volumetric Molten Core Rupture (Blackbody Fire Plumes + Sooty Billows!)
// ---------------------------------------------------------------------------
inline V3 eval_volumetric_core_rupture(
    const V3& ro, const V3& rd, const V3& center,
    float base_radius, float progress, float t_s, float fade_out = 1.0f
) {
    if (progress <= 0.001f || fade_out <= 0.001f) return V3(0, 0, 0);
    float outer_r = base_radius * (0.38f + 1.85f * progress);
    float t0, t1;
    if (!ray_sphere(ro, rd, center, outer_r, t0, t1)) return V3(0, 0, 0);
    float a = maxf(0.0f, t0), b = t1;
    if (b <= a) return V3(0, 0, 0);

    const int STEPS = 18;
    float dt = (b - a) / float(STEPS);
    V3 accum(0, 0, 0);
    float trans = 1.0f;

    for (int i = 0; i < STEPS; ++i) {
        if (trans < 0.04f) break;
        float tm = a + (float(i) + 0.5f) * dt;
        V3 p = (ro + rd * tm) - center;
        float r = len(p) / maxf(outer_r, 1.0e-4f);
        V3 dir = p * (1.0f / maxf(len(p), 1.0e-5f));

        // Billowing radial fire plume displacement (high-contrast fiery filaments + dark soot)
        float plume_n = fbm3(dir * 4.4f + V3(t_s * 0.25f, -t_s * 0.18f, 0.0f), 3, FX_SEED + 313u);
        float turb = fbm3_ridge(p * (2.6f / maxf(base_radius, 1.0e-3f)) - dir * (t_s * 1.15f), 3, FX_SEED + 617u);
        float r_eff = r - (plume_n - 0.5f) * 0.42f * progress;
        float shell = smoothstep(1.0f, 0.08f, r_eff);
        float dens = clamp01(shell * (0.18f + 1.25f * turb * turb));
        if (dens < 0.02f) continue;

        // Crisp blackbody temperature gradient: dark charcoal soot -> crimson -> fierce orange -> white-gold core
        float temp = clamp01((1.05f - r_eff * 1.32f) * (0.55f + 0.72f * turb) * (1.0f - 0.45f * smoothstep(0.55f, 1.0f, progress)));
        V3 col;
        if (temp > 0.78f) col = lerp3(col_magma_mid() * 1.1f, col_magma_hot() * 1.05f, (temp - 0.78f) / 0.22f);
        else if (temp > 0.42f) col = lerp3(V3(1.15f, 0.14f, 0.015f), col_magma_mid() * 1.1f, (temp - 0.42f) / 0.36f);
        else col = lerp3(V3(0.03f, 0.01f, 0.008f), V3(1.15f, 0.14f, 0.015f), temp / 0.42f);

        float alpha = 1.0f - std::exp(-dens * dt * (2.8f / maxf(base_radius, 1.0e-3f)));
        accum += col * (alpha * trans * (1.35f + 0.85f * temp) * fade_out);
        trans *= (1.0f - alpha * 0.82f);
    }
    return accum;
}

// ---------------------------------------------------------------------------
// Iconic Razor-Bright Planar Shockwave Ring (white-hot edge + ionized blue wake!)
// ---------------------------------------------------------------------------
inline V3 eval_shockwave_ring(
    const V3& ro, const V3& rd, const V3& center,
    const V3& ring_normal, float ring_radius, float ring_width,
    float intensity, float t_s
) {
    if (intensity <= 0.001f || ring_radius <= 0.001f) return V3(0, 0, 0);
    float denom = dot(rd, ring_normal);
    if (absf(denom) < 1.0e-4f) return V3(0, 0, 0);
    float t = dot(center - ro, ring_normal) / denom;
    if (t <= 0.0f) return V3(0, 0, 0);

    V3 p = (ro + rd * t) - center;
    float dist = len(p);
    float dr = dist - ring_radius;
    float w = maxf(ring_width, 1.0e-4f);

    float leading = std::exp(-(dr * dr) / (w * w * 0.07f));
    float wake = (dr < 0.0f) ? std::exp(-(-dr) / (w * 1.65f)) : std::exp(-dr / (w * 0.18f));
    float hot_inner = (dr < 0.0f) ? std::exp(-(dr + w * 0.35f) * (dr + w * 0.35f) / (w * w * 0.16f)) : 0.0f;

    V3 dir_p = p * (1.0f / maxf(dist, 1.0e-4f));
    float streak = 0.62f + 0.68f * fbm3(dir_p * 14.0f + V3(t_s * 0.18f, 0.0f, dist * 1.1f), 3, FX_SEED + 701u);
    float fine = 0.72f + 0.48f * fbm3_ridge(dir_p * 28.0f - V3(0.0f, t_s * 0.14f, dist * 2.2f), 2, FX_SEED + 887u);

    V3 col = col_shock_core() * (leading * 2.25f)
           + col_shock_outer() * (wake * streak * fine * 0.92f)
           + col_magma_mid() * (hot_inner * streak * 0.62f);
    return col * intensity;
}

// ---------------------------------------------------------------------------
// Craggy Faceted Tumbling Ember-Crusted 3D Asteroid Debris Chunks
// Smooth low-frequency rock facets eliminate speckled aliasing completely!
// ---------------------------------------------------------------------------
struct DebrisHit { bool hit = false; float t = 1.0e9f; V3 rgb; };

inline DebrisHit trace_ember_debris(
    const V3& ro, const V3& rd, const V3& center,
    float expansion, int count, float t_s, float ember_glow = 1.0f
) {
    DebrisHit res;
    V3 sun = sun_dir();

    for (int i = 0; i < count; ++i) {
        uint32_t si = FX_SEED + uint32_t(i) * 197u;
        float u1 = hash_f32(si + 1u) * 2.0f - 1.0f;
        float u2 = hash_f32(si + 2u) * TAU;
        float sq = std::sqrt(maxf(0.0f, 1.0f - u1 * u1));
        V3 dir(sq * std::cos(u2), u1 * 0.72f, sq * std::sin(u2));
        float spd = 0.42f + 1.55f * hash_f32(si + 3u);
        float base_rad = 0.036f + 0.125f * safe_pow(hash_f32(si + 4u), 1.85f);

        if (i < 6) {
            float ang = float(i) * 1.05f + 0.4f;
            dir = unit(V3(std::cos(ang) * 0.72f + (i % 2 == 0 ? 0.15f : -0.2f), (float(i % 3) - 1.0f) * 0.34f, 0.85f));
            spd = 0.92f + 0.25f * float(i % 3);
            base_rad = 0.082f + 0.058f * hash_f32(si + 9u);
        }

        V3 pos = center + dir * (expansion * spd);
        float bt0, bt1;
        if (!ray_sphere(ro, rd, pos, base_rad * 1.45f, bt0, bt1) || bt0 <= 0.0f || bt0 >= res.t) continue;

        float spin_spd = 0.45f + 1.25f * hash_f32(si + 5u);
        V3 spin_ax = unit(V3(hash_f32(si + 6u) - 0.5f, hash_f32(si + 7u) - 0.5f, hash_f32(si + 8u) - 0.5f));
        float spin_a = t_s * spin_spd + hash_f32(si + 12u) * TAU;

        auto rock_sdf = [&](const V3& wp) -> float {
            V3 rel = rotate_axis(wp - pos, spin_ax, spin_a);
            float rl = len(rel);
            V3 rn = rel * (1.0f / maxf(rl, 1.0e-5f));
            float flat = 0.62f + 0.42f * absf(dot(rn, V3(0.0f, 1.0f, 0.0f)));
            // Smooth broad angular rock planes (zero speckled noise!)
            float disp = vnoise3(rn * 1.9f, si + 19u) * 0.7f + vnoise3(rn * 3.4f, si + 31u) * 0.3f;
            return rl - base_rad * (0.68f + 0.58f * disp) * flat;
        };

        float tm = maxf(0.0f, bt0);
        bool hit_r = false;
        for (int s = 0; s < 18; ++s) {
            if (tm > bt1 || tm >= res.t) break;
            float d = rock_sdf(ro + rd * tm);
            if (d < 0.0018f) { hit_r = true; break; }
            tm += maxf(d * 0.72f, 0.004f);
        }
        if (hit_r) {
            V3 p_hit = ro + rd * tm;
            float ep = base_rad * 0.08f;
            float dx = rock_sdf(p_hit + V3(ep, 0, 0)) - rock_sdf(p_hit - V3(ep, 0, 0));
            float dy = rock_sdf(p_hit + V3(0, ep, 0)) - rock_sdf(p_hit - V3(0, ep, 0));
            float dz = rock_sdf(p_hit + V3(0, 0, ep)) - rock_sdf(p_hit - V3(0, 0, ep));
            V3 n = unit(V3(dx, dy, dz));
            V3 nr = rotate_axis(n, spin_ax, spin_a);

            // Smooth low-frequency basalt grain + crisp glowing molten veins on core-facing side
            float rock_tex = vnoise3(nr * 2.2f, si + 41u);
            float vein = fbm3_ridge(nr * 1.5f, 2, si + 71u);
            float ndl = maxf(0.0f, dot(n, sun));
            V3 rock_col = V3(0.062f, 0.056f, 0.052f) * (0.48f + 0.75f * rock_tex);
            V3 to_core = unit(center - p_hit);
            float core_face = maxf(0.0f, dot(n, to_core));
            float ember_mask = smoothstep(0.68f, 0.94f, vein) * (0.28f + 0.72f * core_face) * ember_glow;
            V3 ember = col_magma_mid() * (ember_mask * 1.35f) + col_magma_hot() * (safe_pow(ember_mask, 3.0f) * 0.75f);

            res.hit = true;
            res.t = tm;
            res.rgb = rock_col * (sun_radiance() * (ndl * 0.85f)) + rock_col * space_fill() + ember;
        }
    }
    return res;
}

} // namespace pi
