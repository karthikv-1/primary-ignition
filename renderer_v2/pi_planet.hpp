#pragma once
// Primary Ignition v2 — Wave 1.5 Sunlit Terrestrial Planet Shader + Rayleigh Atmosphere,
// extended with physically swelling & separating 3D Voronoi tectonic plates for obliteration
// and clean atmosphere extinction (ZERO lingering blue planet horizon after rupture).

#include "pi_core.hpp"

namespace pi {

static constexpr float PLANET_RADIUS = 1.0f;
static constexpr float ATMO_RADIUS = 1.078f;

struct TerrainSample { float elev, ridge; };

inline TerrainSample planet_terrain(const V3& p) {
    V3 warp(
        fbm3(p * 2.2f, 3, PLANET_SEED + 11u) - 0.5f,
        fbm3(p * 2.2f, 3, PLANET_SEED + 29u) - 0.5f,
        fbm3(p * 2.2f, 3, PLANET_SEED + 47u) - 0.5f
    );
    V3 q = p + warp * 0.32f;
    float cont = fbm3(q * 2.15f, 5, PLANET_SEED);
    float detail = fbm3(q * 9.5f, 3, PLANET_SEED + 131u);
    float ridge = fbm3_ridge(q * 5.2f, 4, PLANET_SEED + 211u);
    return {(cont + 0.14f * detail + 0.16f * ridge) - 0.57f, ridge};
}

inline float planet_clouds(const V3& p, float t_s) {
    float drift = t_s * 0.0045f;
    float cd = std::cos(drift), sd = std::sin(drift);
    V3 pr(p.x * cd + p.z * sd, p.y, -p.x * sd + p.z * cd);

    float curl_angle = 1.65f * (fbm3(pr * 3.1f, 3, PLANET_SEED + 401u) - 0.5f);
    float cc = std::cos(curl_angle), sc = std::sin(curl_angle);
    float lat = pr.y;
    V3 swirl(
        (pr.x * cc - pr.z * sc) * 1.15f,
        lat * 1.55f + 0.18f * std::sin(pr.x * 4.5f + lat * 3.0f),
        (pr.x * sc + pr.z * cc) * 1.15f
    );

    float deck_low = fbm3(swirl * 2.85f, 5, PLANET_SEED + 503u);
    float deck_high = fbm3(swirl * 6.4f + V3(4.1f, -2.3f, 1.7f), 3, PLANET_SEED + 617u);
    float raw = deck_low * 0.72f + deck_high * 0.28f;
    return smoothstep(0.54f, 0.77f, raw);
}

// Evaluate grounded cloud-deck shockwave, emerald entry scatter, and magma fractures on intact planet surface.
inline V3 eval_crust_fracture_clouds(
    const V3& n_surf,
    const V3& impact_dir,
    float cloud_density,
    float beam_power,
    float fracture_progress,
    float t_s
) {
    float ang_d = maxf(0.0f, 1.0f - dot(n_surf, impact_dir));
    float dist = std::sqrt(ang_d * 2.0f);
    V3 out(0, 0, 0);

    float warp_n = fbm3(n_surf * 9.5f, 3, FX_SEED + 41u);
    float fine_n = fbm3_ridge(n_surf * 22.0f, 3, FX_SEED + 113u);
    float w_dist = dist + (warp_n - 0.5f) * 0.085f + (fine_n - 0.5f) * 0.036f;

    if (beam_power > 0.001f) {
        // Blazing white-green plasma epicenter (tight & crisp)
        float crater_hot = std::exp(-w_dist * w_dist * 175.0f) * 3.8f;
        float ground_em = std::exp(-w_dist * 22.0f) * 0.55f;
        out += col_beam_core() * (crater_hot * 0.36f * beam_power);
        out += col_beam_emerald() * (ground_em * beam_power);

        // Underlit clouds glowing emerald near zero -> fiery amber-orange outward
        float cloud_scatter = std::exp(-w_dist * 7.5f) * (0.20f + 0.72f * cloud_density);
        float em_to_fire = smoothstep(0.04f, 0.24f, w_dist);
        V3 under_col = lerp3(V3(1.6f, 4.4f, 1.8f), V3(4.2f, 1.05f, 0.15f), em_to_fire);
        out += under_col * (cloud_scatter * beam_power * 0.55f);

        // Violent expanding fiery shock-ring tearing across cloud deck
        float ring_r = 0.14f + 0.90f * smoothstep(0.0f, 2.35f, t_s);
        float dr = w_dist - ring_r;
        float blast_band = std::exp(-(dr * dr) / (0.00055f + 0.0011f * fracture_progress));
        float break_mask = smoothstep(0.28f, 0.76f, warp_n * 0.55f + fine_n * 0.62f);
        V3 shock_fire = lerp3(col_magma_mid(), col_magma_hot(), blast_band * 0.72f);
        out += shock_fire * (blast_band * break_mask * 1.45f * beam_power);
        if (dr < 0.0f && dr > -0.18f) {
            float trail = std::exp(-(-dr) * 18.0f) * 0.28f * break_mask;
            out += col_magma_mid() * (trail * beam_power);
        }
    }

    if (fracture_progress > 0.001f) {
        float reach = fracture_progress * 1.55f;
        float wave_mask = smoothstep(reach + 0.08f, reach - 0.06f, w_dist);
        VoronoiRes vor = voronoi3(n_surf * 3.15f + V3(warp_n * 0.18f, fine_n * 0.12f, -warp_n * 0.15f), FX_SEED + 503u);
        float vor_edge = vor.f2 - vor.f1;
        // Razor-thin molten rift lines so continents & blue oceans remain clearly visible between cracks!
        float plate_crack = smoothstep(0.055f + 0.035f * fracture_progress, 0.010f, vor_edge) * wave_mask;
        float plate_core = smoothstep(0.022f + 0.018f * fracture_progress, 0.003f, vor_edge) * wave_mask;

        float r1 = fbm3_ridge(n_surf * 8.2f, 4, FX_SEED + 17u);
        float r2 = fbm3_ridge(n_surf * 21.0f, 3, FX_SEED + 91u);
        float radial_boost = 0.10f * smoothstep(0.55f, 0.0f, dist);
        float crack_val = r1 * 0.68f + r2 * 0.32f + radial_boost;
        float fissure = maxf(plate_crack, smoothstep(0.81f, 0.91f, crack_val) * wave_mask);
        float hot_core = maxf(plate_core, smoothstep(0.91f, 0.97f, crack_val) * wave_mask);
        float crater_lava = std::exp(-w_dist * w_dist / maxf(0.012f * fracture_progress, 0.002f));

        float cloud_atten = 1.0f - 0.25f * cloud_density * smoothstep(0.16f, 0.58f, dist);
        V3 mag = col_magma_cool() * (fissure * 0.65f)
               + col_magma_mid() * (fissure * 0.85f)
               + col_magma_hot() * (hot_core * 0.72f + crater_lava * 0.85f);
        out += mag * (cloud_atten * (0.65f + 0.55f * fracture_progress));
    }
    return out;
}

inline V3 planet_atmosphere(
    const V3& ro,
    const V3& rd,
    const V3& center,
    float radius,
    bool hit_surface,
    float t_surface,
    const V3& beam_hit_dir,
    float beam_power,
    float atmo_fade = 1.0f,
    float heat_tint = 0.0f
) {
    if (atmo_fade <= 0.001f) return V3(0, 0, 0);
    float atmo_r = radius * ATMO_RADIUS;
    float at0 = 0.0f, at1 = 0.0f;
    if (!ray_sphere(ro, rd, center, atmo_r, at0, at1)) return V3(0, 0, 0);

    float t0 = maxf(0.0f, at0);
    float t1 = hit_surface ? minf(at1, t_surface) : at1;
    if (t1 <= t0) return V3(0, 0, 0);

    V3 sun = sun_dir();
    float seg = t1 - t0;
    const int steps = 12;
    float dt = seg / float(steps);
    float h_scale = (atmo_r - radius) * 0.28f;

    V3 scatter(0, 0, 0);
    float opt_depth = 0.0f;
    for (int i = 0; i < steps; ++i) {
        float tm = t0 + (float(i) + 0.5f) * dt;
        V3 p = ro + rd * tm;
        V3 rel = p - center;
        float r = len(rel);
        float alt = maxf(0.0f, r - radius);
        float dens = std::exp(-alt / h_scale);
        opt_depth += dens * dt / radius;

        V3 n_p = rel * (1.0f / maxf(r, 1.0e-4f));
        float s_dot = dot(n_p, sun);
        float day = smoothstep(-0.14f, 0.24f, s_dot);
        float twilight = std::exp(-((s_dot + 0.03f) * (s_dot + 0.03f)) / 0.015f);

        V3 rayleigh_col = lerp3(col_rayleigh(), V3(0.95f, 0.42f, 0.20f), twilight * 0.28f);
        // Shift burning atmosphere toward smoky orange during crust blowout
        rayleigh_col = lerp3(rayleigh_col, V3(1.65f, 0.48f, 0.12f), heat_tint * 0.85f);
        float trans = std::exp(-opt_depth * 1.65f);
        float outer_env = smoothstep(atmo_r, radius + (atmo_r - radius) * 0.15f, r);
        float lit_term = maxf(day, heat_tint * 0.65f);
        scatter += rayleigh_col * (dens * outer_env * dt / radius * lit_term * trans * 8.2f);

        if (beam_power > 0.001f) {
            float b_dot = dot(n_p, beam_hit_dir);
            float ion = std::exp(-((1.0f - b_dot) * 140.0f)) * beam_power;
            scatter += col_beam_emerald() * (dens * outer_env * dt / radius * ion * 8.0f);
        }
    }

    if (!hit_surface) {
        float tm_mid = 0.5f * (t0 + t1);
        V3 rel_m = (ro + rd * tm_mid) - center;
        float r_m = len(rel_m);
        V3 nm = rel_m * (1.0f / maxf(r_m, 1.0e-4f));
        float lim = smoothstep(atmo_r, radius, r_m);
        float sun_lim = smoothstep(-0.18f, 0.30f, dot(nm, sun));
        V3 limb_col = lerp3(col_rayleigh(), V3(1.8f, 0.55f, 0.14f), heat_tint * 0.9f);
        scatter += limb_col * (lim * lim * lim * maxf(sun_lim, heat_tint * 0.5f) * 0.85f);
    }

    return scatter * atmo_fade;
}

struct PlanetHit {
    bool hit = false;
    float t = 1.0e9f;
    V3 rgb;
    float alpha = 0.0f; // 1 for solid surface, <1 during shredding gaps
};

// Standard intact Wave 1.5 terrestrial planet trace (used in Proof 02 beam chase and early Proof 03).
inline PlanetHit trace_planet(
    const V3& ro,
    const V3& rd,
    const V3& center,
    float radius,
    float t_s,
    const V3& impact_dir,
    float beam_power,
    float fracture_progress,
    float atmo_fade = 1.0f,
    float heat_tint = 0.0f
) {
    PlanetHit res;
    float t0 = 0.0f, t1 = 0.0f;
    bool hit = ray_sphere(ro, rd, center, radius, t0, t1);
    float t_hit = (hit && t0 > 0.0f) ? t0 : 1.0e9f;
    bool valid_hit = hit && t0 > 0.0f;

    V3 surf_col(0, 0, 0);
    if (valid_hit) {
        V3 p_w = ro + rd * t_hit;
        V3 n_geom = unit(p_w - center);
        V3 sun = sun_dir();
        V3 view_d = -rd;
        float ndl_geom = dot(n_geom, sun);
        float ndv = maxf(0.001f, dot(n_geom, view_d));

        TerrainSample ts = planet_terrain(n_geom);
        const float eps = 0.0045f;
        float ex = planet_terrain(unit(n_geom + V3(eps, 0, 0))).elev;
        float ey = planet_terrain(unit(n_geom + V3(0, eps, 0))).elev;
        float ez = planet_terrain(unit(n_geom + V3(0, 0, eps))).elev;
        V3 tgrad((ex - ts.elev) / eps, (ey - ts.elev) / eps, (ez - ts.elev) / eps);
        V3 n_land = unit(n_geom - tgrad * 0.42f);

        float abs_lat = absf(n_geom.y);
        float ice_mask = smoothstep(0.76f, 0.89f, abs_lat + 0.08f * (fbm3(n_geom * 5.0f, 2, PLANET_SEED + 77u) - 0.5f));

        bool is_land = ts.elev > 0.0f;
        V3 albedo(0, 0, 0);
        float rough = 0.85f;
        V3 n_shade = n_geom;

        if (!is_land) {
            float shelf = smoothstep(-0.07f, -0.001f, ts.elev);
            albedo = lerp3(col_ocean_deep(), col_ocean_shelf(), shelf * 0.82f);
            float rip = vnoise3(n_geom * 48.0f, PLANET_SEED + 907u) - 0.5f;
            n_shade = unit(n_geom + V3(rip, rip * 0.5f, -rip) * 0.015f);
            rough = 0.14f;
        } else {
            float h01 = clamp01(ts.elev * 3.8f);
            float arid_lat = std::exp(-((abs_lat - 0.34f) * (abs_lat - 0.34f)) / 0.045f);
            float arid_m = clamp01(arid_lat * (0.55f + 0.8f * fbm3(n_geom * 4.2f, 2, PLANET_SEED + 313u)));
            V3 veg = lerp3(col_land_low(), col_land_arid(), arid_m * 0.78f);
            float rock_m = smoothstep(0.32f, 0.68f, h01 + ts.ridge * 0.25f);
            float snow_m = smoothstep(0.72f, 0.90f, h01 + ts.ridge * 0.18f);
            albedo = lerp3(veg, col_land_rock(), rock_m);
            albedo = lerp3(albedo, col_ice(), snow_m * 0.85f);
            n_shade = n_land;
            rough = 0.82f - 0.15f * snow_m;
        }
        albedo = lerp3(albedo, col_ice(), ice_mask * 0.92f);

        // Clouds + soft projected shadows
        V3 cloud_pos = unit(n_geom - rd * 0.004f);
        float cloud_d = planet_clouds(cloud_pos, t_s);
        V3 shadow_pos = unit(n_geom + sun * 0.016f);
        float cloud_sh = 1.0f - 0.58f * planet_clouds(shadow_pos, t_s);

        float ndl_term = smoothstep(-0.04f, 0.12f, ndl_geom);
        float ndl_surf = maxf(0.0f, dot(n_shade, sun)) * ndl_term * cloud_sh;
        V3 lit = albedo * (sun_radiance() * ndl_surf);

        if (!is_land && ice_mask < 0.5f) {
            V3 half_v = unit(sun + view_d);
            float ndh = maxf(0.0f, dot(n_shade, half_v));
            float a2 = rough * rough * rough * rough;
            float denom = ndh * ndh * (a2 - 1.0f) + 1.0f;
            float spec_d = a2 / maxf(PI * denom * denom, 1.0e-4f);
            float fres = 0.025f + 0.975f * safe_pow(clamp01(1.0f - ndv), 5.0f);
            float glint = clampf(spec_d * fres * 0.65f, 0.0f, 4.5f) * (1.0f - cloud_d * 0.85f) * ndl_term * cloud_sh;
            lit += sun_radiance() * glint;
        }

        lit += albedo * (space_fill() * (0.14f + 0.10f * ndv));

        float cloud_ndl = maxf(0.0f, ndl_geom) * smoothstep(-0.04f, 0.12f, ndl_geom);
        V3 cloud_lit = col_cloud() * (sun_radiance() * (cloud_ndl * 0.88f)) + space_fill() * 0.18f;
        float tw_edge = std::exp(-((ndl_geom - 0.03f) * (ndl_geom - 0.03f)) / 0.0035f);
        V3 cloud_tw = cloud_lit + V3(0.42f, 0.17f, 0.07f) * (tw_edge * 0.42f);
        surf_col = lerp3(lit, cloud_tw, cloud_d * 0.84f);

        float haze = safe_pow(clamp01(1.0f - ndv), 3.4f) * smoothstep(-0.08f, 0.25f, ndl_geom);
        surf_col = lerp3(surf_col, col_rayleigh() * 0.45f, haze * 0.30f * atmo_fade);

        if (beam_power > 0.001f || fracture_progress > 0.001f) {
            surf_col += eval_crust_fracture_clouds(n_geom, impact_dir, cloud_d, beam_power, fracture_progress, t_s);
        }
        res.hit = true;
        res.t = t_hit;
        res.alpha = 1.0f;
    }

    V3 atmo = planet_atmosphere(ro, rd, center, radius, valid_hit, t_hit, impact_dir, beam_power, atmo_fade, heat_tint);
    res.rgb = surf_col + atmo;
    return res;
}

// ---------------------------------------------------------------------------
// 3D Swelling & Fracturing Tectonic Crust Shell (Proof 03: true 3D separation!)
// Each Voronoi plate expands radially at a slightly different speed & tilts open
// revealing the blazing incandescent molten core beneath!
// ---------------------------------------------------------------------------
inline PlanetHit trace_shattering_planet(
    const V3& ro,
    const V3& rd,
    const V3& center,
    float base_radius,
    float t_s,
    const V3& impact_dir,
    float beam_power,
    float swell,        // 0..1+: crust expansion & plate uplift
    float separation,   // 0..1: crack gap opening width revealing molten interior
    float vanish,       // 0..1: crust dissolves into flying debris (1.0 = ZERO planet left!)
    float atmo_fade
) {
    PlanetHit res;
    if (vanish >= 0.999f) return res;

    float max_r = base_radius * (1.0f + swell * 0.48f + 0.05f);
    float bt0 = 0.0f, bt1 = 0.0f;
    if (!ray_sphere(ro, rd, center, max_r, bt0, bt1)) return res;

    float t_start = maxf(0.0f, bt0);
    float t_end = bt1;

    // March inward from outer swollen shell to find solid Voronoi tectonic crust plates.
    // Inside cracks between plates, rays pass straight into the blazing molten mantle!
    const int steps = 88;
    float dt = (t_end - t_start) / float(steps);
    bool hit_plate = false;
    float t_plate = 1.0e9f;
    V3 plate_n(0, 1, 0);
    float plate_edge = 1.0f;
    float plate_hash = 0.5f;

    float warp_scale = 0.14f;
    for (int i = 0; i < steps; ++i) {
        float tm = t_start + (float(i) + 0.5f) * dt;
        V3 rel = (ro + rd * tm) - center;
        float r = len(rel);
        V3 n = rel * (1.0f / maxf(r, 1.0e-5f));

        // Slight domain warp so plate edges are jagged continental rifts, not geometric honeycombs
        float w = fbm3(n * 4.5f, 2, FX_SEED + 31u) - 0.5f;
        float wf = fbm3_ridge(n * 11.0f, 2, FX_SEED + 97u) - 0.5f;
        V3 nw = unit(n + V3(w * warp_scale, wf * 0.06f, -w * warp_scale));
        VoronoiRes vor = voronoi3(nw * 2.85f, FX_SEED + 503u);
        float edge = vor.f2 - vor.f1;

        // Impact hemisphere swells & cracks open FIRST!
        float imp_k = smoothstep(-0.35f, 0.92f, dot(n, impact_dir));
        float local_swell = swell * (0.35f + 0.95f * imp_k) * (0.65f + 0.75f * vor.cell_hash);
        float r_outer = base_radius * (1.0f + local_swell * 0.36f);
        float r_inner = r_outer - base_radius * (0.14f * (1.0f - 0.45f * vanish));

        // Crack width widens explosively near impact & as separation increases
        float gap_w = separation * (0.06f + 0.24f * imp_k) + vanish * 0.52f * (0.55f + 0.9f * vor.cell_hash);
        bool in_plate = (edge > gap_w) && (r <= r_outer) && (r >= r_inner);

        // Shrink away impact ground-zero crater first
        float imp_dist = std::sqrt(maxf(0.0f, 1.0f - dot(n, impact_dir)) * 2.0f);
        if (imp_dist < separation * 0.45f + vanish * 0.65f) in_plate = false;

        if (in_plate && vanish < 0.96f) {
            hit_plate = true;
            t_plate = tm;
            plate_n = n;
            plate_edge = edge - gap_w;
            plate_hash = vor.cell_hash;
            break;
        }
    }

    // Blazing exposed molten mantle inner sphere (shrinks & explodes into volumetric core as vanish -> 1)
    float core_r = base_radius * (0.94f + swell * 0.24f) * (1.0f - smoothstep(0.55f, 1.0f, vanish));
    float ct0 = 0.0f, ct1 = 0.0f;
    bool hit_core = (core_r > 0.02f) && (separation > 0.01f || swell > 0.01f) && ray_sphere(ro, rd, center, core_r, ct0, ct1) && ct0 > 0.0f;

    V3 col(0, 0, 0);
    bool valid_hit = false;
    float t_hit = 1.0e9f;

    if (hit_plate) {
        valid_hit = true;
        t_hit = t_plate;
        V3 n_geom = plate_n;
        V3 sun = sun_dir();
        V3 view_d = -rd;
        float ndl_geom = dot(n_geom, sun);
        float ndv = maxf(0.001f, dot(n_geom, view_d));

        V3 tilt(plate_hash - 0.5f, (hash_f32(uint32_t(plate_hash * 999.0f)) - 0.5f), 0.2f * (0.5f - plate_hash));
        V3 n_plate = unit(n_geom + tilt * (swell * 0.45f));

        TerrainSample ts = planet_terrain(n_geom);
        bool is_land = ts.elev > 0.0f;
        float abs_lat = absf(n_geom.y);
        float ice_mask = smoothstep(0.76f, 0.89f, abs_lat);
        V3 albedo;
        if (!is_land) {
            float shelf = smoothstep(-0.07f, -0.001f, ts.elev);
            albedo = lerp3(col_ocean_deep(), col_ocean_shelf(), shelf * 0.82f);
        } else {
            float h01 = clamp01(ts.elev * 3.8f);
            float arid_lat = std::exp(-((abs_lat - 0.34f) * (abs_lat - 0.34f)) / 0.045f);
            V3 veg = lerp3(col_land_low(), col_land_arid(), arid_lat * 0.65f);
            albedo = lerp3(veg, col_land_rock(), smoothstep(0.32f, 0.68f, h01 + ts.ridge * 0.25f));
        }
        albedo = lerp3(albedo, col_ice(), ice_mask * 0.90f);
        // Darken & char crust strongly as cataclysm intensifies so slabs read DARK against glowing magma!
        albedo = lerp3(albedo, V3(0.024f, 0.020f, 0.018f), clamp01(separation * 0.85f + vanish * 0.72f));

        float cloud_d = planet_clouds(n_geom, t_s) * (1.0f - smoothstep(0.18f, 0.75f, separation));
        float ndl_term = smoothstep(-0.06f, 0.14f, dot(n_plate, sun));
        V3 lit = albedo * (sun_radiance() * (maxf(0.0f, dot(n_plate, sun)) * ndl_term));
        lit += albedo * (space_fill() * (0.14f + 0.10f * ndv));
        V3 cloud_lit = col_cloud() * (sun_radiance() * (maxf(0.0f, ndl_geom) * 0.85f));
        col = lerp3(lit, cloud_lit, cloud_d * 0.78f);

        col += eval_crust_fracture_clouds(n_geom, impact_dir, cloud_d, beam_power, clamp01(swell * 0.75f + separation * 0.45f), t_s);

        // Crisp orange-white molten bevel strictly along the torn edge of each separated 3D plate
        float rim_hot = std::exp(-plate_edge * 38.0f);
        float rim_mid = std::exp(-plate_edge * 14.0f);
        col += col_magma_hot() * (rim_hot * (0.20f + 0.32f * separation));
        col += col_magma_mid() * (rim_mid * (0.20f + 0.36f * separation));

        res.hit = true;
        res.t = t_hit;
        res.alpha = 1.0f - vanish * 0.35f;
    } else if (hit_core) {
        valid_hit = true;
        t_hit = ct0;
        V3 p_c = ro + rd * ct0;
        V3 n_c = unit(p_c - center);
        float boil = fbm3(n_c * 6.5f + V3(t_s * 0.85f, -t_s * 0.62f, t_s * 0.41f), 4, FX_SEED + 733u);
        float ridge = fbm3_ridge(n_c * 11.0f - V3(t_s * 0.45f, t_s * 0.35f, 0.0f), 3, FX_SEED + 919u);
        float temp = clamp01(0.25f + 0.55f * boil + 0.35f * ridge);
        col = lerp3(V3(0.65f, 0.08f, 0.01f), col_magma_mid() * 1.15f, smoothstep(0.15f, 0.65f, temp));
        col = lerp3(col, col_magma_hot() * 0.95f, smoothstep(0.65f, 1.0f, temp));
        res.hit = true;
        res.t = t_hit;
        res.alpha = 1.0f;
    }

    // Wrap fading heated Rayleigh atmosphere (vanishes completely before obliteration ends!)
    if (atmo_fade > 0.001f) {
        float heat = clamp01(swell * 0.85f + separation * 0.9f);
        col += planet_atmosphere(ro, rd, center, base_radius * (1.0f + swell * 0.14f), valid_hit, t_hit, impact_dir, beam_power, atmo_fade, heat);
    }
    res.rgb = col;
    return res;
}

} // namespace pi
