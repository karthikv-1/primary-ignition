# Primary Ignition — Wave 2 Binding Technical & Editorial Specification (`shared/SPEC.md`)

**Status:** FROZEN (Wave 1 Lookdev Lock)
**Runtime:** `2m 20s` (`140.000 s`) exact @ `24 fps` = **`3,360` frames** (`f0`..`f3359`)
**Format:** **`1920×804`** (`2.39:1` anamorphic active picture; inside `1920×1080` delivery container with `138 px` black letterbox bars top/bottom)
**Grade:** Blender 5.2 OCIO **`AgX Base Rec.1886`** (`bloodshot.gpu.agx_ocio_forward`), locked white balance, global-frame-indexed 35mm grain, unified anamorphic horizontal lens streaks
**Audio:** Single continuous `140.000 s` `48 kHz` stereo master, BS.1770-4 **`-14.0 LUFS`**, **`-1.0 dBTP`** true-peak ceiling
**Toolchain:** Blood `0.0.23` (`f3fc22cb0`), Bloodshot `0.1.x` (local `.bloodshot/` SDK + standalone `~/.local/bin/bloodshot 0.1.1`), FFmpeg `n8.1.4` (`libx264` / `libx265`)

---

## 1. Cloud Hardware Audit & Chosen Render Backend

| Resource | Measured Value |
|---|---|
| CPU | `Intel(R) Xeon(R) CPU @ 2.30GHz`, **4 cores** (x86-64-v3: `avx2`, `bmi1`, `bmi2`, `fma`, `f16c`) |
| RAM | **15 GiB** (`15 GiB` available) |
| Disk | **98 GiB** (`85 GiB` free on `/overlay`) |
| GPU / Vulkan | **No hardware GPU** (`/dev/dri` absent, no `nvidia-smi`). Mesa `25.2.8` **`llvmpipe (LLVM 20.1.2, 256 bits)`**, Vulkan `1.4.318` (CPU software) |
| FFmpeg | `n8.1.4` GPL shared (`$HOME/.local/opt/ffmpeg-8.1`), providing `libx264`, `libx265`, `libavcodec.so.62`, `libavformat.so.62`, `libavutil.so.60`, `libswscale.so.9` |
| Bloodshot CLI | `bloodshot 0.1.1` (`$HOME/.local/bin/bloodshot`) |

### Backend Selection & Linux Headless Notes
- `Scene3D` CPU path tracer benchmark (`celadon`, `1920×804`, `SPP=4`, 4 cores): **`6.95s` wall / frame** (`23.26s` CPU time) — ~6.5 hours for `3,360` frames, with Monte Carlo noise at low SPP.
- **Chosen backend for Primary Ignition:** Pure-Blood **analytic SDF + raymarched linear-HDR shading** (`shared/station.blood`, `shared/planet.blood`, `shared/fx.blood`) feeding directly into Bloodshot's exact **`bloodshot.gpu.agx_ocio_forward` (`AgX Base Rec.1886`)** + separable horizontal anamorphic lens streak + bloom + global-frame-indexed grain (`shared/continuity.blood`) + `encode_png_rgb`. Zero Monte Carlo noise at 1 spp, dramatically faster CPU throughput across 3,360 frames, and full `Mesh3D` / `Material3D` / `ParticleSystem` / `CinemaGrade` parity builders included for future macOS MetalRT/GLB export.
- **Linux headless tool caveat:** `--pick` is MetalRT-only (`src/linux/unsupported.c:77-83`). On Linux headless, inspect renders with:
  - `bloodshot image probe <png> --json` (percentiles, clipping, dominant hue, finite checks)
  - `bloodshot image crop <png> ...`
  - `bloodshot measure ...`
  - `bloodshot qa --frames <dir> --fps 24 --audio <mix.wav> --seam --flicker --strict-small-patch --json`
  - Visual review of PNG frames/contact sheets.

Always run `source scripts/env.sh` before building, rendering, or running `bloodshot`.

---

## 2. Coordinate, Scale & Global Lighting Conventions

