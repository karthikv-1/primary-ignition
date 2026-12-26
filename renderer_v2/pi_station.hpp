#pragma once
// Primary Ignition v2 — Living Operational Megastructure Station Module.
// Preserves Wave 1.5 gunmetal armor lookdev & canonical concave dish geometry,
// while completely replacing v1's lifeless cube-city flyover with:
//   - Multi-scale irregular staggered armor plates & recessed canyons (ZERO uniform cubes)
//   - Recessed lit hangar bays with volumetric sweeping searchlight cones
//   - Volumetric trench haze
//   - Blinking red & amber aviation navigation strobes (WCAG 2.3.1 safe staggered pulses)
//   - Rotating dual-barrel turbolaser turrets on armored octagonal bastions
//   - Patrolling twin-wing fighter pairs with faint cyan ion engine trails

#include "pi_core.hpp"
#include <vector>

namespace pi {

static constexpr float STATION_RADIUS = 1.0f;
static constexpr float TRENCH_HALF_H = 0.030f;
static constexpr float TRENCH_DEPTH = 0.064f;
static constexpr float DISH_ANG_COS = 0.880f;
static constexpr float DISH_RIM_R = 0.472f;
static constexpr float DISH_SPHERE_DIST = 1.44f;
static constexpr float DISH_SPHERE_R = 0.655f;

inline V3 dish_axis() { return unit(V3(0.42f, 0.56f, 0.71f)); }

inline void dish_frame(const V3& axis, V3& u, V3& v, V3& n) {
    V3 ref_up = absf(axis.y) < 0.9f ? V3(0, 1, 0) : V3(1, 0, 0);
    u = unit(cross(ref_up, axis));
    v = cross(axis, u);
    n = axis;
}

inline V3 emitter_pos(const V3& center, float radius, const V3& axis, int i) {
    V3 u, v, n;
    dish_frame(axis, u, v, n);
    float ang = float(i) * (TAU / 8.0f) + (PI / 8.0f);
    V3 radial = u * std::cos(ang) + v * std::sin(ang);
    float rim_d = radius * 0.365f;
    float bowl_z = radius * 0.922f;
    return center + n * bowl_z + radial * rim_d;
}

inline V3 dish_focus_point(const V3& center, float radius, const V3& axis) {
    return center + axis * (radius * 1.44f);
}

inline V3 emitter_rib_point(const V3& center, float radius, const V3& axis, int i, float frac) {
    // frac 0 = focal well rim (inner), frac 1 = emitter tower tip (outer)
    V3 u, v, n;
    dish_frame(axis, u, v, n);
    float ang = float(i) * (TAU / 8.0f) + (PI / 8.0f);
    V3 radial = u * std::cos(ang) + v * std::sin(ang);
    float r_local = lerpf(0.068f, 0.365f, frac);
    float bowl_z = DISH_SPHERE_DIST - std::sqrt(maxf(0.001f, DISH_SPHERE_R * DISH_SPHERE_R - r_local * r_local));
    return center + (n * (bowl_z + 0.008f) + radial * r_local) * radius;
}

// ---------------------------------------------------------------------------
// Canonical Station SDF (dish, 8 towers, focal well, equatorial trench, polar spires)
// ---------------------------------------------------------------------------
inline float station_local_sdf(const V3& p, const V3& axis) {
    float r = len(p);
    float d = r - STATION_RADIUS;

    float ay = absf(p.y);
    float tr_edge = ay - TRENCH_HALF_H;
    float tr_floor = (STATION_RADIUS - TRENCH_DEPTH) - r;
    if (tr_edge < 0.0f) {
        float trench_d = maxf(tr_edge, -tr_floor);
        if (trench_d < 0.0f) d = maxf(d, -tr_edge);
        d = maxf(r - (STATION_RADIUS - TRENCH_DEPTH), d);
    }

    V3 dc = axis * DISH_SPHERE_DIST;
    float d_bowl = len(p - dc) - DISH_SPHERE_R;
    d = maxf(d, -d_bowl);

    float ax_d = dot(p, axis);
    if (ax_d > 0.52f) {
        V3 rel = p - axis * ax_d;
        float rho = len(rel);
        float collar_ring = absf(rho - 0.474f) - 0.012f;
        if (collar_ring < 0.01f && r > 0.85f && r < 1.03f) {
            d = minf(d, maxf(collar_ring, r - 1.008f));
        }
        if (rho < 0.092f && ax_d > 0.72f) {
            float well_cut = 0.768f - ax_d;
            float well_wall = rho - 0.068f;
            d = maxf(d, -maxf(well_wall, well_cut));
        }
        if (rho > 0.31f && rho < 0.42f && ax_d > 0.82f && ax_d < 1.02f) {
            V3 du, dv, dn;
            dish_frame(axis, du, dv, dn);
            float px = dot(rel, du), pz = dot(rel, dv);
            float ang = std::atan2(pz, px) - (PI / 8.0f);
            float sector = TAU / 8.0f;
            float mod_a = ang - std::floor(ang / sector + 0.5f) * sector;
            float tx = rho * std::cos(mod_a) - 0.365f;
            float tz = rho * std::sin(mod_a);
            float h_frac = clamp01((ax_d - 0.875f) / 0.068f);
            float rad_taper = lerpf(0.022f, 0.013f, h_frac);
            float horiz = std::sqrt(tx * tx + tz * tz) - rad_taper;
            float vert = absf(ax_d - 0.908f) - 0.036f;
            d = minf(d, maxf(horiz, vert));
        }
    }

    float rho_p = std::sqrt(p.x * p.x + p.z * p.z);
    if (ay > 0.94f && rho_p < 0.072f) {
        float t_h = 0.044f * (1.0f - smoothstep(0.018f, 0.068f, rho_p));
        d = minf(d, ay - (1.0f + t_h));
    }
    return d;
}

// Cube-projected irregular staggered BSP armor plates (ZERO brick-wall grid!)
inline void station_cube_uv(const V3& p, float& u, float& v, uint32_t& fid) {
    float ax = absf(p.x), ay = absf(p.y), az = absf(p.z);
    if (ax >= ay && ax >= az) {
        float inv = 1.0f / maxf(ax, 1.0e-5f);
        fid = p.x > 0.0f ? 0u : 1u;
        u = p.z * inv; v = p.y * inv;
    } else if (ay >= ax && ay >= az) {
        float inv = 1.0f / maxf(ay, 1.0e-5f);
        fid = p.y > 0.0f ? 2u : 3u;
        u = p.x * inv; v = p.z * inv;
    } else {
        float inv = 1.0f / maxf(az, 1.0e-5f);
        fid = p.z > 0.0f ? 4u : 5u;
        u = p.x * inv; v = p.y * inv;
    }
}

struct PlateRes { float hash, edge, lx, ly; };
inline PlateRes plate_subdiv(float u, float v, uint32_t seed, int depth = 4) {
    float lx = clamp01((u + 1.0f) * 0.5f);
    float ly = clamp01((v + 1.0f) * 0.5f);
    float edge = 1.0f;
    uint32_t sid = seed;
    for (int lvl = 0; lvl < depth; ++lvl) {
        uint32_t lu = uint32_t(lvl);
        float h_split = hash_f32(sid + lu * 37u);
        float h_pos = 0.27f + 0.46f * hash_f32(sid + lu * 101u + 13u);
        if (h_split > 0.5f) {
            edge = minf(edge, absf(ly - h_pos));
            if (ly < h_pos) {
                ly /= h_pos;
                sid = hash_u32(sid * 1664525u + 1013904223u);
            } else {
                ly = (ly - h_pos) / (1.0f - h_pos);
                sid = hash_u32(sid * 2246822519u + 3266489917u);
            }
        } else {
            edge = minf(edge, absf(lx - h_pos));
            if (lx < h_pos) {
                lx /= h_pos;
                sid = hash_u32(sid * 668265263u + 374761393u);
            } else {
                lx = (lx - h_pos) / (1.0f - h_pos);
                sid = hash_u32(sid * 3266489917u + 668265263u);
            }
        }
    }
    return {hash_f32(sid), edge, lx, ly};
}

struct StationDetail {
    float tone, bump, ao, rough, metal;
    V3 emis;
    bool in_dish, in_trench;
};

inline StationDetail station_surface_detail(const V3& p, const V3& axis, float t_s = 0.0f) {
    StationDetail sd{1.0f, 0.0f, 1.0f, 0.35f, 0.78f, V3(0, 0, 0), false, false};
    V3 du, dv, dn;
    dish_frame(axis, du, dv, dn);
    float ax_dot = dot(unit(p), dn);
    V3 dc = axis * DISH_SPHERE_DIST;
    float dish_dist = absf(len(p - dc) - DISH_SPHERE_R);
    V3 rel_d = p - dn * dot(p, dn);
    float rad_d = len(rel_d);
    bool in_dish = ax_dot > (DISH_ANG_COS - 0.03f) && (dish_dist < 0.065f || rad_d < 0.095f);
    bool in_trench = absf(p.y) < (TRENCH_HALF_H + 0.004f) && !in_dish;

    if (in_dish) {
        sd.in_dish = true;
        float rx = dot(rel_d, du), rz = dot(rel_d, dv);
        float ang = std::atan2(rz, rx);
        float norm_r = clamp01(rad_d / DISH_RIM_R);

        if (norm_r < 0.145f) {
            float well_ring = smoothstep(0.115f, 0.145f, norm_r);
            float sa = (ang + PI) / TAU * 8.0f;
            float spoke_w = smoothstep(0.12f, 0.04f, absf(sa - std::floor(sa) - 0.5f));
            sd.tone = 0.28f + 0.38f * well_ring;
            sd.bump = spoke_w * 0.18f;
            sd.ao = 0.25f + 0.35f * well_ring;
            sd.rough = 0.52f;
            sd.metal = 0.78f;
            return sd;
        }

        float tier_f = norm_r * 10.0f;
        int tier_i = int(std::floor(tier_f));
        float tier_frac = tier_f - float(tier_i);
        float tier_lip = smoothstep(0.0f, 0.08f, tier_frac) * smoothstep(1.0f, 0.94f, tier_frac);
        float tier_step = float(tier_i) / 10.0f;

        float rib24_f = (ang + PI) / TAU * 24.0f;
        float rib24_d = absf((rib24_f - std::floor(rib24_f)) - 0.5f);
        float rib_fine = smoothstep(0.055f, 0.015f, rib24_d);

        float spoke8_f = (ang + PI) / TAU * 8.0f;
        float spoke8_d = absf((spoke8_f - std::floor(spoke8_f)) - 0.5f);
        float spoke_major = smoothstep(0.065f, 0.020f, spoke8_d);

        float wedge_h = hash2(tier_i, int(std::floor(rib24_f)), STATION_SEED + 73u);
        sd.tone = (0.58f + 0.28f * wedge_h + 0.18f * tier_step) * (0.86f + 0.14f * tier_lip);
        sd.bump = tier_lip * 0.42f + rib_fine * 0.28f + spoke_major * 0.62f + wedge_h * 0.08f;
        sd.ao = (0.46f + 0.54f * norm_r) * (0.78f + 0.22f * tier_lip) * (1.0f - 0.18f * spoke_major);
        sd.rough = 0.34f + 0.22f * wedge_h;
        sd.metal = 0.74f + 0.18f * spoke_major;

        // Dark-metallic emitter towers
        float ax_d_t = dot(p, dn);
        if (rad_d > 0.335f && rad_d < 0.398f && ax_d_t > 0.885f) {
            float e_ang = ang - (PI / 8.0f);
            float e_sector = TAU / 8.0f;
            float e_mod = e_ang - std::floor(e_ang / e_sector + 0.5f) * e_sector;
            float etx = rad_d * std::cos(e_mod) - 0.365f;
            float etz = rad_d * std::sin(e_mod);
            if (etx * etx + etz * etz < 0.024f * 0.024f) {
                sd.tone = 0.25f + 0.09f * smoothstep(0.89f, 0.94f, ax_d_t);
                sd.bump = 0.55f; sd.ao = 0.68f; sd.rough = 0.26f; sd.metal = 0.92f;
            }
        }
        // Subtle outer collar beacon strip + occasional blinking red/amber perimeter strobe
        if (norm_r > 0.945f && norm_r < 0.985f && spoke_major < 0.2f) {
            int slot_a = int(std::floor(rib24_f * 3.0f));
            float hs = hash2(tier_i, slot_a, STATION_SEED + 409u);
            if (hs > 0.90f) sd.emis = col_viewport_warm() * 0.65f;
            else if (hs > 0.855f) {
                float pulse = smoothstep(0.4f, 0.96f, 0.5f + 0.5f * std::sin(t_s * 3.2f + hs * 40.0f));
                sd.emis = col_strobe_red() * (pulse * 0.55f);
            }
        }
        return sd;
    }

    if (in_trench) {
        sd.in_trench = true;
        float lon = std::atan2(p.z, p.x);
        float bay_u = (lon + PI) / TAU * 96.0f;
        int bay_i = int(std::floor(bay_u));
        float bay_f = bay_u - float(bay_i);
        float deck_v = ((p.y / TRENCH_HALF_H) * 0.5f + 0.5f) * 4.0f;
        int deck_i = int(std::floor(deck_v));
        float deck_f = deck_v - float(deck_i);
        float h_bay = hash2(bay_i, deck_i, STATION_SEED + 77u);
        float rib = smoothstep(0.0f, 0.10f, bay_f) * smoothstep(1.0f, 0.90f, bay_f);
        float ledge = smoothstep(0.0f, 0.16f, deck_f) * smoothstep(1.0f, 0.84f, deck_f);
        sd.tone = 0.42f + 0.36f * h_bay;
        sd.bump = rib * ledge * (0.45f + 0.55f * h_bay);
        sd.ao = (0.22f + 0.48f * (absf(p.y) / TRENCH_HALF_H)) * (0.65f + 0.35f * rib);
        sd.rough = 0.54f;
        sd.metal = 0.80f;
        if (h_bay > 0.72f && bay_f > 0.16f && bay_f < 0.84f && deck_f > 0.34f && deck_f < 0.66f) {
            if (absf(deck_f - 0.5f) < 0.10f) {
                bool is_cool = h_bay > 0.90f;
                float inten = 0.85f + 0.95f * ((h_bay - 0.72f) / 0.28f);
                sd.emis = (is_cool ? col_viewport_cool() : col_viewport_warm()) * inten;
            }
        }
        return sd;
    }

    float cu, cv; uint32_t fid;
    station_cube_uv(unit(p), cu, cv, fid);
    PlateRes macro = plate_subdiv(cu, cv, STATION_SEED + fid * 7919u, 4);
    float su = cu * 3.0f - std::floor(cu * 3.0f + 1.0f);
    float sv = cv * 3.0f - std::floor(cv * 3.0f + 1.0f);
    int sub_ix = int(std::floor((cu + 1.0f) * 3.0f));
    int sub_iy = int(std::floor((cv + 1.0f) * 3.0f));
    uint32_t sub_seed = STATION_SEED + fid * 31337u + hash_u32(uint32_t(sub_ix * 73 + sub_iy * 197));
    PlateRes mid = plate_subdiv(su * 2.0f - 1.0f, sv * 2.0f - 1.0f, sub_seed, 3);

    float g_u = cu * 18.0f, g_v = cv * 18.0f;
    int g_ix = int(std::floor(g_u + 18.0f)), g_iy = int(std::floor(g_v + 18.0f));
    float g_fu = g_u - std::floor(g_u), g_fv = g_v - std::floor(g_v);
    float h_g = hash3(g_ix, g_iy, int(fid), STATION_SEED + 503u);
    float g_edge = smoothstep(0.0f, 0.04f, g_fu) * smoothstep(1.0f, 0.96f, g_fu)
                 * smoothstep(0.0f, 0.04f, g_fv) * smoothstep(1.0f, 0.96f, g_fv);

    float seam_macro = smoothstep(0.0f, 0.0040f, macro.edge);
    float seam_mid = smoothstep(0.0f, 0.010f, mid.edge);
    float weather = fbm3(p * 11.0f, 2, STATION_SEED + 101u);
    float sector_tone = 0.68f + 0.54f * macro.hash;
    float sub_tone = 0.84f + 0.30f * mid.hash;
    float micro_tone = h_g > 0.68f ? (0.88f + 0.24f * h_g) : 0.96f;
    sd.tone = sector_tone * sub_tone * micro_tone * (0.92f + 0.16f * weather)
            * (0.82f + 0.18f * seam_macro) * (0.90f + 0.10f * seam_mid) * (0.93f + 0.07f * g_edge);
    sd.bump = (0.30f + 0.40f * macro.hash) * seam_macro + (0.14f + 0.20f * mid.hash) * seam_mid
            + (h_g > 0.72f ? 0.12f * g_edge : 0.0f);
    sd.ao = (0.78f + 0.22f * seam_macro) * (0.88f + 0.12f * seam_mid) * (0.94f + 0.06f * g_edge);
    sd.rough = 0.26f + 0.32f * macro.hash + 0.08f * (1.0f - weather);
    sd.metal = 0.68f + 0.26f * mid.hash;

    if (macro.hash > 0.60f && absf(p.y) < 0.78f && macro.lx > 0.10f && macro.lx < 0.90f
        && macro.ly > 0.12f && macro.ly < 0.88f && seam_macro > 0.5f) {
        float row_f = macro.ly * 9.0f;
        int row_i = int(std::floor(row_f));
        float row_frac = row_f - float(row_i);
        float strip_h = hash2(row_i, int(macro.hash * 1000.0f), STATION_SEED + 613u);
        if (strip_h > 0.64f && row_frac > 0.44f && row_frac < 0.56f) {
            float seg_f = macro.lx * 6.0f;
            int seg_i = int(std::floor(seg_f));
            float seg_frac = seg_f - float(seg_i);
            float h_seg = hash2(seg_i, row_i, STATION_SEED + 733u);
            if (h_seg > 0.58f && seg_frac > 0.10f && seg_frac < 0.88f) {
                float pane_frac = seg_frac * 5.0f - std::floor(seg_frac * 5.0f);
                if (pane_frac > 0.18f && pane_frac < 0.82f) {
                    bool is_cool = h_seg > 0.92f;
                    float inten = 0.65f + 0.85f * ((h_seg - 0.58f) / 0.42f);
                    sd.emis = (is_cool ? col_viewport_cool() * 0.75f : col_viewport_warm()) * inten;
                }
            }
        }
    }
    return sd;
}

struct StationHit { bool hit = false; float t = 1.0e9f; V3 rgb; };

// Trace full spherical battle station (used in Proof 02 dish charge & Proof 03 distant silhouette).
inline StationHit trace_station(
    const V3& ro,
    const V3& rd,
    const V3& center,
    float radius,
    const V3& axis,
    float emitter_charge,
    float t_s,
    const V3& planet_bounce_dir = V3(0, 1, 0),
    const V3& planet_bounce_col = V3(0, 0, 0),
    float rib_surge = 0.0f
) {
    StationHit res;
    float bt0 = 0.0f, bt1 = 0.0f;
    if (!ray_sphere(ro, rd, center, radius * 1.07f, bt0, bt1)) return res;

    float t = maxf(0.0f, bt0) / radius;
    float t_max = bt1 / radius;
    V3 ro_l = (ro - center) * (1.0f / radius);
    bool hit = false;
    for (int step = 0; step < 88; ++step) {
        if (t > t_max) break;
        float d = station_local_sdf(ro_l + rd * t, axis);
        if (d < 0.00038f) { hit = true; break; }
        t += maxf(d * 0.84f, 0.0007f);
    }
    if (!hit) return res;

    V3 p_l = ro_l + rd * t;
    const float eps = 0.0006f;
    const V3 k1(1, -1, -1), k2(-1, -1, 1), k3(-1, 1, -1), k4(1, 1, 1);
    V3 g = k1 * station_local_sdf(p_l + k1 * eps, axis)
         + k2 * station_local_sdf(p_l + k2 * eps, axis)
         + k3 * station_local_sdf(p_l + k3 * eps, axis)
         + k4 * station_local_sdf(p_l + k4 * eps, axis);
    V3 n_geom = unit(g);

    StationDetail det = station_surface_detail(p_l, axis, t_s);
    const float beps = 0.0010f;
    float bx = station_surface_detail(p_l + V3(beps, 0, 0), axis, t_s).bump;
    float by = station_surface_detail(p_l + V3(0, beps, 0), axis, t_s).bump;
    float bz = station_surface_detail(p_l + V3(0, 0, beps), axis, t_s).bump;
    V3 bump_g((bx - det.bump) / beps, (by - det.bump) / beps, (bz - det.bump) / beps);
    float bump_str = det.in_dish ? 0.048f : (det.in_trench ? 0.075f : 0.0065f);
    V3 n = unit(n_geom - bump_g * bump_str);

    V3 sun = sun_dir();
    float ndl = maxf(0.0f, dot(n, sun));
    float ndl_geom = dot(n_geom, sun);
    float term_mask = smoothstep(-0.02f, 0.08f, ndl_geom);
    float shadow = 1.0f;
    if (ndl > 0.001f && term_mask > 0.001f) {
        V3 s_ro = p_l + n_geom * 0.0028f;
        float st = 0.004f;
        for (int ss = 0; ss < 38; ++ss) {
            if (st > 1.38f) break;
            V3 sp = s_ro + sun * st;
            if (len(sp) > 1.08f) break;
            float sd = station_local_sdf(sp, axis);
            if (sd < 0.00045f) { shadow = 0.0f; break; }
            shadow = minf(shadow, clamp01(sd * 96.0f / maxf(st, 0.045f)));
            st += maxf(sd * 0.85f, 0.0040f);
        }
    }

    V3 base_col = det.in_trench ? col_hull_dark() * det.tone
                : (det.in_dish ? lerp3(col_hull_dark(), col_hull_mid(), 0.72f) * det.tone
                               : col_hull_light() * det.tone);

    V3 view_d = -rd;
    V3 half_v = unit(sun + view_d);
    float ndh = maxf(0.0f, dot(n, half_v));
    float ndv = maxf(0.001f, dot(n, view_d));
    float a2 = det.rough * det.rough * det.rough * det.rough;
    float denom = ndh * ndh * (a2 - 1.0f) + 1.0f;
    float ggx_d = a2 / maxf(PI * denom * denom, 1.0e-4f);
    V3 f0 = lerp3(V3(0.04f, 0.04f, 0.04f), base_col, det.metal);
    V3 fres = lerp3(f0, V3(1, 1, 1), safe_pow(clamp01(1.0f - ndv), 5.0f));
    float spec_k = clampf(ggx_d * 0.36f, 0.0f, 2.4f);

    V3 sun_lit = sun_radiance() * (ndl * term_mask * shadow);
    V3 diff = base_col * (1.0f - det.metal * 0.55f) * sun_lit;
    V3 spec = fres * (sun_lit * spec_k);
    V3 fill = base_col * (space_fill() * ((0.55f + 0.65f * ndv) * det.ao));
    V3 bounce = base_col * (planet_bounce_col * (maxf(0.0f, dot(n, planet_bounce_dir)) * det.ao * 0.65f));
    float edge_rim = safe_pow(clamp01(1.0f - ndv), 4.2f) * smoothstep(-0.08f, 0.35f, ndl_geom);
    V3 rim_col = V3(0.22f, 0.27f, 0.35f) * (edge_rim * 0.28f);

    V3 emis = det.emis;
    if (det.in_dish && (emitter_charge > 0.001f || rib_surge > 0.001f)) {
        V3 du, dv, dn;
        dish_frame(axis, du, dv, dn);
        V3 rel = p_l - dn * dot(p_l, dn);
        float rad = len(rel);
        float ang = std::atan2(dot(rel, dv), dot(rel, du));

        // Ambient emerald ionized bounce washing across the concave bowl ribs
        float center_glow = std::exp(-rad * rad * 36.0f);
        float rim_bounce = smoothstep(0.47f, 0.0f, rad) * 0.28f;
        emis += col_beam_emerald() * ((center_glow * 1.4f + rim_bounce) * maxf(emitter_charge, rib_surge * 0.7f) * 0.26f);

        // Surging multi-stage plasma racing outward->inward along the 8 major ribs!
        if (rib_surge > 0.001f) {
            float e_ang = ang - (PI / 8.0f);
            float sector = TAU / 8.0f;
            float e_mod = e_ang - std::floor(e_ang / sector + 0.5f) * sector;
            float dist_rib = rad * absf(std::sin(e_mod));
            float rib_line = std::exp(-dist_rib * dist_rib * 5200.0f);
            float rib_halo = std::exp(-dist_rib * 90.0f) * 0.35f;
            // Traveling plasma wave moving inward toward central well & back up towers
            float norm_r = clamp01(rad / DISH_RIM_R);
            float wave1 = smoothstep(0.2f, 0.98f, 0.5f + 0.5f * std::sin(norm_r * 22.0f - t_s * 16.0f));
            float wave2 = smoothstep(0.35f, 0.99f, 0.5f + 0.5f * std::sin(norm_r * 38.0f - t_s * 27.0f + e_ang * 2.0f));
            float pulse_k = (0.35f + 0.95f * wave1 + 0.75f * wave2) * rib_surge;
            if (norm_r > 0.12f && norm_r < 0.96f) {
                emis += col_beam_emerald() * ((rib_line * 2.2f + rib_halo) * pulse_k);
                emis += col_beam_core() * (rib_line * wave2 * rib_surge * 1.1f);
            }
        }

        // 8 focused emitter tower optic lenses
        float best_e = 0.0f;
        for (int ei = 0; ei < 8; ++ei) {
            float ea = float(ei) * (TAU / 8.0f) + (PI / 8.0f);
            float dx = dot(rel, du) - 0.365f * std::cos(ea);
            float dz = dot(rel, dv) - 0.365f * std::sin(ea);
            best_e = maxf(best_e, std::exp(-(dx * dx + dz * dz) * 14000.0f));
        }
        float iris_k = smoothstep(0.06f, 0.58f, emitter_charge);
        float core_k = smoothstep(0.32f, 0.96f, emitter_charge);
        emis += col_beam_emerald() * (best_e * iris_k * 1.45f);
        emis += col_beam_core() * (best_e * core_k * core_k * 1.75f);
    }

    float vp_mix = 1.0f - 0.45f * shadow * ndl * term_mask;
    res.hit = true;
    res.t = t * radius;
    res.rgb = diff + spec + fill + bounce + rim_col + emis * vp_mix;
    return res;
}

// ===========================================================================
// PROOF 01: LIVING, OPERATIONAL LOW-ALTITUDE BATTLE STATION HULL FLYOVER
// Curving megastructure horizon in local world coords (X along flight path,
// Z away from camera along main canyon/hull, Y up over curved sphere of R=26).
// ZERO uniform grey cubes! Multi-scale irregular BSP slabs, deep recessed
// hangar bays with sweeping volumetric light cones, volumetric canyon haze,
// blinking red/amber aviation strobes, rotating dual-barrel turbolaser turrets,
// and 3 patrolling twin-wing fighter pairs with cyan ion engine trails!
// ===========================================================================
namespace hull {

static constexpr float SPHERE_R = 28.0f;

struct TurretSpec {
    float x, z;
    float base_r, base_h;
    float yaw0, yaw_rate;
    float pitch0, pitch_amp;
    float phase;
};

struct HangarSpec {
    float x0, x1, z_wall, y_lo, y_hi;
    float spot_phase;
    bool cool;
};

struct StrobeSpec {
    V3 pos;
    float freq;
    float phase;
    bool amber;
};

struct FighterElem {
    // Pair of twin-wing fighters flying along smooth curved trajectory
    V3 start;
    V3 vel;
    V3 curve_acc;
    float speed_wob;
    float sep_x, sep_y, sep_z;
    float scale;
    float phase;
};

inline float curved_y(float x, float z) {
    // Gentle massive planetary curvature dipping down smoothly toward the horizon
    return -(x * x + z * z) / (2.0f * SPHERE_R);
}

inline V3 to_hull_local(const V3& p) {
    // Subtract curvature so surface SDF lives on a flat tangent plane at y_h = 0!
    return V3(p.x, p.y - curved_y(p.x, p.z), p.z);
}

// Fixed hand-crafted hero operational landmarks along the flyover corridor (X in [-2.5..10], Z in [-5..14])
inline const std::vector<TurretSpec>& get_turrets() {
    static const std::vector<TurretSpec> t = {
        { -0.45f, 1.85f, 0.34f, 0.24f,  0.35f,  0.22f, 0.22f, 0.08f, 0.0f },
        {  2.25f, 2.35f, 0.38f, 0.28f, -0.55f,  0.19f, 0.30f, 0.10f, 1.4f },
        {  4.95f, 1.65f, 0.32f, 0.22f,  0.80f, -0.24f, 0.25f, 0.07f, 2.7f },
        {  1.15f, 5.10f, 0.42f, 0.31f, -0.20f,  0.16f, 0.34f, 0.09f, 3.8f },
        {  4.10f, 5.65f, 0.39f, 0.27f,  1.10f, -0.18f, 0.24f, 0.08f, 4.9f },
    };
    return t;
}

inline const std::vector<HangarSpec>& get_hangars() {
    // Recessed lit hangar bays carved right into the main canyon north & south walls
    static const std::vector<HangarSpec> h = {
        {  0.20f, 1.45f, 3.15f, -0.44f, -0.08f, 0.3f, false },
        {  3.05f, 4.35f, 3.15f, -0.44f, -0.06f, 2.1f, true  },
        {  5.85f, 7.10f, 3.15f, -0.44f, -0.08f, 4.0f, false },
        {  1.55f, 2.65f, 1.15f, -0.40f, -0.10f, 1.2f, true  },
        {  4.50f, 5.55f, 1.15f, -0.40f, -0.10f, 3.3f, false },
    };
    return h;
}

inline const std::vector<StrobeSpec>& get_strobes() {
    static const std::vector<StrobeSpec> s = {
        { V3(-0.45f, 0.56f, 1.85f), 0.72f, 0.2f, false },
        { V3( 2.25f, 0.64f, 2.35f), 0.58f, 1.9f, true  },
        { V3( 4.95f, 0.54f, 1.65f), 0.80f, 3.5f, false },
        { V3( 1.15f, 0.71f, 5.10f), 0.62f, 0.9f, false },
        { V3( 4.10f, 0.66f, 5.65f), 0.68f, 4.2f, true  },
        { V3( 0.22f, -0.04f, 3.10f), 0.88f, 0.5f, true  },
        { V3( 1.43f, -0.04f, 3.10f), 0.88f, 1.3f, true  },
        { V3( 3.07f, -0.02f, 3.10f), 0.76f, 2.4f, false },
        { V3( 4.33f, -0.02f, 3.10f), 0.76f, 3.1f, false },
        { V3( 5.87f, -0.04f, 3.10f), 0.82f, 0.1f, true  },
        { V3( 7.08f, -0.04f, 3.10f), 0.82f, 1.1f, false },
        { V3(-1.35f, 0.42f, 4.20f), 0.65f, 2.8f, false },
        { V3( 6.20f, 0.58f, 4.65f), 0.70f, 5.0f, true  },
        { V3( 2.85f, 0.86f, 7.60f), 0.52f, 1.5f, false },
        { V3( 0.10f, 0.78f, 7.90f), 0.60f, 3.9f, true  },
        { V3( 5.40f, 0.75f, 8.20f), 0.64f, 0.7f, false },
    };
    return s;
}

inline const std::vector<FighterElem>& get_fighter_pairs() {
    static const std::vector<FighterElem> f = {
        // Pair 1: hero foreground-mid patrol banking left->right across the trench
        { V3(-0.35f, 0.78f, 2.65f), V3(1.18f, 0.04f, 0.28f), V3(0.0f, -0.01f, 0.02f), 0.04f, 0.16f, -0.05f, 0.22f, 0.072f, 0.0f },
        // Pair 2: mid-distant patrol cruising right->left over the upper armor ridge
        { V3( 6.30f, 1.12f, 5.20f), V3(-0.98f, -0.02f, -0.18f), V3(0.0f, 0.008f, 0.01f), 0.05f, -0.22f, 0.06f, 0.28f, 0.088f, 1.6f },
        // Pair 3: distant fast escort pair sweeping across the sunlit horizon ridge
        { V3( 0.90f, 1.48f, 8.80f), V3(1.38f, 0.03f, -0.22f), V3(0.0f, -0.006f, -0.01f), 0.03f, 0.26f, 0.08f, 0.30f, 0.095f, 3.1f },
    };
    return f;
}

inline float sd_box(const V3& p, const V3& b) {
    V3 q(absf(p.x) - b.x, absf(p.y) - b.y, absf(p.z) - b.z);
    return len(V3(maxf(q.x, 0.0f), maxf(q.y, 0.0f), maxf(q.z, 0.0f))) + minf(maxf(q.x, maxf(q.y, q.z)), 0.0f);
}

inline float sd_cyl_y(const V3& p, float r, float h) {
    float dx = std::sqrt(p.x * p.x + p.z * p.z) - r;
    float dy = absf(p.y) - h;
    return minf(maxf(dx, dy), 0.0f) + len(V3(maxf(dx, 0.0f), maxf(dy, 0.0f), 0.0f));
}

inline float sd_capsule(const V3& p, const V3& a, const V3& b, float r) {
    V3 pa = p - a, ba = b - a;
    float h = clamp01(dot(pa, ba) / maxf(dot(ba, ba), 1.0e-6f));
    return len(pa - ba * h) - r;
}

// Irregular staggered macro-armor plate height & seams (ZERO uniform cube grid!)
struct HullPlate {
    float h;
    float tone;
    float seam;
    float ridge_mask;
    float bay_mask;
    uint32_t id;
};

inline HullPlate eval_irregular_armor(float x, float z) {
    // Domain-warp only slightly at orthogonal scale by using 2 offset BSP super-cells (4.5m x 4.5m)
    const float cell = 4.6f;
    float fx = x / cell, fz = z / cell;
    int ix = int(std::floor(fx)), iz = int(std::floor(fz));
    float u = fx - float(ix);
    float v = fz - float(iz);
    uint32_t cseed = STATION_SEED + hash_u32(uint32_t(ix * 73856093 ^ iz * 19349663));

    PlateRes p1 = plate_subdiv(u * 2.0f - 1.0f, v * 2.0f - 1.0f, cseed, 3);
    // Secondary staggered inset deck slab within each macro plate (gives layered stepped silhouette!)
    float su = p1.lx * 2.0f - 1.0f;
    float sv = p1.ly * 2.0f - 1.0f;
    PlateRes p2 = plate_subdiv(su, sv, hash_u32(cseed ^ uint32_t(p1.hash * 99991.0f)), 2);

    float seam1 = smoothstep(0.0f, 0.016f, p1.edge);
    float seam2 = smoothstep(0.0f, 0.028f, p2.edge);

    // Varied stepped armor terraces (low wide decks, occasional tall armored bunker ridges, flat recessed service channels)
    float tier = (p1.hash < 0.28f) ? 0.02f : (p1.hash < 0.65f ? 0.14f + 0.14f * p1.hash : 0.30f + 0.26f * (p1.hash - 0.65f) / 0.35f);
    float sub_step = (p2.hash > 0.56f) ? (0.045f + 0.12f * p2.hash) : -0.025f;

    // Beveled slab edges so grazing sunlight catches razor titanium highlights!
    float h = (tier + sub_step) * (0.76f + 0.24f * seam1) * (0.88f + 0.12f * seam2);
    float tone = (0.58f + 0.58f * p1.hash) * (0.82f + 0.30f * p2.hash) * (0.74f + 0.26f * seam1) * (0.88f + 0.12f * seam2);
    // Keep hero structural flat deck tops cleanly machined
    float ridge_mask = p2.hash > 0.78f ? 1.0f : 0.0f;
    float bay_mask = (p1.hash > 0.35f && p1.hash < 0.58f && p2.edge > 0.08f) ? 1.0f : 0.0f;
    return {h, tone, seam1 * seam2, ridge_mask, bay_mask, uint32_t(p1.hash * 10000.0f)};
}

// Evaluate SDF of rotating turbolaser turrets (octagonal armored bastion + rotating housing + twin slewing barrels)
inline float eval_turrets_sdf(const V3& pl, float t_s, int& out_hit_part) {
    float best = 1.0e9f;
    out_hit_part = 0; // 1 = bastion, 2 = head, 3 = barrel
    for (const auto& ts : get_turrets()) {
        V3 q(pl.x - ts.x, pl.y, pl.z - ts.z);
        if (absf(q.x) > 1.0f || absf(q.z) > 1.0f || q.y > 1.2f || q.y < -0.6f) continue;

        // Tapered octagonal armored plinth (approximated cleanly by box + rotated box intersection)
        float bx1 = sd_box(q - V3(0, ts.base_h * 0.5f, 0), V3(ts.base_r * 0.92f, ts.base_h * 0.55f, ts.base_r * 0.92f));
        float rx = 0.7071f * (q.x - q.z), rz = 0.7071f * (q.x + q.z);
        float bx2 = sd_box(V3(rx, q.y - ts.base_h * 0.5f, rz), V3(ts.base_r * 0.92f, ts.base_h * 0.55f, ts.base_r * 0.92f));
        float d_base = maxf(bx1, bx2) - 0.015f;
        if (d_base < best) { best = d_base; out_hit_part = 1; }

        // Rotating turret armored dome/housing
        float yaw = ts.yaw0 + t_s * ts.yaw_rate;
        float pitch = ts.pitch0 + ts.pitch_amp * std::sin(t_s * 0.85f + ts.phase);
        V3 head_p = q - V3(0, ts.base_h + 0.11f, 0);
        float cy = std::cos(yaw), sy = std::sin(yaw);
        V3 lh(cy * head_p.x - sy * head_p.z, head_p.y, sy * head_p.x + cy * head_p.z);
        float d_head = sd_box(lh, V3(ts.base_r * 0.56f, 0.105f, ts.base_r * 0.64f)) - 0.022f;
        // Sloped side cheek plating
        float d_top = sd_box(lh - V3(0, 0.085f, -0.02f), V3(ts.base_r * 0.40f, 0.05f, ts.base_r * 0.44f)) - 0.012f;
        d_head = minf(d_head, d_top);
        if (d_head < best) { best = d_head; out_hit_part = 2; }

        // Twin elevated dual barrels slewing visibly across the shot!
        float cp = std::cos(pitch), sp = std::sin(pitch);
        for (int side = -1; side <= 1; side += 2) {
            V3 bp = lh - V3(float(side) * 0.078f, 0.03f, 0.10f);
            V3 br(bp.x, cp * bp.y - sp * bp.z, sp * bp.y + cp * bp.z);
            float d_bar = sd_capsule(br, V3(0, 0, 0.0f), V3(0, 0, 0.44f), 0.020f);
            float d_muz = sd_cyl_y(V3(br.x, br.z - 0.42f, br.y), 0.029f, 0.038f);
            d_bar = minf(d_bar, d_muz);
            if (d_bar < best) { best = d_bar; out_hit_part = 3; }
        }
    }
    return best;
}

// Evaluate SDF of hull corridor + recessed canyon + carved hangar bays + rotating turrets
inline float hull_sdf(const V3& p_world, float t_s, int& out_mat) {
    V3 pl = to_hull_local(p_world);
    out_mat = 0; // 0=armor, 1=trench, 2=turret, 3=hangar_interior, 4=conduit

    // Primary deep equatorial canyon running left->right (along X) at Z in [1.15 .. 3.15]
    float trench_z0 = 1.15f, trench_z1 = 3.15f;
    float in_trench_z = smoothstep(trench_z0 - 0.10f, trench_z0 + 0.04f, pl.z)
                      * smoothstep(trench_z1 + 0.10f, trench_z1 - 0.04f, pl.z);
    float d_base = pl.y + 0.46f * in_trench_z;

    // Irregular layered armor plates outside the deep canyon
    HullPlate hp = eval_irregular_armor(pl.x, pl.z);
    float plate_mask = 1.0f - in_trench_z;
    float d_armor = pl.y - (hp.h * plate_mask - 0.46f * in_trench_z);

    // Tall recessed-rib structural buttresses flanking the canyon walls (gives epic scale!)
    float best = d_armor;
    if (in_trench_z > 0.02f) {
        out_mat = 1;
        // Longitudinal pipe conduits & cross-bridges inside canyon floor
        float pipe_z = absf(std::fmod(absf(pl.z - 1.55f), 0.55f) - 0.275f);
        float d_pipe = maxf(pipe_z - 0.065f, pl.y + 0.36f);
        if (d_pipe < best) { best = d_pipe; out_mat = 4; }
        // Transverse heavy armored bridge struts spanning across the canyon floor every ~2.2 units
        float bx = absf(std::fmod(pl.x + 11.0f, 2.2f) - 1.1f);
        if (bx < 0.26f) {
            float d_strut = maxf(bx - 0.16f, pl.y + 0.20f);
            if (d_strut < best) { best = d_strut; out_mat = 1; }
        }
    }

    // Carve recessed lit hangar bays cleanly into the canyon walls!
    for (const auto& hg : get_hangars()) {
        if (pl.x > hg.x0 - 0.2f && pl.x < hg.x1 + 0.2f && absf(pl.z - hg.z_wall) < 0.65f) {
            float cx = 0.5f * (hg.x0 + hg.x1);
            float hx = 0.5f * (hg.x1 - hg.x0);
            float cy = 0.5f * (hg.y_lo + hg.y_hi);
            float hy = 0.5f * (hg.y_hi - hg.y_lo);
            float z_dir = (hg.z_wall > 2.0f) ? 1.0f : -1.0f;
            V3 box_c(cx, cy, hg.z_wall + z_dir * 0.26f);
            float d_carve = sd_box(pl - box_c, V3(hx, hy, 0.36f));
            // Boolean subtraction carves real 3D recessed hangar cavity!
            if (-d_carve > best) {
                best = -d_carve;
                out_mat = 3;
            }
        }
    }

    // Rotating dual-barrel turbolaser turrets on octagonal bastions
    int t_part = 0;
    float d_tur = eval_turrets_sdf(pl, t_s, t_part);
    if (d_tur < best) {
        best = d_tur;
        out_mat = 2;
    }

    // Occasional distant dorsal sensor towers on upper deck (beyond Z=4.2) for dramatic horizon silhouette
    if (pl.z > 4.2f) {
        float tx = std::floor((pl.x + 1.4f) / 3.4f);
        float tz = std::floor((pl.z) / 3.2f);
        float th = hash2(int(tx), int(tz), STATION_SEED + 881u);
        if (th > 0.62f) {
            V3 tc(tx * 3.4f + 0.3f, 0.0f, tz * 3.2f + 1.6f);
            V3 q = pl - tc;
            float base_w = 0.28f + 0.24f * th;
            float tow_h = 0.35f + 0.62f * (th - 0.62f) / 0.38f;
            float d_tow = sd_box(q - V3(0, tow_h * 0.5f, 0), V3(base_w, tow_h * 0.5f, base_w * 0.72f)) - 0.015f;
            float d_cap = sd_box(q - V3(0, tow_h + 0.06f, 0), V3(base_w * 1.15f, 0.06f, base_w * 0.55f)) - 0.01f;
            float d_mast = sd_cyl_y(q - V3(0.08f, tow_h + 0.26f, 0), 0.016f, 0.22f);
            float d_t = minf(minf(d_tow, d_cap), d_mast);
            if (d_t < best) { best = d_t; out_mat = 0; }
        }
    }

    (void)d_base;
    return best;
}

inline V3 fighter_pos(const FighterElem& f, int slot, float t_s) {
    V3 base = f.start + f.vel * t_s + f.curve_acc * (t_s * t_s * 0.5f);
    float bob = std::sin(t_s * 2.1f + f.phase + float(slot) * 1.3f) * f.speed_wob;
    base.y += bob;
    if (slot == 1) {
        base += V3(f.sep_x, f.sep_y, f.sep_z);
    }
    return base;
}

// Crisp twin-wing Imperial H-profile fighter silhouette SDF (in fighter-local frame: +Z forward, +Y up, +X right)
inline float sd_fighter(const V3& lp, float sc) {
    V3 p = lp * (1.0f / sc);
    // Spherical cockpit pod
    float d_pod = len(p) - 0.34f;
    // Horizontal wing pylons
    float d_strut = sd_box(p, V3(0.92f, 0.08f, 0.14f));
    // Twin vertical hexagonal solar wings (iconic crisp silhouette!)
    float d_wl = sd_box(p - V3(-0.92f, 0, 0), V3(0.06f, 0.96f, 0.72f));
    float d_wr = sd_box(p - V3( 0.92f, 0, 0), V3(0.06f, 0.96f, 0.72f));
    return minf(minf(d_pod, d_strut), minf(d_wl, d_wr)) * sc;
}

// Analytic/fast ray-march overlay for patrolling fighter pairs + luminous cyan twin ion trails
inline void eval_fighters_and_trails(
    const V3& ro, const V3& rd, float t_s, float t_max_occlude,
    bool& hit_solid, float& t_solid, V3& solid_col, V3& trail_add
) {
    hit_solid = false;
    t_solid = t_max_occlude;
    trail_add = V3(0, 0, 0);
    V3 sun = sun_dir();

    for (const auto& fe : get_fighter_pairs()) {
        for (int slot = 0; slot < 2; ++slot) {
            V3 pos = fighter_pos(fe, slot, t_s);
            V3 pos_prev = fighter_pos(fe, slot, t_s - 0.04f);
            V3 fwd = unit(pos - pos_prev);
            V3 up_w(0, 1, 0);
            V3 right = unit(cross(fwd, up_w));
            V3 up = cross(right, fwd);

            // Slight roll bank during turn
            float bank = std::sin(t_s * 1.4f + fe.phase + float(slot) * 0.7f) * 0.25f;
            right = unit(right * std::cos(bank) + up * std::sin(bank));
            up = cross(right, fwd);

            // Bounding sphere check for crisp fighter body
            float bt0, bt1;
            if (ray_sphere(ro, rd, pos, fe.scale * 1.65f, bt0, bt1) && bt0 > 0.0f && bt0 < t_solid) {
                float tm = maxf(0.0f, bt0);
                for (int s = 0; s < 20; ++s) {
                    if (tm > bt1 || tm > t_solid) break;
                    V3 d = (ro + rd * tm) - pos;
                    V3 lp(dot(d, right), dot(d, up), dot(d, fwd));
                    float df = sd_fighter(lp, fe.scale);
                    if (df < 0.0012f) {
                        hit_solid = true;
                        t_solid = tm;
                        // Finite-diff normal
                        const float ep = 0.002f;
                        float dx = sd_fighter(lp + V3(ep, 0, 0), fe.scale) - df;
                        float dy = sd_fighter(lp + V3(0, ep, 0), fe.scale) - df;
                        float dz = sd_fighter(lp + V3(0, 0, ep), fe.scale) - df;
                        V3 n_l = unit(V3(dx, dy, dz));
                        V3 n_w = unit(right * n_l.x + up * n_l.y + fwd * n_l.z);
                        float ndl = maxf(0.0f, dot(n_w, sun));
                        V3 body_col(0.042f, 0.048f, 0.058f);
                        solid_col = body_col * (sun_radiance() * (0.25f + 1.25f * ndl)) + space_fill() * 0.45f;
                        // Tiny crisp backlit ion engine dot on rear pod
                        if (lp.z < -fe.scale * 0.22f && absf(lp.x) < fe.scale * 0.24f && absf(lp.y) < fe.scale * 0.22f) {
                            solid_col += col_ion_blue() * 1.5f;
                        }
                        break;
                    }
                    tm += maxf(df * 0.85f, 0.0025f);
                }
            }

            // Faint glowing cyan twin ion engine trail tapering behind the fighter!
            V3 tail_a = pos - fwd * (fe.scale * 0.35f);
            V3 tail_b = fighter_pos(fe, slot, maxf(0.0f, t_s - 1.35f));
            float dist_t = 0.0f, s_t = 0.0f, ray_t = 0.0f;
            ray_segment_dist(ro, rd, tail_a, tail_b, dist_t, s_t, ray_t);
            if (ray_t > 0.0f && ray_t < t_solid) {
                float rad = fe.scale * (0.14f + 0.16f * s_t);
                float fall = std::exp(-(dist_t * dist_t) / maxf(rad * rad, 1.0e-6f));
                float fade = safe_pow(1.0f - s_t, 1.75f);
                trail_add += col_ion_blue() * (fall * fade * 0.58f);
                // Bright crisp thruster knot right behind pod
                float knot = std::exp(-(dist_t * dist_t) / maxf(fe.scale * fe.scale * 0.045f, 1.0e-6f))
                           * std::exp(-s_t * 14.0f);
                trail_add += V3(2.8f, 4.8f, 9.5f) * (knot * 0.95f);
            }
        }
    }
}

// Volumetric sweeping hangar searchlight cones + canyon atmospheric haze + blinking red/amber strobes
inline V3 eval_living_volumetrics(const V3& ro, const V3& rd, float t_max, float t_s) {
    V3 acc(0, 0, 0);

    // 1. Volumetric hangar light cones sweeping gracefully out of carved canyon bays
    for (const auto& hg : get_hangars()) {
        float cx = 0.5f * (hg.x0 + hg.x1);
        float cy = 0.5f * (hg.y_lo + hg.y_hi) + curved_y(cx, hg.z_wall);
        float z_sign = (hg.z_wall > 2.0f) ? -1.0f : 1.0f;
        V3 apex(cx, cy, hg.z_wall + z_sign * 0.02f);
        float sweep_x = 0.42f * std::sin(t_s * 0.72f + hg.spot_phase);
        float sweep_y = 0.14f + 0.10f * std::cos(t_s * 0.51f + hg.spot_phase * 1.4f);
        V3 dir = unit(V3(sweep_x, sweep_y, z_sign * 0.95f));
        V3 tip = apex + dir * 2.45f;

        float d_seg, s_seg, t_ray;
        ray_segment_dist(ro, rd, apex, tip, d_seg, s_seg, t_ray);
        if (t_ray > 0.0f && t_ray < t_max) {
            float cone_r = 0.09f + 0.46f * s_seg;
            if (d_seg < cone_r * 1.85f) {
                float u = d_seg / cone_r;
                float beam = std::exp(-u * u * 2.6f) * smoothstep(1.0f, 0.08f, s_seg) * smoothstep(0.0f, 0.05f, s_seg);
                V3 lc = hg.cool ? V3(0.42f, 0.72f, 1.15f) : V3(1.25f, 0.82f, 0.36f);
                acc += lc * (beam * 0.28f);
            }
        }
        // Soft luminous hangar mouth spill glow (restrained so bay architecture reads crisply)
        float t_ap = dot(apex - ro, rd);
        if (t_ap > 0.0f && t_ap < t_max + 0.2f) {
            float da = len((ro + rd * t_ap) - apex);
            float spill = std::exp(-da * da * 11.0f);
            V3 lc = hg.cool ? col_viewport_cool() : col_viewport_warm();
            acc += lc * (spill * 0.08f);
        }
    }

    // 2. Subtle volumetric canyon haze inside the deep equatorial trench (gives immense depth!)
    float haze_max = minf(t_max, 18.0f);
    if (haze_max > 0.2f) {
        const int hsteps = 10;
        float dt = haze_max / float(hsteps);
        for (int i = 0; i < hsteps; ++i) {
            float tm = (float(i) + 0.5f) * dt;
            V3 p = ro + rd * tm;
            V3 pl = to_hull_local(p);
            if (pl.y > -0.50f && pl.y < 0.28f && pl.z > 0.9f && pl.z < 3.45f) {
                float in_z = smoothstep(0.9f, 1.3f, pl.z) * smoothstep(3.45f, 3.05f, pl.z);
                float in_y = smoothstep(0.28f, -0.35f, pl.y);
                float dens = in_z * in_y * (0.65f + 0.35f * vnoise3(pl * 1.4f + V3(t_s * 0.12f, 0, 0), STATION_SEED + 313u));
                V3 haze_col = lerp3(V3(0.045f, 0.068f, 0.105f), V3(0.11f, 0.08f, 0.05f), 0.22f * smoothstep(0.0f, 8.0f, pl.x));
                acc += haze_col * (dens * dt * 0.14f);
            }
        }
    }

    // 3. Crisp blinking red & amber navigation strobes (staggered smooth WCAG-safe aviation pulses!)
    for (const auto& st : get_strobes()) {
        V3 wp(st.pos.x, st.pos.y + curved_y(st.pos.x, st.pos.z), st.pos.z);
        float t_p = dot(wp - ro, rd);
        if (t_p > 0.0f && t_p < t_max + 0.14f) {
            float d = len((ro + rd * t_p) - wp);
            float wave = 0.5f + 0.5f * std::sin(t_s * TAU * st.freq + st.phase);
            float pulse = 0.16f + 0.84f * safe_pow(wave, 5.0f);
            float core = std::exp(-d * d * 8800.0f);
            float halo = std::exp(-d * d * 680.0f) * 0.14f;
            V3 col = st.amber ? col_strobe_amber() : col_strobe_red();
            acc += col * ((core + halo) * pulse * 0.90f);
        }
    }

    return acc;
}

inline V3 render_flyover_pixel(const V3& ro, const V3& rd, float t_s) {
    V3 sun = sun_dir();
    float t = 0.15f;
    float t_max = 26.0f;
    bool hit = false;
    int hit_mat = 0;

    // Conservative march + 5-step bisection refinement eliminates jagged stair-step bands on vertical cliffs!
    float t_prev = t;
    for (int step = 0; step < 128; ++step) {
        if (t > t_max) break;
        V3 p = ro + rd * t;
        int m = 0;
        float d = hull_sdf(p, t_s, m);
        if (d < 0.0018f + t * 0.00040f) {
            if (d < 0.0f && step > 0) {
                float lo = t_prev, hi = t;
                for (int bi = 0; bi < 5; ++bi) {
                    float mid = 0.5f * (lo + hi);
                    int bm = 0;
                    if (hull_sdf(ro + rd * mid, t_s, bm) < 0.0f) hi = mid;
                    else lo = mid;
                }
                t = hi;
            }
            hit = true;
            hit_mat = m;
            break;
        }
        t_prev = t;
        t += clampf(d * 0.42f, 0.006f + t * 0.0022f, 0.28f);
    }

    V3 col(0, 0, 0);
    float t_occ = hit ? t : 1.0e9f;

    if (hit) {
        V3 p = ro + rd * t;
        V3 pl = to_hull_local(p);
        int tmp_m;
        float eps = 0.0045f + t * 0.0005f;
        float dx = hull_sdf(p + V3(eps, 0, 0), t_s, tmp_m) - hull_sdf(p - V3(eps, 0, 0), t_s, tmp_m);
        float dy = hull_sdf(p + V3(0, eps, 0), t_s, tmp_m) - hull_sdf(p - V3(0, eps, 0), t_s, tmp_m);
        float dz = hull_sdf(p + V3(0, 0, eps), t_s, tmp_m) - hull_sdf(p - V3(0, 0, eps), t_s, tmp_m);
        V3 n = unit(V3(dx, dy, dz));

        HullPlate hp = eval_irregular_armor(pl.x, pl.z);
        float weather = fbm3(pl * 1.9f, 2, STATION_SEED + 101u);
        V3 base_col;
        float rough = 0.34f, metal = 0.78f;
        V3 emis(0, 0, 0);

        if (hit_mat == 3) {
            // Carved recessed lit hangar bay interior!
            base_col = col_hull_dark() * 0.8f;
            rough = 0.45f; metal = 0.72f;
            // Find hangar color
            bool cool = false;
            float depth_k = 0.0f;
            for (const auto& hg : get_hangars()) {
                if (pl.x > hg.x0 - 0.2f && pl.x < hg.x1 + 0.2f && absf(pl.z - hg.z_wall) < 0.7f) {
                    cool = hg.cool;
                    float bay_u = (pl.x - hg.x0) / maxf(hg.x1 - hg.x0, 0.01f);
                    float bay_v = (pl.y - hg.y_lo) / maxf(hg.y_hi - hg.y_lo, 0.01f);
                    float grid = smoothstep(0.08f, 0.24f, absf(std::fmod(bay_u * 6.0f, 1.0f) - 0.5f))
                               * smoothstep(0.18f, 0.36f, absf(std::fmod(bay_v * 3.0f, 1.0f) - 0.5f));
                    depth_k = (0.55f + 0.45f * grid) * smoothstep(0.02f, 0.25f, bay_v) * smoothstep(0.98f, 0.65f, bay_v);
                    break;
                }
            }
            emis = (cool ? col_viewport_cool() * 1.45f : col_viewport_warm() * 1.75f) * depth_k;
        } else if (hit_mat == 2) {
            base_col = lerp3(col_hull_dark(), col_hull_mid(), 0.78f) * (0.9f + 0.2f * weather);
            rough = 0.24f; metal = 0.90f;
        } else if (hit_mat == 1 || hit_mat == 4) {
            base_col = col_hull_dark() * (0.75f + 0.45f * hp.tone);
            rough = 0.48f; metal = 0.80f;
            // Subtle warm/cool maintenance strip corridors along canyon walls
            if (absf(n.z) > 0.6f && pl.y < -0.05f && pl.y > -0.38f) {
                float slot_x = std::floor(pl.x * 5.0f);
                float slot_y = std::floor(pl.y * 12.0f);
                float hs = hash2(int(slot_x), int(slot_y), STATION_SEED + 613u);
                if (hs > 0.76f) {
                    float fx = absf(pl.x * 5.0f - slot_x - 0.5f);
                    float fy = absf(pl.y * 12.0f - slot_y - 0.5f);
                    float slit = smoothstep(0.42f, 0.25f, fx) * smoothstep(0.24f, 0.08f, fy);
                    emis = (hs > 0.91f ? col_viewport_cool() : col_viewport_warm()) * (slit * 1.15f);
                }
            }
        } else {
            // Outer curved gunmetal & brushed titanium armor plating
            base_col = lerp3(col_hull_mid(), col_hull_light(), 0.65f) * (hp.tone * (0.90f + 0.18f * weather));
            rough = 0.24f + 0.28f * (1.0f - hp.seam) + 0.12f * weather;
            metal = 0.76f + 0.18f * hp.ridge_mask;
            // Clean architectural viewport corridors on vertical armor flanks
            if (absf(n.y) < 0.35f && pl.y > 0.04f && pl.y < 0.45f) {
                float row_f = pl.y * 22.0f;
                int row_i = int(std::floor(row_f));
                float row_fr = row_f - float(row_i);
                float col_f = (pl.x + pl.z) * 6.0f;
                int col_i = int(std::floor(col_f));
                float col_fr = col_f - float(col_i);
                float hv = hash2(col_i, row_i, STATION_SEED + 733u);
                if (hv > 0.73f && row_fr > 0.36f && row_fr < 0.64f && col_fr > 0.14f && col_fr < 0.86f) {
                    emis = (hv > 0.91f ? col_viewport_cool() * 0.85f : col_viewport_warm() * 1.05f);
                }
            }
        }

        // Dramatic raking solar key light + self-shadow raymarch
        float ndl = maxf(0.0f, dot(n, sun));
        float shadow = 1.0f;
        if (ndl > 0.001f) {
            V3 s_ro = p + n * 0.018f;
            float st = 0.03f;
            for (int ss = 0; ss < 24; ++ss) {
                if (st > 3.2f) break;
                int sm;
                float sd = hull_sdf(s_ro + sun * st, t_s, sm);
                if (sd < 0.004f) { shadow = 0.0f; break; }
                shadow = minf(shadow, clamp01(sd * 14.0f / maxf(st, 0.08f)));
                st += maxf(sd * 0.85f, 0.04f);
            }
        }

        V3 view_d = -rd;
        V3 half_v = unit(sun + view_d);
        float ndh = maxf(0.0f, dot(n, half_v));
        float ndv = maxf(0.001f, dot(n, view_d));
        float a2 = rough * rough * rough * rough;
        float denom = ndh * ndh * (a2 - 1.0f) + 1.0f;
        float ggx = a2 / maxf(PI * denom * denom, 1.0e-4f);
        V3 f0 = lerp3(V3(0.04f, 0.04f, 0.04f), base_col, metal);
        V3 fres = lerp3(f0, V3(1, 1, 1), safe_pow(clamp01(1.0f - ndv), 5.0f));
        V3 sun_lit = sun_radiance() * (ndl * shadow * 1.05f);

        V3 diff = base_col * (1.0f - metal * 0.55f) * sun_lit;
        V3 spec = fres * (sun_lit * clampf(ggx * 0.34f, 0.0f, 2.2f));
        // Sculpted cool starlight bounce + slight ambient canyon fill
        float ao = clampf(0.45f + 0.55f * smoothstep(-0.46f, 0.16f, pl.y), 0.35f, 1.0f);
        V3 fill = base_col * (space_fill() * (1.35f + 0.85f * ndv) * ao);
        // Subtle grazing rim off left cool starlight
        float rim = safe_pow(clamp01(1.0f - ndv), 3.6f) * (0.25f + 0.75f * maxf(0.0f, dot(n, fill_dir())));
        V3 rim_col = V3(0.14f, 0.19f, 0.28f) * (rim * 0.22f);

        col = diff + spec + fill + rim_col + emis;

        // Atmospheric distance aerial perspective into deep blue-black space haze near far horizon
        float haze = smoothstep(7.0f, 23.0f, t);
        col = lerp3(col, V3(0.012f, 0.018f, 0.030f), haze * 0.52f);
    } else {
        col = starfield(rd, false);
    }

    // Patrolling fighter pairs + cyan ion trails
    bool hit_f = false;
    float t_f = t_occ;
    V3 f_col(0, 0, 0), trail_add(0, 0, 0);
    eval_fighters_and_trails(ro, rd, t_s, t_occ, hit_f, t_f, f_col, trail_add);
    if (hit_f) {
        col = f_col;
        t_occ = t_f;
    }
    col += trail_add;

    // Volumetric hangar spotlights, trench haze, blinking red/amber navigation strobes
    col += eval_living_volumetrics(ro, rd, t_occ, t_s);
    return col;
}

} // namespace hull

} // namespace pi
