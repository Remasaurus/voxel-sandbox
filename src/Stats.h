#pragma once

#include <chrono>
#include <imgui.h>

using Duration = std::chrono::high_resolution_clock::duration;

struct Measurement {
    Measurement(Duration& duration)
        : duration_(duration),
          begin_(std::chrono::high_resolution_clock::now()) {
    }

    ~Measurement() {
        duration_ = std::chrono::high_resolution_clock::now() - begin_;
    }

    Duration& duration_;
    std::chrono::high_resolution_clock::time_point begin_;
};

inline void imgui_stat(const char* name, Duration d) {
    ImGui::Text("%s: %.2fms", name,
        std::chrono::duration_cast<std::chrono::duration<double, std::milli>>(
            d
        ).count()
    );
}
