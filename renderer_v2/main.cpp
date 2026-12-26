// Primary Ignition v2 — Stage 1 Proof Clip Renderer (C++20 + OpenMP)
// Renders:
//   --proof 1 : Living, operational low-altitude hull flyover (5.0s, 120f)
//   --proof 2 : Dish charge (jagged 8-rib arcs + focal prism + vacuum cutout) -> high-speed beam chase (5.0s, 120f)
//   --proof 3 : Planet obliteration (3D swelling/separating tectonic plates -> volumetric core rupture -> planar ring -> pure black debris aftermath, ZERO blue horizon) (5.0s, 120f)

#include "pi_core.hpp"
#include "pi_planet.hpp"
#include "pi_station.hpp"
#include "pi_fx.hpp"

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace pi;

// ---------------------------------------------------------------------------
// PROOF 01: Living Operational Station Hull Flyover (f0..f119, 0.0..5.0s)
// ---------------------------------------------------------------------------
static void render_proof1_frame(int local_f, int w, int h, std::vector<float>& hdr, float& extra_ev, V3& ana_tint) {
    float t_s = float(local_f) / float(FPS);
    float u = float(local_f) / 119.0f;

    // Continuous sweeping low-altitude L->R forward glide across the curved hull & canyon
    V3 eye(lerpf(-0.95f, 3.65f, u),
           0.98f - 0.16f * u + 0.03f * std::sin(t_s * 0.7f),
           -0.15f + 0.35f * u);
    V3 target(eye.x + 2.45f,
              0.12f - 0.06f * u,
              3.55f + 0.25f * u);
    // Gentle curved station roll banking into the flyover
    V3 up_w = unit(V3(-0.045f + 0.035f * u, 1.0f, 0.0f));
    Camera cam = Camera::look_at(eye, target, up_w, 40.0f);

    extra_ev = 0.28f; // crisp readable titanium armor shadows & glowing hangars
    ana_tint = V3(1.15f, 0.85f, 0.65f); // warm sodium anamorphic glint on bright bay lights

    #pragma omp parallel for schedule(dynamic, 4)
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            V3 rd = cam.ray(float(x), float(y), float(w), float(h));
            V3 col = hull::render_flyover_pixel(cam.eye, rd, t_s);
            size_t idx = (size_t(y) * size_t(w) + size_t(x)) * 3u;
            hdr[idx + 0] = col.x;
            hdr[idx + 1] = col.y;
            hdr[idx + 2] = col.z;
        }
    }
}

