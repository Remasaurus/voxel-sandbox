#pragma once

#include "Camera.h"
#include "Framebuffer.h"
#include "Shader.h" 
#include "Buffer.h"
#include "SkyBox.h"
#include "../voxel/VoxelMap.h"
#include <glm/glm.hpp>
#include "ChunkLoader.h"
#include "../Stats.h"

void enable_opengl_debug();

class Renderer {
public:
    Renderer(VoxelMap& voxel_map);
    ~Renderer();

    void render(const Camera &camera, bool update);

    // unsigned light_bounces = 2;
    bool heatmap = false;

    struct {
        ChunkLoader::Stats& chunk_loader;
        Duration raycast_dispatch;
        Duration blit_to_screen;
    } stats;

private:
    void blit_framebuffer(const Camera& camera, Framebuffer& framebuffer);
    void allocate_chunk_grid(unsigned new_render_distance);
    void update_camera(const Camera& camera);

    ChunkLoader chunk_loader;

    unsigned render_distance = 0;
    unsigned grid_length = 0;
    glm::ivec3 camera_chunk_pos{};
    glm::ivec3 camera_grid_pos{};

    std::vector<glm::ivec3> pending_chunks;

    Shader raycast_shader;
    Framebuffer raycast_framebuffer;

    SkyBox skybox;

    VoxelMap& voxel_map_;

    Shader unload_shader;
    Shader blit_shader;
    unsigned empty_vao;

    // Voxel data
    struct ChunkElement {
        std::uint32_t brick_mask[2]; // std::uint64_t would add 4 bytes padding.
        std::uint32_t base_pointer: 28;
        std::uint32_t loaded: 1;
        std::uint32_t requested: 1;
        std::uint32_t lod: 2;
    };
    static_assert(sizeof(ChunkElement) == 12);

    Buffer chunk_grid;
};
