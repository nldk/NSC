cmake_minimum_required(VERSION 4.3)
project(NSC)

set(CMAKE_CXX_STANDARD 26)

include(FetchContent)

# VulkanRenderer (NRE), fetched from its GitHub release source archive.
# To upgrade: change the version, then update the hash
# (sha256sum of https://github.com/nldk/NRE/archive/refs/tags/v<version>.tar.gz).
set(NRE_VERSION 0.2.0)
# ImGui needs NRE::Unsafe (renderer_unsafe.h): the raw Vulkan/GLFW handles and the frame callback.
set(NRE_UNSAFE_API ON)
FetchContent_Declare(NRE
    URL      https://github.com/nldk/NRE/archive/refs/tags/v${NRE_VERSION}.tar.gz
    URL_HASH SHA256=e76601d8c356870dd05ae21a89033bdf2e4c68f950885737ef9ed0b12b169993
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

# Dear ImGui, from its GitHub release source archive. Same upgrade steps as NRE
# (https://github.com/ocornut/imgui/archive/refs/tags/v<version>.tar.gz).
set(IMGUI_VERSION 1.93.1)
FetchContent_Declare(imgui
    URL      https://github.com/ocornut/imgui/archive/refs/tags/v${IMGUI_VERSION}.tar.gz
    URL_HASH SHA256=ab054563b427b32d3096a1bd975813d355aaabecfeb537f13cfda9d1dedfe2af
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SYSTEM
)
# ImGuizmo (move/rotate/scale gizmos for ImGui). No releases are tagged often, so it's pinned to a commit.
# To upgrade: change the commit, then update the hash
# (sha256sum of https://github.com/CedricGuillemet/ImGuizmo/archive/<commit>.tar.gz).
set(IMGUIZMO_COMMIT 5b473bc30438dc128520b90b688745bca85c4a91)
FetchContent_Declare(imguizmo
    URL      https://github.com/CedricGuillemet/ImGuizmo/archive/${IMGUIZMO_COMMIT}.tar.gz
    URL_HASH SHA256=a266af89749e7098a5c54c93da2ef03631963bf1f6bd5cb4433e39f5dd0fd17c
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR _none   # don't use its CMakeLists (it doesn't link imgui); built below
    SYSTEM
)
# nlohmann/json (header-only), from the json.tar.xz release asset: just the headers and CMake files.
# To upgrade: change the version, then update the hash
# (sha256sum of https://github.com/nlohmann/json/releases/download/v<version>/json.tar.xz).
set(JSON_VERSION 3.12.0)
FetchContent_Declare(json
    URL      https://github.com/nlohmann/json/releases/download/v${JSON_VERSION}/json.tar.xz
    URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SYSTEM
)
# nativefiledialog-extended: the system's open / save file dialogs. Cloned with git, not downloaded as an
# archive like the others, because its Wayland support needs the 3ps/wayland-protocols submodule and GitHub's
# archives leave submodules empty. Pinned to the commit of the release tag (the commit hash plays the role of
# the archive hash). To upgrade: git ls-remote https://github.com/btzy/nativefiledialog-extended.git
# 'refs/tags/v<version>^{}' and put that commit here.
set(NFD_COMMIT 65b2f070a0fcfee0d453a64e770a217ab0b6ff4f)   # v1.4.1
# On Linux, use xdg-desktop-portal (the desktop's own dialog, via D-Bus) instead of a GTK dialog.
# CACHE because nfd's old cmake_minimum_required makes its option() ignore plain variables.
set(NFD_PORTAL ON CACHE BOOL "nfd: use xdg-desktop-portal instead of GTK")
FetchContent_Declare(nfd
    GIT_REPOSITORY https://github.com/btzy/nativefiledialog-extended.git
    GIT_TAG        ${NFD_COMMIT}
    GIT_SUBMODULES 3ps/wayland-protocols
    SYSTEM
)
FetchContent_MakeAvailable(NRE imgui imguizmo json nfd)

# NRE finds these too, but its imported targets are only visible inside its own directory.
find_package(Vulkan 1.3 REQUIRED)
find_package(glfw3 3.4 REQUIRED)

# ImGui has no CMakeLists, so build it here with the GLFW + Vulkan backends.
add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_demo.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp
)
target_include_directories(imgui SYSTEM PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
# GLFW must be the shared library NRE uses, so both talk to the same window.
target_link_libraries(imgui PUBLIC Vulkan::Vulkan glfw)

add_library(imguizmo STATIC ${imguizmo_SOURCE_DIR}/src/ImGuizmo.cpp)
target_include_directories(imguizmo SYSTEM PUBLIC ${imguizmo_SOURCE_DIR}/src)
target_link_libraries(imguizmo PUBLIC imgui)

add_executable(NSC main.cpp imgui_layer.cpp free_camera.cpp
        Scene.cpp
        Scene.h
        file_dialog.cpp
        file_dialog.h)
target_link_libraries(NSC PRIVATE NRE::renderer imgui imguizmo nlohmann_json::nlohmann_json nfd::nfd)
nre_compile_shaders(NSC ${CMAKE_CURRENT_SOURCE_DIR}/shaders)
# Absolute path to the assets folder, so the app finds it whatever directory it's run from.
target_compile_definitions(NSC PRIVATE ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets")