// ---------------------------------------------------------------------------
// PROOF 02: Dish Charge & High-Speed Beam Chase (f0..f119, 0.0..5.0s)
//   0.0 - 2.0s (f0..f47): Oblique concave dish charge, jagged 8-rib plasma arcs,
//                         unstable focal prism knot, vacuum cutout at 1.65-2.00s.
//   2.0 - 5.0s (f48..f119): High-speed tracking shot flying WITH the composite
//                           superlaser lance straight toward the growing sunlit planet!
// ---------------------------------------------------------------------------
static void render_proof2_frame(int local_f, int w, int h, std::vector<float>& hdr, float& extra_ev, V3& ana_tint) {
    float t_s = float(local_f) / float(FPS);
    ana_tint = V3(0.42f, 1.18f, 1.38f); // cyan-emerald coated anamorphic streaks
    extra_ev = 0.0f;

    if (local_f < 48) {
        // ---- PART A: Dish Charge + Jagged 8-Rib Plasma Arcs + Focal Prism ----
        float u = float(local_f) / 47.0f;
        V3 ax = dish_axis();
        V3 du, dv, dn;
        dish_frame(ax, du, dv, dn);
        V3 focus = dish_focus_point(V3(0, 0, 0), 1.0f, ax);

        // Tight oblique angle showcasing the deep stepped bowl, 8 emitter towers & focal prism
        float yaw = lerpf(-0.92f, -0.78f, u);
        float pitch = lerpf(0.28f, 0.22f, u);
        float dist = lerpf(2.08f, 1.72f, u);
        V3 eye = du * (std::sin(yaw) * std::cos(pitch) * dist)
               + dv * (std::sin(pitch) * dist)
               + dn * (std::cos(yaw) * std::cos(pitch) * dist + 0.58f);
        V3 target = dn * 0.96f + du * (-0.04f) + dv * 0.04f;
        Camera cam = Camera::look_at(eye, target, V3(0, 1, 0), 38.0f);

        // Violent multi-stage charge ramp -> tight pinch at 1.65-1.96s (vacuum cutout anticipation!)
        float in_cutout = smoothstep(1.60f, 1.72f, t_s);
        float charge_ramp = smoothstep(0.0f, 1.55f, t_s);
        float rib_surge = smoothstep(0.0f, 0.45f, t_s) * (0.65f + 0.55f * charge_ramp) * (1.0f - 0.65f * in_cutout);
        float trib_power = smoothstep(0.18f, 1.25f, t_s) * (1.0f - 0.72f * in_cutout);
        float emitter_charge = (0.15f + 0.95f * charge_ramp) * (1.0f - 0.45f * in_cutout);
        float knot_power = smoothstep(0.32f, 1.45f, t_s) * (1.0f + 0.45f * in_cutout); // pinches blazing white-green!

        // Gentle tension shudder during peak charge
        if (t_s > 0.7f && t_s < 1.65f) {
            float sh = smoothstep(0.7f, 1.5f, t_s) * 0.011f;
            cam.eye += cam.right * (std::sin(t_s * 52.0f) * sh) + cam.up * (std::cos(t_s * 61.0f) * sh);
        }

        // Precompute focal knot flare target
        #pragma omp parallel for schedule(dynamic, 4)
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                V3 rd = cam.ray(float(x), float(y), float(w), float(h));
                StationHit sh = trace_station(cam.eye, rd, V3(0, 0, 0), 1.0f, ax, emitter_charge, t_s, V3(0, 1, 0), V3(0, 0, 0), rib_surge);
                V3 col = sh.hit ? sh.rgb : starfield(rd, false);
                float t_occ = sh.hit ? sh.t : 1.0e9f;

                // Jagged animated plasma arcs leaping along ALL 8 concave dish ribs -> emitter towers!
                if (rib_surge > 0.01f) {
                    for (int i = 0; i < 8; ++i) {
                        V3 r_in = emitter_rib_point(V3(0, 0, 0), 1.0f, ax, i, 0.14f);
                        V3 r_out = emitter_rib_point(V3(0, 0, 0), 1.0f, ax, i, 1.0f);
                        col += eval_jagged_arc(cam.eye, rd, r_in, r_out, 0.0085f, rib_surge * 1.15f, 0.024f, t_s, FX_SEED + uint32_t(i) * 97u, t_occ);
                    }
                }

                // 8 violent tributary lightning-beams converging from emitter towers -> unstable focal prism!
                if (trib_power > 0.01f) {
                    for (int i = 0; i < 8; ++i) {
                        V3 em = emitter_pos(V3(0, 0, 0), 1.0f, ax, i);
                        // Core straight razor-beam + jagged animated arcing tendril wrapping each tributary!
                        col += eval_turbulent_beam(cam.eye, rd, em, focus, 0.0075f, trib_power * 0.95f, t_s + float(i) * 0.13f, t_occ, false);
                        col += eval_jagged_arc(cam.eye, rd, em, focus, 0.0060f, trib_power * 1.15f, 0.038f, t_s * 1.15f, FX_SEED + 2001u + uint32_t(i) * 131u, t_occ);
                    }
                }

                // Unstable crackling white-green focal prism knot + oscillating flare!
                if (knot_power > 0.01f) {
                    float tp = dot(focus - cam.eye, rd);
                    if (tp > 0.0f && tp < t_occ) {
                        float knot_scale = lerpf(0.038f, 0.019f, in_cutout); // pinches tight right before boom!
                        float df = len((cam.eye + rd * tp) - focus) / knot_scale;
                        if (df < 7.0f) {
                            float wob = 0.88f + 0.16f * std::sin(t_s * 42.0f) + 0.10f * std::sin(t_s * 71.0f);
                            float core = std::exp(-df * df * 2.6f) * wob;
                            float em = std::exp(-df * 1.25f) * 0.55f * (1.0f - 0.35f * in_cutout);
                            col += col_beam_core() * (core * 2.25f * knot_power) + col_beam_emerald() * (em * knot_power);
                        }
                        col += point_anamorphic_streak(cam.eye, rd, focus, cam.right, 0.042f, V3(0.45f, 2.75f, 1.55f), knot_power * (0.95f + 0.65f * in_cutout), t_occ);
                    }
                }

                // Subtle pre-ignition flash bloom on final frame of cutout (f47) — smooth WCAG-safe ramp into Part B
                if (local_f >= 46) {
                    float fk = (local_f == 46) ? 0.25f : 0.95f;
                    col += V3(0.45f, 1.15f, 0.62f) * fk;
                }

                size_t idx = (size_t(y) * size_t(w) + size_t(x)) * 3u;
                hdr[idx + 0] = col.x;
                hdr[idx + 1] = col.y;
                hdr[idx + 2] = col.z;
            }
        }
    } else {
        // ---- PART B: High-Speed Camera Tracking WITH the Composite Superlaser Lance ----
        float t_b = float(local_f - 48) / float(FPS); // 0.0 -> 3.0s
        float u = float(local_f - 48) / 71.0f;

        // Beam tears straight along +Z from station (far behind) to planet ahead!
        V3 planet_c(0.18f, -0.06f, 11.5f);
        float planet_r = 1.65f;
        V3 beam_start(0.0f, 0.0f, -20.0f);
        float beam_head_z = lerpf(1.2f, 9.95f, smoothstep(0.0f, 0.72f, u));
        // Once beam hits cloud deck (~u=0.72), it holds & drills furiously into the sunlit hemisphere!
        V3 beam_end(lerpf(0.02f, 0.14f, clamp01(beam_head_z / 10.0f)),
                    lerpf(0.0f, -0.04f, clamp01(beam_head_z / 10.0f)),
                    minf(beam_head_z, planet_c.z - planet_r * 0.94f));
        V3 imp_dir = unit(beam_end - planet_c);

        // Camera rides slightly left & above the screaming beam, showcasing helical plasma sheath tearing toward planet!
        float cam_z = lerpf(-1.8f, 6.2f, u * 0.90f + 0.10f * u * u);
        float vib = 0.014f * (0.75f + 0.45f * std::sin(t_b * 33.0f));
        V3 eye(-1.18f + 0.24f * u + std::sin(t_b * 41.0f) * vib,
               0.52f - 0.10f * u + std::cos(t_b * 37.0f) * vib,
               cam_z);
        V3 target(0.16f, -0.05f, maxf(cam_z + 4.5f, beam_end.z));
        V3 up_w = unit(V3(0.06f * std::sin(t_b * 1.1f), 1.0f, 0.0f));
        Camera cam = Camera::look_at(eye, target, up_w, lerpf(44.0f, 38.0f, u));

        // Single brief ignition onset flash decaying smoothly (f48..f54, WCAG 2.3.1 safe)
        float flash_k = std::exp(-t_b * 7.2f);
        extra_ev = flash_k * 0.65f;
        float impact_power = smoothstep(0.66f, 0.84f, u);
        float frac_p = smoothstep(0.78f, 1.0f, u) * 0.18f;

        #pragma omp parallel for schedule(dynamic, 4)
        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                V3 rd = cam.ray(float(x), float(y), float(w), float(h));
                PlanetHit ph = trace_planet(cam.eye, rd, planet_c, planet_r, t_s, imp_dir, impact_power * 1.05f, frac_p, 1.0f, impact_power * 0.12f);
                V3 col = ph.hit ? ph.rgb : (starfield(rd, false) + ph.rgb);
                float t_occ = ph.hit ? ph.t : 1.0e9f;

                col += eval_speed_warp_stars(cam.eye, rd, cam, t_b, 0.88f + 0.30f * (1.0f - impact_power));

                // Colossal composite superlaser lance (slimmer crisp core + helical emerald sheath & shock collars!)
                col += eval_turbulent_beam(cam.eye, rd, beam_start, beam_end, 0.032f, 1.65f, t_b * 1.6f, t_occ, true);

                // Blazing leading plasma tip / atmospheric entry spike (tight so planet stays crisp!)
                float tip_t = dot(beam_end - cam.eye, rd);
                if (tip_t > 0.0f && tip_t < t_occ + 0.35f) {
                    float dt = len((cam.eye + rd * tip_t) - beam_end) / (0.095f + 0.085f * impact_power);
                    if (dt < 6.0f) {
                        float tc = std::exp(-dt * dt * 2.8f);
                        float te = std::exp(-dt * 1.45f) * 0.52f;
                        col += col_beam_core() * (tc * (1.55f + 0.95f * impact_power))
                             + col_beam_emerald() * (te * (0.95f + 0.65f * impact_power));
                    }
                    col += point_anamorphic_streak(cam.eye, rd, beam_end, cam.right, 0.075f, V3(0.45f, 2.35f, 1.45f), 0.72f + 0.65f * impact_power, t_occ + 0.4f);
                }

                if (flash_k > 0.02f) {
                    col += V3(0.65f, 1.35f, 0.78f) * (flash_k * 0.52f);
                }

                size_t idx = (size_t(y) * size_t(w) + size_t(x)) * 3u;
                hdr[idx + 0] = col.x;
                hdr[idx + 1] = col.y;
                hdr[idx + 2] = col.z;
            }
        }
    }
}