- **Handedness:** Right-handed, Y-up (`+X` right, `+Y` up, `+Z` toward viewer).
- **Station canonical scale:** `PI_STATION_RADIUS = 1.0` (160 km wide megastructure; dish rim radius `0.472`, bowl sphere dist `1.44` / radius `0.655`, trench half-height `0.030`, depth `0.064`, dish aperture axis `pi_dish_axis() = normalize(0.42, 0.56, 0.71)` — cleanly in northern hemisphere above equatorial trench; 8 physical protruding emitter towers at `r = 0.365`).
- **Planet canonical scale:** `PI_PLANET_RADIUS = 1.0` (`PI_ATMO_RADIUS = 1.078`, `PI_CLOUD_ALT = 1.0085`). Place planet at shot-appropriate world distance & scale; never change sun direction per shot.
- **FIXED Global Solar Direction (`pi_sun_dir()`):**
  - Vector pointing **FROM** origin **TOWARD** the sun: `normalize(0.96, 0.21, 0.16)` (pure right-side key casting identical dark-side crescents across station, planet, and debris in every shot).
  - **Solar radiance (`pi_sun_radiance()`):** `(3.15, 2.98, 2.74)` display-linear Rec.709 (calibrated for OCIO `AgX Base Rec.1886`).
  - **Cool space fill (`pi_space_fill()`):** `(0.011, 0.015, 0.024)` (deep sculptural shadow hemispheres without flat-black crushing; station dark side lifted only by directional planet-shine bounce and local emerald dish glow).
  - **Fill bounce direction (`pi_fill_dir()`):** `normalize(-0.82, -0.20, -0.53)`.
- **Deterministic Seeds:**
  - `PI_STAR_SEED = 19770525`
  - `PI_STATION_SEED = 420101`
  - `PI_PLANET_SEED = 773409`
  - `PI_FX_SEED = 880813`
  - `PI_GRAIN_SEED_BASE = 24091977`
- **Exposure & AgX Grade Baseline:**
  - `PI_EXPOSURE_EV = 0.0`, `PI_LOG_CONTRAST = 1.10`, `PI_WB = (1.0, 1.0, 1.015)`
  - `PI_VIGNETTE = 0.18`, `PI_GRAIN_STRENGTH = 0.010`
  - `PI_BLOOM_THRESHOLD = 2.2`, `PI_BLOOM_STRENGTH = 0.075` (tight bloom around hot plasma, zero fog wash)
  - `PI_ANAMORPHIC_THRESHOLD = 9.5`, `PI_ANAMORPHIC_STRENGTH = 0.10`, `PI_ANAMORPHIC_STRETCH = 3.6` (`fx.blood` drives hero focal-knot and impact horizontal flares directly)
  - **Grain MUST be indexed by `global_frame` (`f0`..`f3359`), NEVER by shot-local frame `0..N`!**

### Measured Wave 1.5 Proof Still Benchmarks (`1920×804`, Single-Threaded CPU)

| Still | Single-Thread Time | Est. 4-Worker Parallel | Luma `p10 / p50 / p90 / p99` | Clipped Black / White |
|---|---:|---:|---|---|
| `target/wave1/station_dish_test.png` | `3.35 s` | `~0.84 s / frame` | `2.1 / 4.9 / 10.9 / 141.9` | `0.069% / 0.000%` |
| `target/wave1/station_dish_test.png` (dark side rect `680,260,180,220`) | — | — | `1.9 / 4.6 / 7.9 / 72.0` | `0.583% / 0.000%` |
| `target/wave1/planet_and_beam_test.png` | `8.85 s` | `~2.21 s / frame` | `2.9 / 7.7 / 145.0 / 243.8` | `0.069% / 0.330%` |
| `audio_palette` 4s smoke master | `< 0.3 s` | — | BS.1770-4: **`-14.01 LUFS`**, **`-1.10 dBTP`** | `qa passed: true` |

---

## 3. Frozen Color Palette (Display-Linear Rec.709 + Approx. sRGB Hex)

