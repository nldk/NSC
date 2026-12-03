#include "Scene.h"
#include "file_dialog.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <optional>
#include <system_error>
#include <nlohmann/json.hpp>
#include <imgui.h>
#include "glm/gtc/type_ptr.hpp"

void Scene::makeThisSceneRendered() {
    NRE::bindScene(scene);
}

namespace {
    // The model files in folder, sorted, or nothing when it isn't a folder that can be read.
    // Uses the error_code overloads, so a bad path never throws.
    std::optional<std::vector<std::filesystem::path>> scanModels(const std::string& folder) {
        std::error_code ec;
        std::filesystem::directory_iterator it(folder, ec);
        if (ec) return std::nullopt;
        std::vector<std::filesystem::path> files;
        for (; !ec && it != std::filesystem::directory_iterator(); it.increment(ec)) {
            const auto ext = it->path().extension();
            if (it->is_regular_file(ec) && (ext == ".glb" || ext == ".gltf" || ext == ".obj"))
                files.push_back(it->path());
        }
        std::ranges::sort(files);
        return files;
    }
}

void Scene::setAssetsFolder(const std::string& path) {
    modelFiles = scanModels(path).value_or(std::vector<std::filesystem::path>{});
    assetsPath = path;
}

// Creates the (empty) NRE scene and shows the Create scene screen, with assetsPath filled in.
void Scene::createScene(std::string assetsPath) {
    auto scene = NRE::createScene().value();
    this->scene = scene;
    isAlive = true;
    this->assetsPath = assetsPath;
    enterSetup(assetsPath, false);
}

void Scene::enterSetup(const std::string& startFolder, bool fromEditor) {
    std::snprintf(folderField, sizeof folderField, "%s", startFolder.c_str());
    refreshFolderField();
    selected = -1;
    canGoBack = fromEditor;
    setup = true;
}

void Scene::refreshFolderField() {
    auto files = scanModels(folderField);
    folderModelCount = files ? static_cast<int>(files->size()) : -1;
}

// The Create scene screen: pick the assets folder for a new scene, or open a saved one.
void Scene::renderSetupScreen() {
    const ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::Begin("Create scene", nullptr,
                 ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove);

    // The dialogs block until closed, so they're opened after the window is finished, not from inside it.
    bool pickFolder = false, create = false, open = false, back = false;

    ImGui::TextUnformatted("Assets folder");
    ImGui::SetNextItemWidth(400.0f);
    if (ImGui::InputText("##folder", folderField, sizeof folderField)) refreshFolderField();
    ImGui::SameLine();
    if (ImGui::Button("...")) pickFolder = true;
    if (folderModelCount < 0) ImGui::TextDisabled("Folder not found");
    else ImGui::TextDisabled("%d model%s found", folderModelCount, folderModelCount == 1 ? "" : "s");

    ImGui::Spacing();
    ImGui::BeginDisabled(folderModelCount < 0);
    if (ImGui::Button("Create")) create = true;
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Open scene...")) open = true;
    if (canGoBack) {
        ImGui::SameLine();
        if (ImGui::Button("Back")) back = true;   // to the scene that was open, unchanged
    }
    ImGui::End();

    if (pickFolder)
        if (auto folder = FileDialog::pickFolder(folderField)) {
            std::snprintf(folderField, sizeof folderField, "%s", folder->c_str());
            refreshFolderField();
        }
    if (create) {
        clearInstances();
        scenePath.clear();
        // Absolute, so the saved scene finds the folder whatever directory NSC is started from.
        std::error_code ec;
        std::filesystem::path folder = std::filesystem::absolute(folderField, ec);
        setAssetsFolder(ec ? std::string(folderField) : folder.lexically_normal().string());
        makeThisSceneRendered();   // instances are added to the bound scene
        setup = false;
    }
    if (open) openSceneDialog(folderField);
    if (back) setup = false;
}

void Scene::openSceneDialog(const std::string& startDir) {
    if (auto path = FileDialog::openFile("NSC scene", "nsc", startDir))
        if (!loadScene(*path)) std::cerr << "Can't open " << *path << " (not a scene?)\n";
}

