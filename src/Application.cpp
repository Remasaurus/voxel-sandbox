#include "Application.h"
#include "Clock.h"
#include "Log.h"
#include <chrono>

#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

using namespace std::chrono_literals;

Application::Application() : voxel_map(terrain_generator), renderer(voxel_map) {

    setup_imgui();

    window.on_keydown(GLFW_KEY_ESCAPE, [this]() {
        show_settings = !show_settings;
        if (show_settings) {
            ImGui::SetNextWindowSize(ImVec2(0.01f, 0.01f));
        }
        window.capture_mouse(!show_settings);
    });

    window.capture_mouse();

    window.on_mouse_move([this](double dx, double dy) {
        if (!show_settings) {
            camera.rotate(glm::vec2(dx, -dy) * (rotation_speed * 0.01f));
        }
    });

    window.on_mouse_click([this](int button, int action, int mods) noexcept {
        (void)mods;

        if (button == GLFW_MOUSE_BUTTON_LEFT) {
            left_down = (action == GLFW_PRESS);
        } else if (button == GLFW_MOUSE_BUTTON_RIGHT) {
            right_down = (action == GLFW_PRESS);
        } else if (button == GLFW_MOUSE_BUTTON_MIDDLE) {
            middle_down = (action == GLFW_PRESS);
        }
    });

    window.on_resize([&](int width, int height) {
        Log::info("Resizing to {} x {}", width, height);
        camera.screen_size = {width, height};
        camera.size = {
            camera.screen_size.x / pixels_per_ray,
            camera.screen_size.y / pixels_per_ray
        };
    });

    camera.position = {0, 24, 0};

    // Some window managers dont start window with resize event
    glm::vec2 size = window.size();
    camera.screen_size = glm::uvec2(size / pixels_per_ray);
}

Application::~Application() {
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
}

void Application::setup_imgui() {
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
    io.Fonts->AddFontDefaultVector();
    io.IniFilename = NULL;
    io.LogFilename = NULL;

    // Setup Dear ImGui style
    ImGuiStyle &style = ImGui::GetStyle();
    ImGui::StyleColorsDark();
    // ImGui::StyleColorsLight();
    style.FontSizeBase = 16.0f; // Default to 13.0f when unspecified, which
                                // allows crisp legacy font for non-4K screens.
    style.FrameRounding = 3.0f;
    style.GrabRounding = 3.0f;

    ImGui_ImplGlfw_InitForOpenGL(window.get(), true);
    ImGui_ImplOpenGL3_Init(nullptr);

    IMGUI_CHECKVERSION();
}

void Application::render_options_menu() {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();

    ImGui::NewFrame();
    if (show_settings) {
        ImGui::SetNextWindowPos(
            ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always,
            ImVec2(0.5f, 0.5f)
        );
        ImGui::SetNextWindowSize(ImVec2(0.0f, 0.0f));
        ImGui::Begin("Settings", nullptr, ImGuiWindowFlags_NoDecoration);

        ImGui::SeparatorText("General");
        ImGui::SliderFloat("Movement speed", &movement_speed, 0, 100);
        ImGui::SliderFloat("Rotation speed", &rotation_speed, 0, 1);
        ImGui::SliderFloat("FOV", &camera.fov, 10, 120);
        if (ImGui::SliderFloat("Pixels per ray", &pixels_per_ray, 1, 4)) {
            camera.size = {
                camera.screen_size.x / pixels_per_ray,
                camera.screen_size.y / pixels_per_ray
            };
        }
        // ImGui::SliderScalar("Light Bounces", &renderer.light_bounces, 0u,
        // 5u);
        unsigned min_render_distance = 2, max_render_distance = 160;
        ImGui::SliderScalar(
            "Render distance", ImGuiDataType_U32, &camera.render_distance,
            &min_render_distance, &max_render_distance
        );

        ImGui::Checkbox("Heatmap", &renderer.heatmap);

        if (ImGui::Button("Quit Game")) {
            window.request_close();
        }
        if (ImGui::Button("Close")) {
            show_settings = false;
            window.capture_mouse(true);
        }
        ImGui::End();
    }

    ImGui::SetNextWindowPos({0, 0});
    ImGui::Begin(
        "Stats", nullptr,
        ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoDecoration
    );
    ImGui::SeparatorText("Stats");
    float framerate = ImGui::GetIO().Framerate;
    float runtime = ImGui::GetTime();
    ImGui::Text("Runtime: %.2fs", runtime);
    ImGui::Text("Frame: %.2fms (%.1f FPS)", 1000.0 / framerate, framerate);

    imgui_stat("Waiting", stats.waiting);
    imgui_stat("Updating", stats.voxel_update);
    imgui_stat("ImGUI", stats.imgui_render_time);
    imgui_stat("Voxel Rendering", stats.render_time);
    imgui_stat("Swap buffers", stats.swap_buffer_time);

    ImGui::SeparatorText("Renderer");
    auto r = renderer.stats;
    imgui_stat("Raycast dispatch", r.raycast_dispatch);
    imgui_stat("Screen Blit", r.blit_to_screen);

    ImGui::SeparatorText("Chunk loader");
    auto cl = r.chunk_loader;
    imgui_stat("Process request buffers", cl.process_completed);
    imgui_stat("Fill upload buffer", cl.fill_upload);
    imgui_stat("Sync upload buffer", cl.sync_upload);

    ImGui::End();

    ImGui::EndFrame();
    ImGui::Render();
}

int Application::run() {

    Clock clock;
    auto frametime = std::chrono::nanoseconds(1s) / tick_rate;

    Log::info(
        "Target tick rate {} ({} ms)", tick_rate,
        frametime.count() / 1'000'000.0
    );

    window.set_swap_interval(1);

    while (!window.should_close()) {
        // forced frame time delay
        // TODO: dynamic framerate with fixed game physics rate
        // before = std::chrono::high_resolution_clock::now();
        // clock.tick(frametime);
        // waiting = std::chrono::high_resolution_clock::now() - before;

        // scene rendering
        {
            Measurement m(stats.render_time);
            renderer.render(camera, !show_settings);
        }

        {
            Measurement m(stats.voxel_update);

            glfwPollEvents();
            camera.move(window.move_input(), movement_speed / 60.0);

            // brush logic
            // TODO: add ignite
            if (!show_settings && (left_down || right_down || middle_down)) {
                Voxel vox = left_down ? sand : (right_down ? water : lava);
                brush.fill(
                    voxel_map, camera.position + camera.front * 20.0f, vox
                );
            }

            voxel_map.update();
        }

        {
            Measurement m(stats.imgui_render_time);
            render_options_menu();
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        }

        {
            Measurement m(stats.swap_buffer_time);
            window.swap_buffers();
        }
    }

    return EXIT_SUCCESS;
}
