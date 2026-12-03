#pragma once
#include "renderer.h"
#include <filesystem>
#include <imgui.h>      // ImGuizmo.h needs it included first
#include <ImGuizmo.h>
#include <nlohmann/json.hpp>

struct InstancWithName {
    std::string name;
    NRE::Handel<NRE::Instance> instance;
    glm::vec3 rotationDegrees{0.0f};
};
class Scene {
    bool isAlive = false;
    NRE::Handel<NRE::Scene> scene;
    std::vector<InstancWithName> instances;
    std::vector<NRE::Handel<NRE::Model>> models;
    std::vector<std::filesystem::path> modelFiles;
    int selected = -1;   // index into instances that the gizmo is on, -1 for none
    ImGuizmo::OPERATION gizmoOp = ImGuizmo::TRANSLATE;
    ImGuizmo::MODE gizmoMode = ImGuizmo::WORLD;
    std::string assetsPath;
    std::string scenePath;   // file the scene was last loaded from / saved to; empty for a new scene

    // Setup: the Create scene screen is shown instead of the editor until a scene is created or opened.
    bool setup = true;
    char folderField[1024] = {};   // the screen's assets folder input
    int folderModelCount = -1;     // models in folderField, -1 when it isn't a readable folder
    bool canGoBack = false;        // setup was opened from the editor (File > New), so Back returns to it
    // Entries of the loaded file whose model file is missing. Kept and written back on save, so a run with the
    // folder moved or unmounted doesn't erase them.
    std::vector<nlohmann::json> missingEntries;

    void clearInstances();
    void renderMenuBar();
    void renderSetupScreen();
    void refreshFolderField();
    void openSceneDialog(const std::string& startDir);
    void enterSetup(const std::string& startFolder, bool fromEditor);
public:
    std::string_view getPath()const {
        return scenePath;
    };
    std::string_view getAssetsPath() const { return assetsPath; }
    bool inSetup() const { return setup; }
    // Rescans path for models (.glb, .gltf, .obj) and makes it the scene's assets folder.
    void setAssetsFolder(const std::string& path);
    void createScene(std::string assetsPath);
    void makeThisSceneRendered();
    void renderUIForScene();
    // Both return false (and leave the scene as it was) if the file can't be written / read.
    bool saveScene(std::string_view path);
    bool loadScene(std::string_view path);
    void destroyScene();
    ~Scene();
};
