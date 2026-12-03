#ifndef NSC_FREE_CAMERA_H
#define NSC_FREE_CAMERA_H

// Free camera on NRE's camera: WASD to move, Space / Left Shift for up / down, Left Ctrl to go faster.
// Tab toggles mouse-look (cursor hidden and locked); Escape always gives the cursor back.
struct FreeCamera {
    float speed = 3.0f;           // units per second
    float fastMultiplier = 4.0f;  // while Left Ctrl is held
    float sensitivity = 0.003f;   // radians per pixel

    // Call every frame after ImGuiLayer::beginFrame(), so ImGui knows whether it wants the input.
    void update();

    void setLooking(bool on);
    bool isLooking() const { return looking; }

private:
    bool looking = false;
};

#endif //NSC_FREE_CAMERA_H
