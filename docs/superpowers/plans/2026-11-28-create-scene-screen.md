# Create Scene Screen Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A "Create scene" ImGui screen, shown at startup and from File > New, where the user picks the assets folder for a new scene or opens an existing scene.

**Architecture:** `Scene` gains a setup state; while in it, `renderUIForScene` draws only the Create scene window. Folder scanning moves into `Scene::setAssetsFolder`, which `loadScene` also uses so the Models list follows the scene's folder. A native folder picker is added to `FileDialog`.

**Tech Stack:** C++26, NRE, Dear ImGui, nativefiledialog-extended, CMake.

**Spec:** `docs/superpowers/specs/2026-11-28-create-scene-screen-design.md`

## Global Constraints

- Model extensions scanned: `.glb`, `.gltf`, `.obj` (unchanged).
- New-scene exit save target: `<assetsPath>/scene.nsc`; nothing saved while still in setup.
- `main.cpp` no longer loads `ASSET_DIR "/scene.nsc"` at startup; `ASSET_DIR` is only the folder field's initial value.
- The project has no test framework and is a GUI app; verification is a clean build (`cmake --build cmake-build-debug --target NSC`) plus the manual checks listed per task. No git repo, so no commit steps.

## Review Focus

- Folder field holds a path that doesn't exist, or is a file: Create disabled, "Folder not found" shown, no exception from `directory_iterator` (use the `std::error_code` overloads).
- Folder exists but can't be read (permissions): no crash; treat as 0 models.
- Loading a `.nsc` whose `"assets"` folder no longer exists: scene still loads what it can, Models list is empty, no crash.
- Folder picker cancelled: field unchanged.
- File > New while a gizmo is selected: `selected` reset, no out-of-range access on the next frame.

---

### Task 1: Folder picker in FileDialog

**Files:**
- Modify: `file_dialog.h`, `file_dialog.cpp`

**Interfaces:**
- Produces: `std::optional<std::string> FileDialog::pickFolder(const std::string& startDir);`

- [ ] **Step 1:** Declare `pickFolder` in `file_dialog.h` next to `openFile`, with a comment: returns the chosen folder, or nothing when cancelled or failed; `startDir` may be empty.
- [ ] **Step 2:** Implement in `file_dialog.cpp` with `nfdpickfolderu8args_t` (`defaultPath`, `parentWindow = parentWindow()`) and `NFD_PickFolderU8_With`, returning through the existing `result()` helper. Return `std::nullopt` if `!ready`.
- [ ] **Step 3:** Build. Expected: compiles without new warnings.

### Task 2: Scene setup state and Create scene screen

**Files:**
- Modify: `Scene.h`, `Scene.cpp`

**Interfaces:**
- Consumes: `FileDialog::pickFolder` (Task 1).
- Produces:
  - `void Scene::setAssetsFolder(const std::string& path);` — replaces `loadAssets`; clears `modelFiles`, scans with `std::error_code` (no throw), sorts, sets `assetsPath`.
  - `bool Scene::inSetup() const;`
  - `void Scene::createScene(std::string assetsPath);` keeps its signature but now only creates the NRE scene, stores `assetsPath` as the field's initial value, and enters setup (does not scan).
  - Private: `bool setup = true; std::string folderField; int folderModelCount = -1;` (-1 = folder not found), `void renderSetupScreen();`, `void refreshFolderField();` (recounts models for `folderField`).

- [ ] **Step 1:** Replace `loadAssets` with `setAssetsFolder`; in `loadScene`, after reading `j.value("assets", assetsPath)`, call `setAssetsFolder` with it; on success set `setup = false`.
- [ ] **Step 2:** Add `renderSetupScreen()`: a window centred on `io.DisplaySize` (`SetNextWindowPos` with pivot 0.5, `AlwaysAutoResize | NoCollapse | NoMove`) titled "Create scene". Contents: label "Assets folder", `InputText` on a fixed `char[1024]` buffer synced to `folderField` (`imgui_stdlib.cpp` isn't in the build), `...` button → `pickFolder(folderField)`, then `"%d models found"` or `"Folder not found"`, then **Create** (wrapped in `BeginDisabled(folderModelCount < 0)`) and **Open scene...**. Recount only when the field changes or a folder is picked.
- [ ] **Step 3:** **Create**: `clearInstances()`, `scenePath.clear()`, `setAssetsFolder(folderField)`, `setup = false`. **Open scene...**: same dialog call as the existing File > Open path (factor the open action into a private `void openSceneDialog();` used by both).
- [ ] **Step 4:** `renderUIForScene`: if `setup`, call `renderSetupScreen()` and return (no menu bar, Models, Instances, or gizmo).
- [ ] **Step 5:** File > New: set `folderField = assetsPath`, `refreshFolderField()`, `setup = true`, `selected = -1`. Instances are cleared only on Create, so cancelling isn't possible but nothing is lost until Create is pressed. (Spec has no Cancel button; don't add one.)
- [ ] **Step 6:** Build. Expected: compiles without new warnings.

### Task 3: Startup and exit in main.cpp

**Files:**
- Modify: `main.cpp`

**Interfaces:**
- Consumes: `Scene::inSetup()`, `Scene::getPath()`, `Scene::saveScene` (Task 2).

- [ ] **Step 1:** Remove the `scene.loadScene(ASSET_DIR"/scene.nsc")` line.
- [ ] **Step 2:** Replace the exit save with: if `!scene.inSetup()`, save to `getPath()` if non-empty, else to `(std::filesystem::path(assetsPath) / "scene.nsc")` — expose the folder via a new `std::string_view Scene::getAssetsPath() const;` in `Scene.h`.
- [ ] **Step 3:** Build and run. Manual checks, each must hold:
  - Startup shows only the Create scene window, field = compiled-in `assets/`, "6 models found" (the 5 `.glb` files and `cube.obj`).
  - Typing `/nonexistent` → "Folder not found", Create disabled.
  - `...` → pick `assets/Textures` → "0 models found", Create enabled; Create → empty Models window.
  - File > New → screen again; Open scene... → pick a saved `.nsc` → its instances appear and the Models list matches its folder.
  - Close the window on a new unsaved scene → `<folder>/scene.nsc` written; close while on the setup screen → no file written.
- [ ] **Step 4:** Update `README.md` Features section: the startup Create scene screen replaces "The scene is saved to `assets/scene.nsc` ... loaded again at the next start".