// ---------------------------------------------------------------------------
// PROOF 03: Physically Coherent Planet Obliteration (f0..f119, 0.0..5.0s)
// ---------------------------------------------------------------------------
static void render_proof3_frame(int local_f, int w, int h, std::vector<float>& hdr, float& extra_ev, V3& ana_tint) {
    float t_s = float(local_f) / float(FPS);
    ana_tint = V3(1.15f, 0.92f, 1.25f);
    extra_ev = 0.0f;

    V3 center(0, 0, 0);
    V3 imp_dir = unit(V3(-0.56f, 0.14f, 0.82f));
    V3 beam_from = center + imp_dir * 9.5f;
    V3 ring_normal = unit(V3(0.14f, 0.96f, 0.24f));

    // Choreographed physical timeline
    float beam_power = (local_f < 56) ? (1.20f * (1.0f - smoothstep(48.0f, 56.0f, float(local_f)))) : 0.0f;
    float swell = smoothstep(0.35f, 2.25f, t_s);
    float separation = smoothstep(0.95f, 2.65f, t_s);
    float vanish = smoothstep(2.10f, 3.05f, t_s);             // planet crust 100% gone by 3.05s!
    float atmo_fade = 1.0f - smoothstep(1.75f, 2.55f, t_s);   // ZERO blue atmosphere by 2.55s!

    float rupture_p = smoothstep(1.95f, 3.75f, t_s);
    float rupture_fade = 1.0f - smoothstep(3.45f, 4.55f, t_s);

    // Planar shockwave ring explodes outward at t=2.15s, rips RIGHT past camera around t=3.40s,
    // and COMPLETELY clears/extinguishes by t=4.05s so 4.2-5.0s has ZERO blue curved arc in space!
    float ring_t = maxf(0.0f, t_s - 2.15f);
    float ring_r = 0.35f + ring_t * 5.2f + ring_t * ring_t * 2.4f;
    float ring_w = 0.16f + ring_t * 0.38f;
    float ring_int = smoothstep(2.15f, 2.42f, t_s) * (1.0f - smoothstep(3.55f, 4.02f, t_s)) * 1.45f;

    float debris_exp = smoothstep(1.90f, 5.0f, t_s) * 4.6f;
    float ember_glow = 1.0f - 0.38f * smoothstep(3.6f, 5.0f, t_s);

    // Accelerating dramatic pullback keeping live momentum all the way through aftermath
    float u = float(local_f) / 119.0f;
    float pull_z = 3.25f + 1.15f * u + 4.35f * u * u;
    float pull_x = 0.18f - 0.42f * u - 0.35f * u * u;
    float pull_y = 0.38f + 0.28f * u + 0.45f * u * u;

    // Low-frequency heavy shockwave camera heave right as ring rips past lens
    float cam_dist = std::sqrt(pull_x * pull_x + pull_y * pull_y + pull_z * pull_z);
    float ring_pass = std::exp(-((ring_r - cam_dist) * (ring_r - cam_dist)) / 1.9f) * 0.042f;
    float blast_heave = std::exp(-((t_s - 2.35f) * (t_s - 2.35f)) / 0.38f) * 0.025f;
    float sh = ring_pass + blast_heave;
    V3 eye(pull_x + std::sin(t_s * 16.0f) * sh, pull_y + std::cos(t_s * 19.0f) * sh, pull_z);
    V3 target(0.0f, 0.0f, 0.0f);
    Camera cam = Camera::look_at(eye, target, V3(0, 1, 0), 40.0f);

    float boom_ev = std::exp(-((t_s - 2.28f) * (t_s - 2.28f)) / 0.08f) * 0.55f;
    extra_ev = boom_ev;

    // Intact dark battle station silhouette drifting calmly far away in deep black space during aftermath
    V3 far_st_c(-3.85f, 1.45f, -12.5f);
    float far_st_r = 0.42f;
    float show_station = smoothstep(3.2f, 4.15f, t_s);

    #pragma omp parallel for schedule(dynamic, 4)
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            V3 rd = cam.ray(float(x), float(y), float(w), float(h));
            V3 col = starfield(rd, false);
            float t_occ = 1.0e9f;

            // Far distant intact battle station silhouette visible in pure black aftermath!
            if (show_station > 0.01f) {
                StationHit sh_far = trace_station(cam.eye, rd, far_st_c, far_st_r, dish_axis(), 0.0f, t_s);
                if (sh_far.hit) {
                    col = lerp3(col, sh_far.rgb * 0.85f, show_station);
                    t_occ = sh_far.t;
                }
            }

            // Early phase: Wave 1.5 terrestrial planet seamlessly transitioning into 3D shattering Voronoi plates!
            if (vanish < 0.999f) {
                if (swell < 0.02f) {
                    PlanetHit ph = trace_planet(cam.eye, rd, center, PLANET_RADIUS, t_s, imp_dir, beam_power, 0.0f, atmo_fade, 0.0f);
                    if (ph.hit) { col = ph.rgb; t_occ = ph.t; }
                    else col += ph.rgb;
                } else {
                    PlanetHit ph = trace_shattering_planet(cam.eye, rd, center, PLANET_RADIUS, t_s, imp_dir, beam_power, swell, separation, vanish, atmo_fade);
                    if (ph.hit) {
                        col = lerp3(col, ph.rgb, ph.alpha);
                        t_occ = ph.t;
                    } else {
                        col += ph.rgb;
                    }
                }
            }

            // Incoming superlaser beam drilling right into the impact epicenter (until rupture blows it away)
            if (beam_power > 0.01f) {
                V3 imp_pt = center + imp_dir * (PLANET_RADIUS * (1.0f + swell * 0.12f));
                col += eval_turbulent_beam(cam.eye, rd, beam_from, imp_pt, 0.048f, beam_power * 1.45f, t_s * 1.4f, t_occ, true);
                col += point_anamorphic_streak(cam.eye, rd, imp_pt, cam.right, 0.09f, V3(0.75f, 2.55f, 1.55f), beam_power * 0.95f, t_occ + 0.35f);
            }

            // 3D volumetric molten core rupture erupting outward with billowing blackbody fire plumes!
            if (rupture_p > 0.001f) {
                col += eval_volumetric_core_rupture(cam.eye, rd, center, PLANET_RADIUS, rupture_p, t_s, rupture_fade);
                float core_flare = std::exp(-((t_s - 2.38f) * (t_s - 2.38f)) / 0.35f);
                if (core_flare > 0.02f) {
                    col += point_anamorphic_streak(cam.eye, rd, center, cam.right, 0.085f, V3(2.4f, 1.55f, 0.95f), core_flare * 0.85f, 1.0e9f);
                }
            }

            // Craggy tumbling ember-crusted 3D asteroid chunks drifting past foreground
            if (debris_exp > 0.05f) {
                DebrisHit dh = trace_ember_debris(cam.eye, rd, center, debris_exp, 48, t_s, ember_glow);
                if (dh.hit && dh.t < t_occ) {
                    col = dh.rgb;
                    t_occ = dh.t;
                }
            }

            // Iconic razor-bright planar shockwave ring ripping past camera!
            if (ring_int > 0.001f) {
                col += eval_shockwave_ring(cam.eye, rd, center, ring_normal, ring_r, ring_w, ring_int, t_s);
            }

            size_t idx = (size_t(y) * size_t(w) + size_t(x)) * 3u;
            hdr[idx + 0] = col.x;
            hdr[idx + 1] = col.y;
            hdr[idx + 2] = col.z;
        }
    }
}

