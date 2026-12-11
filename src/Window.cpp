#include <glad/gl.h>

#include "render/Renderer.h"
#include "Log.h"
#include "Window.h"
#include <algorithm>
#include <GLFW/glfw3.h>
#include <mutex>

namespace {
void error_callback(int error, const char *description) {
    fprintf(stderr, "Error [%d]: %s\n", error, description);
}

std::once_flag is_opengl_loaded;

} // namespace

void Window::cursor_pos_callback(GLFWwindow *window, double xpos, double ypos) {
    Window *wnd = static_cast<Window *>(glfwGetWindowUserPointer(window));
    for (auto &callback : wnd->on_mouse_moves) {
        callback(xpos - wnd->old_xpos, ypos - wnd->old_ypos);
    }
    wnd->old_xpos = xpos;
    wnd->old_ypos = ypos;
}

void Window::cursor_click_callback(GLFWwindow *window, int button, int action, int mods) {
    Window *wnd = static_cast<Window *>(glfwGetWindowUserPointer(window));
    for (auto &callback : wnd->on_mouse_clicks) {
        callback(button, action, mods);
    }
}

void Window::scroll_callback(GLFWwindow *window, double x_offset, double y_offset) {
    Window *wnd = static_cast<Window *>(glfwGetWindowUserPointer(window));
    for (auto &callback : wnd->on_scrolls) {
        callback(x_offset, y_offset);
    }
}

void Window::size_callback(GLFWwindow *window, int width, int height) {
    Window *wnd = static_cast<Window *>(glfwGetWindowUserPointer(window));

    for (auto &callback : wnd->on_resizes) {
        callback(width, height);
    }
}

void Window::key_callback(
    GLFWwindow *window, int key, int scancode, int action, int mods
) {

    (void)scancode;
    (void)mods;

    Window *wnd = static_cast<Window *>(glfwGetWindowUserPointer(window));
    if (!wnd)
        return;

    Window::FunctionMap *map;
    if (action == GLFW_PRESS) {
        map = &wnd->on_keydowns;
    } else if (action == GLFW_RELEASE) {
        map = &wnd->on_keyups;
    } else {
        return;
    }

    auto result = map->find(key);
    if (result == map->end())
        return;

    for (const auto &callback : result->second) {
        callback();
    }
}

void Window::on_keydown(int key, const std::function<void()> &f) {
    on_keydowns[key].push_back(f);
}
void Window::on_keydown(int key, std::function<void()> &&f) {
    on_keydowns[key].push_back(std::move(f));
}
void Window::on_keyup(int key, const std::function<void()> &f) {
    on_keyups[key].push_back(f);
}
void Window::on_keyup(int key, std::function<void()> &&f) {
    on_keyups[key].push_back(std::move(f));
}

void Window::on_mouse_move(std::function<void(double, double)> &&f) {
    on_mouse_moves.push_back(std::move(f));
}

void Window::on_mouse_click(std::function<void(int, int, int)> &&f) {
    on_mouse_clicks.emplace_back(std::move(f));
}

void Window::on_scroll(std::function<void(double, double)> &&f) {
    on_scrolls.emplace_back(std::move(f));
}

void Window::on_resize(std::function<void(int, int)> &&f) {
    on_resizes.emplace_back(std::move(f));
}

void Window::capture_mouse(bool capture) const {
    if (capture) {
        if (glfwRawMouseMotionSupported()) {
            glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
        }
        // Fix wayland issue where cursor does not update input mode
        glfwSetCursor(window, NULL);
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    } else {
        if (glfwRawMouseMotionSupported()) {
            glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_FALSE);
        }
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
    }
}

glm::vec3 Window::move_input() const {
    // emulate minecraft fly controls
    glm::vec3 input_dir{
        glfwGetKey(window, GLFW_KEY_D) - glfwGetKey(window, GLFW_KEY_A),
        glfwGetKey(window, GLFW_KEY_W) - glfwGetKey(window, GLFW_KEY_S),
        glfwGetKey(window, GLFW_KEY_SPACE) - glfwGetKey(window, GLFW_KEY_LEFT_CONTROL)
    };

    // normalize input direction
    if (glm::length(input_dir) > 1.0f) {
        input_dir = glm::normalize(input_dir);
    }

    // run: double speed when holding shift
    if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT))
        input_dir *= 2.0f;
    return input_dir;
}

glm::ivec2 Window::size() const {
    int width, height;
    glfwGetFramebufferSize(window, &width, &height);
    return {width, height};
}

Window::Window() {

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
    glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, true);
    glfwWindowHint(GLFW_SCALE_FRAMEBUFFER, true);
    glfwWindowHint(GLFW_DOUBLEBUFFER, true);

    glfwSetErrorCallback(error_callback);

    window = glfwCreateWindow(640, 480, "Voxel Sandbox", NULL, NULL);
    if (!window) {
        Log::error("Unable to create GLFW window");
        return;
    }

    make_current();
    glfwSetWindowUserPointer(window, this);

    glfwSetKeyCallback(window, key_callback);
    glfwGetCursorPos(window, &old_xpos, &old_ypos);
    glfwSetCursorPosCallback(window, cursor_pos_callback);
    glfwSetMouseButtonCallback(window, cursor_click_callback);
    glfwSetScrollCallback(window, scroll_callback);

    glfwSetFramebufferSizeCallback(window, size_callback);

    std::call_once(is_opengl_loaded, []() {
        int version = gladLoadGL(glfwGetProcAddress);
        if (version == 0) {
            Log::error("Failed to initialize opengl");
        }
    });

    enable_opengl_debug();

    Log::info("Raw mouse motion support: {}", !!glfwRawMouseMotionSupported());
}

Window::~Window() { glfwDestroyWindow(window); }

bool Window::should_close() const { return glfwWindowShouldClose(window); }
void Window::request_close() const {
    glfwSetWindowShouldClose(window, GLFW_TRUE);
}
void Window::make_current() const { return glfwMakeContextCurrent(window); }
void Window::set_swap_interval(int interval) const {
    return glfwSwapInterval(interval);
}
void Window::swap_buffers() const { glfwSwapBuffers(window); }

Window::operator bool() const { return window != nullptr; }
