#ifndef NSC_IMGUI_LAYER_H
#define NSC_IMGUI_LAYER_H

// Dear ImGui on top of NRE: uses NRE's window and Vulkan device, and draws through NRE's frame callback.
namespace ImGuiLayer {
    // Call after NRE::init().
    void init();
    // Call before NRE::shutdown().
    void shutdown();

    // Call after NRE::pollEvents(), before any ImGui:: widget calls.
    void beginFrame();
    // Call after the widget calls, before NRE::renderFrame(), which then draws the UI.
    void endFrame();
}

#endif //NSC_IMGUI_LAYER_H