// ---------------------------------------------------------------------------
// CLI Entrypoint
// ---------------------------------------------------------------------------
static std::string fmt4(int v) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%04d", v);
    return buf;
}

int main(int argc, char** argv) {
    int proof = 1;
    int w = 960, h = 402;
    int f0 = 0, f1 = 120;
    std::string out_dir = "target/v2_proof/frames";
    std::vector<int> only_frames;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--proof" && i + 1 < argc) proof = std::atoi(argv[++i]);
        else if (a == "--w" && i + 1 < argc) w = std::atoi(argv[++i]);
        else if (a == "--h" && i + 1 < argc) h = std::atoi(argv[++i]);
        else if (a == "--from" && i + 1 < argc) f0 = std::atoi(argv[++i]);
        else if (a == "--to" && i + 1 < argc) f1 = std::atoi(argv[++i]);
        else if (a == "--out-dir" && i + 1 < argc) out_dir = argv[++i];
        else if (a == "--only" && i + 1 < argc) {
            std::stringstream ss(argv[++i]);
            std::string tok;
            while (std::getline(ss, tok, ',')) only_frames.push_back(std::atoi(tok.c_str()));
        }
    }

    fs::create_directories(out_dir);
    std::vector<int> list;
    if (!only_frames.empty()) list = only_frames;
    else for (int f = f0; f < f1; ++f) list.push_back(f);

    std::vector<float> hdr(size_t(w) * size_t(h) * 3u);
    auto t_start = std::chrono::steady_clock::now();

    for (size_t k = 0; k < list.size(); ++k) {
        int f = list[k];
        auto tf0 = std::chrono::steady_clock::now();
        float extra_ev = 0.0f;
        V3 ana_tint(0.55f, 1.05f, 1.30f);
        uint64_t global_f = uint64_t(proof * 1000 + f);

        if (proof == 1) render_proof1_frame(f, w, h, hdr, extra_ev, ana_tint);
        else if (proof == 2) render_proof2_frame(f, w, h, hdr, extra_ev, ana_tint);
        else render_proof3_frame(f, w, h, hdr, extra_ev, ana_tint);

        auto rgb = post_and_tonemap_agx(hdr, w, h, global_f, extra_ev, ana_tint);
        std::string out_path = out_dir + "/frame_" + fmt4(f) + ".png";
        if (!write_png_rgb(out_path, w, h, rgb)) {
            std::cerr << "ERROR writing " << out_path << "\n";
            return 1;
        }
        auto tf1 = std::chrono::steady_clock::now();
        double ms = std::chrono::duration<double, std::milli>(tf1 - tf0).count();
        if (k == 0 || k + 1 == list.size() || (k + 1) % 20 == 0) {
            std::printf("[proof %d] frame %04d (%zu/%zu) -> %.0f ms\n", proof, f, k + 1, list.size(), ms);
            std::fflush(stdout);
        }
    }

    auto t_end = std::chrono::steady_clock::now();
    double total_s = std::chrono::duration<double>(t_end - t_start).count();
    std::printf("[proof %d] DONE %zu frames (%dx%d) in %.2f s (%.2f s/frame)\n",
                proof, list.size(), w, h, total_s, list.empty() ? 0.0 : total_s / double(list.size()));
    return 0;
}
