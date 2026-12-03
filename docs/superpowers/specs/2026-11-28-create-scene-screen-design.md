# Create scene screen — design

## Intent
Let the user choose which assets folder a new scene uses, instead of always using the compiled-in `ASSET_DIR`.
Existing scenes already store their folder (`"assets"` in the `.nsc` file), so the screen is only about new scenes.

## Goals
- A "Create scene" screen with an assets-folder field, a native folder picker, a model count, **Create** and
  **Open scene...**.
- Shown at startup and from **File > New**.
- Switching assets folder (via Create or by loading a scene) rescans the Models list.

## Non-goals
- "Continue last scene" / remembering the last scene path (would need a config file; can be added later).
- Scenes that mix models from several folders.

## Approaches
1. **ImGui screen + native folder picker (chosen).** Reuses the existing ImGui layer and nativefiledialog; the typed
   path field also works where no portal is available.
2. Only a native folder picker on startup, no screen. Rejected: no way to open an existing scene instead, and a
   cancelled dialog leaves nothing on screen.
3. Command-line argument for the folder. Rejected: not a "screen", and awkward from CLion / a desktop launcher.

## Design
- `FileDialog::pickFolder(startDir)` → `std::optional<std::string>`, using `NFD_PickFolderU8_With` with the parent
  window, like `openFile`.
- `Scene::setAssetsFolder(path)`: clears `modelFiles`, scans the folder (same extensions as now), sets `assetsPath`.
  Replaces `loadAssets`. `loadScene` calls it with the file's `"assets"` value.
- `Scene` gets a "needs setup" state (no scene chosen yet). While set, `renderUIForScene` draws only the Create scene
  screen (centred ImGui window): path input (starts at the current or compiled-in folder), `...` button for the
  picker, "N models found" (or "Folder not found"), **Create** (disabled unless the folder exists),
  **Open scene...** (same as File > Open; on success leaves setup).
- **Create**: clears instances, clears `scenePath`, `setAssetsFolder(path)`, leaves setup.
- **File > New** re-enters setup instead of clearing in place.
- `main.cpp`: no longer loads `ASSET_DIR/scene.nsc`; the scene starts in setup.
- On exit: if the scene was never saved (`scenePath` empty) and not in setup, save to `<assetsPath>/scene.nsc`; if
  still in setup, save nothing.

## Left to the builder
Exact layout/sizes of the window, error messages, member naming.
