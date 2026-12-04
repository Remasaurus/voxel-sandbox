#pragma once

#include "Brush.h"
#include "Window.h"
#include "render/Camera.h"
#include "render/Renderer.h"
#include "voxel/VoxelMap.h"
#include "voxel/TerrainGenerator.h"

#include <chrono>

class Application {
    using duration = std::chrono::high_resolution_clock::duration;

public:
    Application();
    ~Application();

    int run();
    static constexpr int tick_rate = 60;

private:
    float movement_speed = 30;
    float rotation_speed = 0.5;
    float pixels_per_ray = 1;

    bool show_settings = false;

    bool left_down = false;
    bool right_down = false;

    Brush brush;
    Camera camera;
    Window window;
    VoxelMap voxel_map;
    TerrainGenerator terrain_generator;
    Renderer renderer;

    void update_voxels();
    void setup_imgui();
    void render_options_menu(
        duration waiting, duration updating,
        duration imgui_render_time, duration render_time
    );
};