// Removes every instance and model, leaving an empty scene.
void Scene::clearInstances() {
    for (auto& instance : instances) (void)NRE::destroyInstance(instance.instance);
    for (auto& model : models) (void)NRE::destroyModel(model);
    instances.clear();
    models.clear();
    missingEntries.clear();
    selected = -1;
}

// Replaces this scene's instances with the ones saved in path (by saveScene). Returns false without
// changing anything if the file doesn't exist or isn't valid JSON.
bool Scene::loadScene(std::string_view path) {
    std::ifstream file(std::string{path});   // fstreams don't take string_view
    if (!file) return false;
    nlohmann::json j = nlohmann::json::parse(file, nullptr, false);   // false: no exception on bad JSON
    if (j.is_discarded()) {
        std::cerr << "loadScene: " << path << " is not valid JSON\n";
        return false;
    }
    scenePath = path;

    // Missing fields fall back to defaults instead of throwing, so older or hand-edited files still load.
    auto readVec3 = [](const nlohmann::json& parent, const char* key, glm::vec3 fallback) {
        if (!parent.contains(key)) return fallback;
        const nlohmann::json& v = parent[key];
        return glm::vec3(v.value("x", fallback.x), v.value("y", fallback.y), v.value("z", fallback.z));
    };

    clearInstances();
    setAssetsFolder(j.value("assets", assetsPath));   // the Models list follows the scene's folder
    setup = false;
    (void)NRE::bindScene(scene);   // addInstanceToScene adds to the bound scene
    if (!j.contains("scene")) return true;

    for (const nlohmann::json& item : j["scene"]) {
        std::string name = item.value("name", "");
        std::filesystem::path file = std::filesystem::path(assetsPath) / name;
        // Checked first: with RenderErrorPolicy::Panic, createModel aborts the app on a file it can't load.
        std::error_code ec;
        if (!std::filesystem::is_regular_file(file, ec)) {
            std::cerr << "loadScene: model " << file << " not found, kept in the file but not shown\n";
            missingEntries.push_back(item);
            continue;
        }
        auto model = NRE::createModel(file.string());
        if (!model) {
            std::cerr << "loadScene: can't load model " << name << '\n';
            continue;
        }
        models.push_back(*model);
        auto instance = NRE::createInstance(*model).value();
        (void)NRE::addInstanceToScene(instance);

        NRE::Transform t;
        t.position = readVec3(item, "position", glm::vec3(0.0f));
        if (item.contains("rotation")) {
            const nlohmann::json& r = item["rotation"];
            t.rotation = glm::normalize(glm::quat(r.value("w", 1.0f), r.value("x", 0.0f),
                                                  r.value("y", 0.0f), r.value("z", 0.0f)));   // glm::quat is (w, x, y, z)
        }
        t.scale = readVec3(item, "scale", glm::vec3(1.0f));
        (void)NRE::setInstanceTransform(instance, t);

        instances.push_back(InstancWithName{name, instance, glm::degrees(glm::eulerAngles(t.rotation))});
    }
    return true;
}

bool Scene::saveScene(std::string_view path) {
    nlohmann::json j;
    j["assets"] = assetsPath;
    nlohmann::json& scene = j["scene"];
    for (int i = 0; i < instances.size(); i++) {
        scene[i]["name"] = instances[i].name;
        auto transform = NRE::getInstanceTransform(instances[i].instance);
        scene[i]["position"]["x"] = transform->position.x;
        scene[i]["position"]["y"] = transform->position.y;
        scene[i]["position"]["z"] = transform->position.z;
        scene[i]["rotation"]["x"] = transform->rotation.x;
        scene[i]["rotation"]["y"] = transform->rotation.y;
        scene[i]["rotation"]["z"] = transform->rotation.z;
        scene[i]["rotation"]["w"] = transform->rotation.w;
        scene[i]["scale"]["x"] = transform->scale.x;
        scene[i]["scale"]["y"] = transform->scale.y;
        scene[i]["scale"]["z"] = transform->scale.z;
    }
    for (const nlohmann::json& entry : missingEntries) scene.push_back(entry);
    if (scene.is_null()) scene = nlohmann::json::array();   // an empty scene saves as [] rather than null
    std::ofstream file(std::string{path});
    file << j.dump(2);
    if (!file) return false;
    scenePath = path;
    return true;
}