| Token | Helper Function | Linear RGB | Approx. sRGB Hex | Usage |
|---|---|---|---|---|
| Hull Light | `pi_col_hull_light()` | `(0.155, 0.166, 0.184)` | `#6D7179` | Cool brushed titanium |
| Hull Mid | `pi_col_hull_mid()` | `(0.088, 0.096, 0.110)` | `#52565E` | Dark gunmetal sector |
| Hull Dark | `pi_col_hull_dark()` | `(0.030, 0.035, 0.044)` | `#2F333B` | Deep trench gunmetal |
| Viewport Warm | `pi_col_viewport_warm()` | `(4.2, 2.75, 1.05)` | `#FFE0A0` | Warm micro-viewport strips |
| Viewport Cool | `pi_col_viewport_cool()` | `(1.25, 2.05, 3.10)` | `#B8E0FF` | Cool recessed trench bays |
| Ocean Deep | `pi_col_ocean_deep()` | `(0.005, 0.028, 0.125)` | `#0E2C5E` | Deep pelagic ocean |
| Ocean Shelf | `pi_col_ocean_shelf()` | `(0.012, 0.095, 0.155)` | `#1B566E` | Coastal turquoise shelf |
| Land Low | `pi_col_land_low()` | `(0.032, 0.072, 0.026)` | `#314A2B` | Temperate continents |
| Land Arid | `pi_col_land_arid()` | `(0.145, 0.102, 0.052)` | `#6B583E` | Arid latitude belts |
| Land Rock | `pi_col_land_rock()` | `(0.095, 0.090, 0.084)` | `#565450` | Ridged mountain peaks |
| Polar Ice | `pi_col_ice()` | `(0.46, 0.52, 0.60)` | `#BAC4D1` | Snow & polar ice caps |
| Cloud Deck | `pi_col_cloud()` | `(0.58, 0.61, 0.66)` | `#CDD2DA` | Multi-layer swirling clouds |
| Rayleigh Limb | `pi_col_rayleigh()` | `(0.12, 0.42, 1.15)` | `#5CAEFF` | Ice-blue atmospheric halo |
| Beam Core | `pi_col_beam_core()` | `(14.0, 18.0, 14.5)` | HDR white-hot | Razor superlaser inner core |
| Beam Emerald | `pi_col_beam_emerald()` | `(0.10, 6.8, 1.25)` | `#1AFF80` | Tight emerald plasma corona |
| Beam Halo | `pi_col_beam_halo()` | `(0.015, 0.95, 0.24)` | `#0B7A3B` | Close-in ionized edge |
| Magma Hot | `pi_col_magma_hot()` | `(13.5, 6.8, 1.45)` | HDR white-gold | Molten core / crater |
| Magma Mid | `pi_col_magma_mid()` | `(4.5, 0.85, 0.06)` | `#FF8C24` | Tectonic lava fissures |
| Magma Cool | `pi_col_magma_cool()` | `(0.42, 0.045, 0.008)` | `#7A2E14` | Cooling basalt crack edge |
| Shock Core | `pi_col_shock_core()` | `(7.5, 8.8, 9.6)` | HDR razor-white | Planar shockwave leading edge |
| Shock Outer | `pi_col_shock_outer()` | `(0.75, 1.85, 2.75)` | `#A8DBFF` | Shockwave trailing wake |
| Vector Green | `pi_col_vector_green()` | `(0.25, 2.2, 0.65)` | `#55FF99` | Shot 6a retro HUD only |
| Vector Amber | `pi_col_vector_amber()` | `(2.4, 1.25, 0.22)` | `#FFC040` | Shot 6a lock reticle only |

---

## 4. Exact 10-Shot Frame Table (`3,360` Frames / `140.000 s` @ `24 fps`)

