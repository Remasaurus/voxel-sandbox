#pragma once

#include "Brush.h"
#include "Window.h"
#include "render/Camera.h"
#include "render/Renderer.h"
#include "voxel/VoxelMap.h"
#include "voxel/TerrainGenerator.h"

#include "Stats.h"

class Application {
public:
    Application();
    ~Application();

    int run();

    struct {
        Duration waiting;
        Duration voxel_update;
        Duration render_time;
        Duration imgui_render_time;
        Duration swap_buffer_time;
    } stats;

private:
    float movement_speed = 60;
    float rotation_speed = 0.5;
    float pixels_per_ray = 1;


    int tick_rate = 60;
    Duration tick_time_between;

    bool show_settings = false;

    // mouse button state
    bool left_down = false;
    bool right_down = false;
    bool middle_down = false;

    Duration elapsed_since_tick{0};

    Brush brush;
    Camera camera;
    Window window;
    VoxelMap voxel_map;
    TerrainGenerator terrain_generator;
    Renderer renderer;

    void update_voxels();
    void setup_imgui();
    void render_options_menu();
};