// The bar across the top of the window: File > New / Open... / Save / Save As..., and Ctrl+S.
void Scene::renderMenuBar() {
    // The dialogs block until closed, so they're opened after the menu is finished, not from inside it.
    enum class FileAction { None, Open, Save, SaveAs };
    FileAction action = FileAction::None;

    if (ImGui::BeginMainMenuBar()) {
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("New")) enterSetup(assetsPath, true);   // the instances stay until Create
            if (ImGui::MenuItem("Open...")) action = FileAction::Open;
            if (ImGui::MenuItem("Save", "Ctrl+S")) action = FileAction::Save;
            if (ImGui::MenuItem("Save As...")) action = FileAction::SaveAs;
            ImGui::EndMenu();
        }
        ImGui::TextDisabled("%s", scenePath.empty() ? "(unsaved scene)" : scenePath.c_str());
        ImGui::EndMainMenuBar();
    }
    // RouteGlobal: works whichever ImGui window has focus, or none.
    if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_S, ImGuiInputFlags_RouteGlobal)) action = FileAction::Save;
    if (action == FileAction::Save && scenePath.empty()) action = FileAction::SaveAs;   // never saved: ask where

    // The dialogs start in the current scene's folder, or the assets folder for a new scene.
    std::filesystem::path current = scenePath;
    std::string startDir = scenePath.empty() ? assetsPath : current.parent_path().string();
    switch (action) {
        case FileAction::None:
            break;
        case FileAction::Open:
            openSceneDialog(startDir);
            break;
        case FileAction::Save:
            if (!saveScene(scenePath)) std::cerr << "Can't write " << scenePath << '\n';
            break;
        case FileAction::SaveAs: {
            std::string name = scenePath.empty() ? "scene.nsc" : current.filename().string();
            if (auto path = FileDialog::saveFile("NSC scene", "nsc", startDir, name)) {
                std::filesystem::path chosen = *path;
                if (!chosen.has_extension()) chosen += ".nsc";   // not every dialog adds it
                if (!saveScene(chosen.string())) std::cerr << "Can't write " << chosen << '\n';
            }
            break;
        }
    }
}