| Shot | Enum (`PiShotId`) | Frames (incl..excl) | Count | Time (`s`) | Dur (`s`) | Description & Motion Direction |
|---|---|---:|---:|---:|---:|---|
| 01 | `Shot01Approach` | `0..336` | 336 | `0.0–14.0` | 14.0 | Deep-space approach; station moon silhouette grows past starfield. **L→R forward glide.** |
| 02 | `Shot02HullFlyover` | `336..672` | 336 | `14.0–28.0` | 14.0 | Low grazing flyover across procedural armor plates & warm viewport grids. **L→R forward glide.** |
| 03 | `Shot03TrenchDive` | `672..1008` | 336 | `28.0–42.0` | 14.0 | Dive into razor-shadowed equatorial trench; ribs race past. **L→R forward glide.** |
| 04 | `Shot04DishReveal` | `1008..1392` | 384 | `42.0–58.0` | 16.0 | Emerge from trench into concave superlaser dish, 8 emitter towers & focal well. **L→R glide.** |
| 05 | `Shot05OrbitalAlign` | `1392..1728` | 336 | `58.0–72.0` | 14.0 | Station aligns toward sunlit terrestrial world cresting frame with ice-blue limb. |
| 06a | `Shot06aVectorLock` | `1728..1872` | 144 | `72.0–78.0` | 6.0 | **ONLY shot with 1977 retro vector targeting graphics & telemetry chirps.** Zero humans. |
| 06b | `Shot06bEmitterSpool` | `1872..2040` | 168 | `78.0–85.0` | 7.0 | Close sweep across 8 perimeter emitter lenses spooling emerald; climbing turbine whine. |
| 06c | `Shot06cPreIgnitionHold` | `2040..2136` | 96 | `85.0–89.0` | 4.0 | Tense dolly into central focal well. **Final 12f (`f2124..f2135`, `88.5–89.0s`) = TOTAL VACUUM SILENCE (500 ms).** |
| 07 | `Shot07PrimaryIgnition` | `2136..2400` | 264 | `89.0–100.0` | 11.0 | 8 emerald tributary beams snap to focal point → blazing composite lance + beam scream. |
| 08 | `Shot08AtmosphericEntry` | `2400..2712` | 312 | `100.0–113.0` | 13.0 | Beam pierces cloud deck & Rayleigh limb; radial magma crust fracture spreads across world. |
| 09 | `Shot09CoreRupture` | `2712..3072` | 360 | `113.0–128.0` | 15.0 | Delayed sub-bass detonation; molten core rupture, backlit ember debris & **planar shockwave ring**. |
| 10 | `Shot10AftermathDrift` | `3072..3360` | 288 | `128.0–140.0` | 12.0 | Wide drift through cooling embers & fading ring; **final 48f (`f3312..f3359`) fade cleanly to black.** |

**Total check:** `336 + 336 + 336 + 384 + 336 + (144 + 168 + 96) + 264 + 312 + 360 + 288 = 3,360` frames (`140.000 s`).

---

## 5. `shared/` Public API Signatures (Immutable Contract)

All modules declare `namespace bloodshot` and compile inside `.bloodshot/src/examples/flagship/`.

### `shared/continuity.blood`
- Constants: `PI_WIDTH`, `PI_HEIGHT`, `PI_CONTAINER_W`, `PI_CONTAINER_H`, `PI_LETTERBOX_PX`, `PI_FPS`, `PI_TOTAL_FRAMES`, `PI_DURATION_S`, `PI_DURATION_NS`, `PI_SAMPLE_RATE`, `PI_SILENCE_START_FRAME`, `PI_SILENCE_END_FRAME`, `PI_SILENCE_START_S`, `PI_SILENCE_END_S`, `PI_IGNITION_FRAME`, `PI_STAR_SEED`, `PI_STATION_SEED`, `PI_PLANET_SEED`, `PI_FX_SEED`, `PI_GRAIN_SEED_BASE`, `PI_EXPOSURE_EV`, `PI_LOG_CONTRAST`, `PI_VIGNETTE`, `PI_GRAIN_STRENGTH`, `PI_ANAMORPHIC_THRESHOLD`, `PI_ANAMORPHIC_STRENGTH`, `PI_ANAMORPHIC_STRETCH`, `PI_BLOOM_THRESHOLD`, `PI_BLOOM_STRENGTH`.
- `pi_sun_dir() -> V3`
- `pi_sun_radiance() -> V3`
- `pi_space_fill() -> V3`
- `pi_fill_dir() -> V3`
- `pi_cinema_grade(global_frame: u64) -> bloodshot.gpu.CinemaGrade`
- `pi_shot_span(id: PiShotId) -> (u64, u64)`
- `pi_frame_to_s(frame: u64) -> f64`
- `pi_frame_to_ns(frame: u64) -> u64`
- `pi_camera_basis(eye: V3, target: V3, world_up: V3) -> (V3, V3, V3)`
- `pi_camera_ray(px: f32, py: f32, w: f32, h: f32, fov_y_deg: f32, right: V3, up: V3, fwd: V3) -> V3`
- `pi_ray_sphere(ro: V3, rd: V3, center: V3, radius: f32) -> (bool, f32, f32)`
- `pi_starfield(rd: V3) -> V3`
- `pi_post_and_tonemap_agx(hdr: [f32], w: u32, h: u32, global_frame: u64, extra_exposure_ev: f32) -> Vec<u8>`
- `pi_write_png_rgb(path: str, w: u32, h: u32, rgb: [u8]) needs { std.sys.Fs } fails { Error }`
- Math/noise helpers: `pi_v3` / `v3`, `pi_add`, `pi_sub`, `pi_scale`, `pi_mul`, `pi_dot`, `pi_cross`, `pi_len`, `pi_len2`, `pi_unit`, `pi_lerp`, `pi_lerp3`, `pi_clamp`, `pi_clamp01`, `pi_smoothstep`, `pi_reflect`, `pi_hash_u32`, `pi_hash_f32`, `pi_hash2`, `pi_hash3`, `pi_vnoise3`, `pi_fbm3`, `pi_fbm3_ridge`.

