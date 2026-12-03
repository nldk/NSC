# Lighting — design

## Intent
NSC scenes are lit only by the shader's dim built-in ambient term: NSC creates no lights at all. The user wants to
place point lights and to set every scene-lighting option NRE v0.3.0 offers — Small / Landscape mode, the sun,
shadows, haze, exposure, sky colour and cubemap skyboxes — from inside the editor, saved with the scene.

## Goals
- Upgrade NSC from NRE 0.2.0 to 0.3.0 with no visible change in behaviour other than 0.3's own rendering changes
  (HDR, tone mapping, sky).
- A **Lighting** window that edits, for the scene:
  - mode: Small or Landscape (`setSceneLighting`)
  - sun: direction, colour, intensity (`setSun`)
  - shadow distance (`setShadowDistance`)
  - haze: visibility and height (`setHaze`)
  - exposure (`setExposure`)
  - sky colour (`setSkyColor`)
  - skybox: a folder of six face images, or none (`createCubemap`, `setSkybox`, `destroyCubemap`)
  - point lights: add, remove, position, colour, intensity (`createPointLight`, `setLightPosition`, `setLightColor`,
    `destroyLight`)
- Point lights can be moved with the existing move gizmo and selected by clicking a marker drawn over the 3D view.
- All of it is saved in and loaded from the `.nsc` file.

## Non-goals
- Shadows from point lights (NRE only shadows the sun).
- Per-instance shadow casting (`setCastsShadows`), click-to-pick instances (`pickInstance`), custom meshes,
  the C API — available in 0.3 but not asked for.
- Extra directional lights beyond the sun.
- A stable / documented file format: only NSC reads `.nsc` files.

## Anti-goals
- The upgrade must not lose existing scenes: `.nsc` files written by today's NSC still load (with default lighting).
- No setting the UI shows but that doesn't take effect, or that resets silently (e.g. switching mode resets
  shadows/haze in NRE — the UI must show the values NRE now uses).

## Constraints
- NRE 0.3.0 is not ABI/API compatible with 0.2.x. NSC fetches it by `URL ... v0.3.0.tar.gz` + `URL_HASH SHA256`,
  same pattern as now; `NRE_UNSAFE_API ON` stays (ImGui needs it, and 0.3 still has it).
- 0.3 shaders: custom shaders `#include "nre/frame.glsl"` (vertex) and `"nre/lighting.glsl"` (fragment, using
  `nreMaterialSurface` + `nreShade`), replacing 0.2's hand-written `Frame` block. `nre_compile_shaders()` puts the
  includes on the path. Follow `example/shaders` in the 0.3.0 source.
- Depth is reverse-Z with an infinite far plane. `getProjectionMatrix()` exists; for ImGuizmo, flip Y back
  (`proj[1][1] *= -1`) per NRE's header comment, replacing the hand-copied `glm::perspective` in `Scene.cpp`.
- ImGui's frame callback already targets the swapchain and depth formats, which 0.3 requires; no change expected.
- NRE has no getters for light settings (only `getSunDirection`, `getSceneLighting`): NSC keeps every value itself
  and pushes it to NRE.
- `setSceneLighting` resets shadow distance, haze and sky to the mode's defaults (Small: shadows 20 m, haze off;
  Landscape: shadows 500 m, haze 8000 m / 300 m). NSC must update its own copies to those values when the mode
  changes.
- Error policy is `RenderErrorPolicy::Return` (`main.cpp`, set by the user): NRE calls report failures as
  `Result` errors instead of aborting. Clamp UI inputs to NRE's valid ranges anyway (exposure > 0, shadow distance
  >= 0, haze visibility >= 0, haze height > 0, intensities >= 0) so the UI never shows a value NRE rejected. A
  failed `createCubemap` (missing, corrupt, non-square or mismatched faces) is shown in the Lighting window and the
  previous skybox is kept; NSC doesn't read image headers itself. The comment at `Scene.cpp` that mentions Panic is
  stale and is corrected in step 1.
- A Landscape scene with no sun (intensity 0) shows night — expected NRE behaviour, not a bug.

## Approaches
1. **Upgrade first, then a separate Lighting component (chosen).** Step 1 moves to 0.3 and confirms nothing
   regressed; step 2 adds `lighting.cpp/.h`. The upgrade changes shaders and depth under everything, so it's
   verified alone before building on it.