void Scene::renderUIForScene() {
        if (setup) {
            renderSetupScreen();
            return;
        }
        renderMenuBar();
        ImGui::Begin("Models");
        for (const auto& file : modelFiles) {
            if (ImGui::Button(file.filename().string().c_str())) {
                std::error_code ec;
                if (!std::filesystem::is_regular_file(file, ec)) {   // deleted since the scan; createModel would abort
                    std::cerr << "Model " << file << " no longer exists\n";
                    continue;
                }
                if (auto model = NRE::createModel(file.string())) {
                    models.push_back(*model);
                    auto instance = NRE::createInstance(*model).value();
                    (void) NRE::addInstanceToScene(instance);
                    instances.push_back(InstancWithName{file.filename().string(),instance});
                }
            }
        }
        ImGui::End();
        ImGui::Begin("Instances", nullptr, ImGuiWindowFlags_MenuBar);
        if (ImGui::BeginMenuBar()) {
            if (ImGui::RadioButton("Move", gizmoOp == ImGuizmo::TRANSLATE)) gizmoOp = ImGuizmo::TRANSLATE;
            if (ImGui::RadioButton("Rotate", gizmoOp == ImGuizmo::ROTATE)) gizmoOp = ImGuizmo::ROTATE;
            if (ImGui::RadioButton("Scale", gizmoOp == ImGuizmo::SCALE)) gizmoOp = ImGuizmo::SCALE;
            ImGui::Separator();
            // Scale is always along the object's own axes, so the toggle only affects move and rotate.
            if (ImGui::RadioButton("World", gizmoMode == ImGuizmo::WORLD)) gizmoMode = ImGuizmo::WORLD;
            if (ImGui::RadioButton("Local", gizmoMode == ImGuizmo::LOCAL)) gizmoMode = ImGuizmo::LOCAL;
            ImGui::EndMenuBar();
        }
        int toDelete = -1;   // erased after the loops, not while iterating
        int i = 0;
        for (auto& instance : instances) {
            ImGui::PushID(i);
            if (ImGui::SmallButton("x")) toDelete = i;
            if (ImGui::IsItemHovered()) ImGui::SetTooltip("Remove %s", instance.name.c_str());
            ImGui::SameLine();
            // Click the name to put the gizmo on this instance (again to take it off).
            if (ImGui::Selectable(instance.name.c_str(), selected == i)) selected = selected == i ? -1 : i;
            auto transform = getInstanceTransform(instance.instance).value();
            bool changed = false;
            changed |= ImGui::InputFloat3("Position", &transform.position.x, "%.1f");
            if (ImGui::InputFloat3("Rotation", &instance.rotationDegrees.x, "%.1f")) {
                transform.rotation = glm::quat(glm::radians(instance.rotationDegrees));   // pitch, yaw, roll -> quat
                changed = true;
            }
            changed |= ImGui::InputFloat3("Scale", &transform.scale.x, "%.2f");
            if (changed) (void)setInstanceTransform(instance.instance, transform);
            ImGui::Separator();
            ImGui::PopID();
            i++;
        }
        ImGui::End();
        if (toDelete != -1) {
            (void)destroyInstance(instances[toDelete].instance);   // also removes it from the scene
            instances.erase(instances.begin() + toDelete);
            if (selected == toDelete) selected = -1;
            else if (selected > toDelete) selected--;
        }

        if (selected != -1) {
            auto& sel = instances[selected];
            const ImGuiIO& io = ImGui::GetIO();
            ImGuizmo::SetOrthographic(false);
            ImGuizmo::SetDrawlist(ImGui::GetBackgroundDrawList());   // over the 3D view, under the ImGui windows
            ImGuizmo::SetRect(0, 0, io.DisplaySize.x, io.DisplaySize.y);

            glm::mat4 view = NRE::getViewMatrix().value();
            // NRE has no projection getter: this copies the one in its renderer.cpp (updateProjection),
            // minus the Vulkan Y flip, because ImGuizmo expects an OpenGL-style projection.
            glm::mat4 proj = glm::perspective(glm::radians(60.0f), io.DisplaySize.x / io.DisplaySize.y, 0.1f, 1000.0f);
            glm::mat4 model = getInstanceMatrix(sel.instance).value();

            if (ImGuizmo::Manipulate(glm::value_ptr(view), glm::value_ptr(proj), gizmoOp, gizmoMode,
                                     glm::value_ptr(model))) {
                // Back to position / rotation / scale. The matrix is translate * rotate * scale, so no skew.
                NRE::Transform t;
                t.position = glm::vec3(model[3]);
                t.scale = {glm::length(glm::vec3(model[0])), glm::length(glm::vec3(model[1])),
                           glm::length(glm::vec3(model[2]))};
                t.rotation = glm::normalize(glm::quat_cast(glm::mat3(glm::vec3(model[0]) / t.scale.x,
                                                                     glm::vec3(model[1]) / t.scale.y,
                                                                     glm::vec3(model[2]) / t.scale.z)));
                if (gizmoOp == ImGuizmo::ROTATE)   // keep the Rotation fields in sync with the gizmo
                    sel.rotationDegrees = glm::degrees(glm::eulerAngles(t.rotation));
                (void)setInstanceTransform(sel.instance, t);
            }
        }
}

void Scene::destroyScene() {
    for (auto& instance : instances) {
        NRE::destroyInstance(instance.instance);
    }
    for (auto& model: models) {
        NRE::destroyModel(model);
    }
    NRE::destroyScene(scene);
    isAlive = false;
}

Scene::~Scene() {
    if (isAlive) {
        destroyScene();
    }
}