### `shared/station.blood`
- Constants: `PI_STATION_RADIUS`, `PI_TRENCH_HALF_H`, `PI_TRENCH_DEPTH`, `PI_DISH_ANG_COS`, `PI_DISH_RIM_R`, `PI_DISH_INNER_DEPTH`.
- `pi_dish_axis() -> V3`
- `pi_dish_frame(axis: V3) -> (V3, V3, V3)`
- `pi_emitter_pos(center: V3, radius: f32, axis: V3, i: i32) -> V3`
- `pi_dish_focus_point(center: V3, radius: f32, axis: V3) -> V3`
- `pi_station_local_sdf(p: V3, axis: V3) -> f32`
- `pi_trace_station(ro: V3, rd: V3, center: V3, radius: f32, axis: V3, emitter_charge: f32) -> (bool, f32, V3)`
- `pi_trace_station_lit(ro: V3, rd: V3, center: V3, radius: f32, axis: V3, emitter_charge: f32, planet_bounce_dir: V3, planet_bounce_col: V3) -> (bool, f32, V3)`
- `pi_build_station_mesh(radius: f32, segments: u64) -> bloodshot.Mesh3D`
- `pi_station_hull_material() -> bloodshot.Material3D`

### `shared/planet.blood`
- Constants: `PI_PLANET_RADIUS`, `PI_ATMO_RADIUS`, `PI_CLOUD_ALT`.
- `pi_planet_clouds(p: V3, t_s: f32) -> f32`
- `pi_planet_atmosphere(ro: V3, rd: V3, center: V3, radius: f32, hit_surface: bool, t_surface: f32, beam_hit_dir: V3, beam_power: f32) -> V3`
- `pi_trace_planet(ro: V3, rd: V3, center: V3, radius: f32, t_s: f32, impact_dir: V3, beam_power: f32, fracture_progress: f32) -> (bool, f32, V3)`
- `pi_build_planet_mesh(radius: f32, subdivisions: u64) -> bloodshot.Mesh3D`
- `pi_planet_base_material() -> bloodshot.Material3D`

### `shared/fx.blood`
- `pi_ray_segment_dist(ro: V3, rd: V3, a: V3, b: V3) -> (f32, f32, f32)`
- `pi_beam_segment(ro: V3, rd: V3, a: V3, b: V3, core_radius: f32, intensity: f32, t_s: f32, t_max_occlude: f32) -> V3`
- `pi_eval_superlaser_beam(ro: V3, rd: V3, station_center: V3, station_r: f32, dish_axis: V3, target_pos: V3, tributary_charge: f32, main_beam_power: f32, t_s: f32, t_max_occlude: f32) -> V3`
- `pi_eval_crust_fracture(n_surf: V3, impact_dir: V3, beam_power: f32, fracture_progress: f32, t_s: f32) -> V3`
- `pi_eval_crust_fracture_clouds(n_surf: V3, impact_dir: V3, cloud_density: f32, beam_power: f32, fracture_progress: f32, t_s: f32) -> V3`
- `pi_eval_core_rupture(ro: V3, rd: V3, center: V3, base_radius: f32, progress: f32, t_s: f32) -> V3`
- `pi_eval_shockwave_ring(ro: V3, rd: V3, center: V3, ring_normal: V3, ring_radius: f32, ring_width: f32, intensity: f32, t_s: f32) -> V3`
- `pi_trace_debris_field(ro: V3, rd: V3, center: V3, expansion: f32, count: i32, t_s: f32) -> (bool, f32, V3)`
- `pi_build_debris_particles(origin: ui.canvas.Pt, burst_ns: u64, seed: u32) -> ParticleSystem`