2. Upgrade and lighting in one step. Rejected: a wrong-looking frame afterwards can't be blamed on either.
3. Lighting inside `Scene.cpp`. Rejected: `Scene.cpp` already holds models, gizmo, UI and saving (~360 lines).

## Decided
- Order: upgrade, then lighting (user's choice).
- `.nsc` gets a `"lighting"` object; files without it load with defaults (user: only NSC reads the files, so the
  shape is NSC's call).
- Skybox is chosen as one folder holding six images named `right`, `left`, `top`, `bottom`, `front`, `back`
  (any common image extension, e.g. `.png` / `.jpg`), mapped to NRE's +X, −X, +Y, −Y, +Z, −Z order. (Builder's
  proposal, offered to the user to correct.)

## Design
### Step 1: NRE 0.3 upgrade
- `CMakeLists.txt`: `NRE_VERSION 0.3.0`, new hash. Check 0.3's CMake for any new system dependency and add it to
  the README requirements.
- `shaders/vertex.vert`, `shaders/fragment.frag`: rewritten on the 0.3 includes, following `example/shaders`.
- `Scene.cpp` gizmo: projection from `getProjectionMatrix()` with the Y flip.
- Use `example/shaders` as they are (no custom ambient term). Scenes will look brighter and bluer than on 0.2,
  because 0.3 lights objects from the sky colour; that counts as one of 0.3's own rendering changes (builder's call).
- Verification: build; scenes open and render, lit by the sky colour; gizmo still lines up with the selected
  instance when moving, rotating and scaling.

### Step 2: Lighting
- `Lighting` (new `lighting.cpp/.h`), a member of `Scene`. Holds a plain settings struct (mode, sun direction /
  colour / intensity, shadow distance, haze visibility / height, exposure, sky colour, skybox folder) and a list of
  point lights (name, position, colour, intensity, NRE handle).
- `apply()`: pushes every setting to the bound scene (call after `bindScene`). Used after load, after Create, and
  whenever a value changes.
- `renderWindow()`: the Lighting window (sketch below). Sun direction is edited as two angles in degrees —
  elevation (0 = horizon, 90 = straight down) and azimuth — converted to NRE's travel-direction vector.
- `toJson()` / `fromJson()`: the `"lighting"` object. Missing fields fall back to defaults, like `loadScene` does
  for instances. A file with no `"lighting"` object at all (every scene saved before this change) gets the same
  defaults as a new scene, sun included, so old scenes come up lit by a sun (builder's call: setting the sun's
  intensity to 0 gets the step-1 look back).
- `clear()`: destroys point lights and the cubemap; `Scene::clearInstances` / `destroyScene` call it.
- Defaults for a new scene: Small mode, a sun (elevation 50°, azimuth 30°, white, intensity 3) so a new scene is
  visibly lit, NRE's mode defaults for shadows and haze, exposure 1, sky colour {0.1, 0.3, 0.6}, no skybox,
  no point lights.
- Gizmo: `Scene`'s selection becomes "instance i, point light i, or nothing". A selected point light gets the
  translate gizmo only (rotate/scale don't apply; the Move/Rotate/Scale toggle is ignored for lights).
- Markers: each point light is drawn on ImGui's background draw list at its projected screen position (a small
  filled circle in the light's colour, not drawn when behind the camera). Clicking a marker selects that light,
  unless ImGui wants the mouse.
- Skybox: a `Folder...` button (folder picker) and a `Clear` button; the folder path is shown. On pick, look for the
  six names; if any is missing, show which and keep the previous skybox. The cubemap is rebuilt only when the
  folder changes, never per frame (`createCubemap` / `setSkybox` wait for the GPU).

```
┌ Lighting ───────────────────────────────┐
│ Mode     (•) Small  ( ) Landscape       │
│ Sun      elevation [50.0] azimuth [30.0]│
│          colour [■]   intensity [3.0]   │
│ Shadows  distance [20.0] m              │
│ Haze     visibility [0] m  height [300] │
│ Exposure [1.0]                          │
│ Sky      colour [■]                     │
│ Skybox   /path/to/sky  [Folder...][Clear]│
│ ── Point lights ──────────────── [+ Add]│
│ x Light 1  pos [x y z]  [■]  [10.0]     │
└─────────────────────────────────────────┘
```

## Left to the builder
Exact widget types (drag vs input), the point-light naming scheme, marker size, where "+ Add" places a new light
(e.g. in front of the camera), README wording.