### `shared/audio_palette.blood`
- Constants: `PI_AUDIO_TARGET_LUFS`, `PI_AUDIO_CEILING_DBTP`, `PI_CUE_DRONE_START_S`, `PI_CUE_TRENCH_WHOOSH_JCUT_S`, `PI_CUE_DISH_LOCK_JCUT_S`, `PI_CUE_VECTOR_LOCK_START_S`, `PI_CUE_TURBINE_START_S`, `PI_CUE_TURBINE_PEAK_S`, `PI_CUE_IGNITION_S`, `PI_CUE_IMPACT_S`, `PI_CUE_DETONATION_S`, `PI_CUE_OUTRO_FADE_S`.
- `pi_add_hull_drone(mut tr: audio.sfx.Track, start_s: f64, end_s: f64, level_db: f32)`
- `pi_add_hydraulic_lock(mut tr: audio.sfx.Track, hit_s: f64, pan: f32, pitch: f64, level_db: f32)`
- `pi_add_turbine_whine(mut tr: audio.sfx.Track, start_s: f64, end_s: f64, f0_hz: f64, f1_hz: f64, level_db: f32)`
- `pi_add_vector_chirp(mut tr: audio.sfx.Track, hit_s: f64, freq_hz: f64, dur_s: f64, pan: f32, level_db: f32)`
- `pi_add_beam_scream(mut tr: audio.sfx.Track, hit_s: f64, dur_s: f64, level_db: f32)`
- `pi_add_planetary_detonation(mut tr: audio.sfx.Track, hit_s: f64, delay_s: f64, level_db: f32)`
- `pi_apply_vacuum_silence(mut tr: audio.sfx.Track, start_s: f64, end_s: f64, fade_ms: f64)`
- `pi_master_soundtrack(move tr: audio.sfx.Track) -> audio.Buffer`

---

## 6. Mandatory Editorial Continuity & Cut-Boundary Handoff Rules

Every Wave 2 shot worker and the assembly/QA leads **MUST** enforce all five rules:

1. **Strict No-Humans Rule:**
   Zero human faces, silhouettes, characters, hands, cockpits, or spoken dialogue anywhere in the film. Pure monumental scale, machined megastructure, retro 1977 vector targeting graphics (**Shot 6a ONLY**), planetary physics, and procedural sound.

2. **Cut on Live Motion:**
   No shot may ease its camera to a dead stop at an outgoing or incoming cut (avoid `Smoothstep` / `EaseInOut` velocity zeroing at shot boundaries). **Only Shot 10 fades cleanly to black** over its final 48 frames (`f3312..f3359`) while still gently drifting. Every cut enters and exits on live, matched camera momentum.

3. **Continuous Directional Flow (Acts I–II):**
   Shots `01 → 02 → 03 → 04` **MUST** preserve consistent screen-space directional flow (**left-to-right / forward glide**) so the deep-space approach, equatorial hull flyover, trench dive, and concave dish reveal read as one seamless physical journey.

4. **Unbroken Master Audio with J-Cuts / L-Cuts:**
   Final assembly **MUST** render a **single unbroken `140.000 s` `48 kHz` stereo master WAV** with zero audio resets or ambience seams across cuts. Use intentional J-cuts / L-cuts (`0.5–1.5 s` ahead of visual cuts: see `PI_CUE_*_JCUT_S` in `shared/audio_palette.blood`), and enforce the **exact `500 ms` vacuum silence** (`f2124..f2135`, `88.500–89.000 s`) bridging Shot 6c into Shot 7 primary ignition. Master once through `pi_master_soundtrack()` (`-14.0 LUFS`, `-1.0 dBTP`).

5. **Wave 2 Cut-Boundary QA Mandate (`@qa-director`):**
   `@qa-director` **MUST** audit **every cut boundary** — specifically the **final 12 frames of Shot *N* into the first 12 frames of Shot *N+1*** (24-frame seam strips across all 9 major cuts plus the 6a/6b/6c internal cuts) — in `animatic_preview.mp4` and the final master for:
   - Exposure / white-balance jumps (`bloodshot image probe` delta & `bloodshot qa --join`)
   - Sun-angle drift (verify `pi_sun_dir()` strictly identical across every frame)
   - Starfield jump / grain reset (verify `global_frame` passed to `pi_post_and_tonemap_agx`)
   - Camera momentum break or directional reversal (Acts I–II left-to-right rule)
   - Audio click/pop, reset, or missing 500 ms vacuum silence before `f2136`
   - Photosensitivity / WCAG 2.3.1 flash safety (`≤2` flashes/s target, `≤3` hard max)
