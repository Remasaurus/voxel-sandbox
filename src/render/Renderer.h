#pragma once

#include "Camera.h"
#include "Framebuffer.h"
#include "Shader.h" 
#include "Buffer.h"
#include "SkyBox.h"
#include "../voxel/VoxelMap.h"
#include <glm/glm.hpp>
#include "GpuAllocator.h"

void enable_opengl_debug();

class Renderer {
public:
    Renderer(VoxelMap& voxel_map);
    ~Renderer();

    void render(const Camera &camera, bool update);

    // unsigned light_bounces = 2;
    bool heatmap = false;

    static constexpr unsigned max_requests_per_frame = 1024;

    struct {
        int ray_casts = 0;
        int traversal_iterations = 0;
    } stats;


private:
    void blit_framebuffer(const Camera& camera, Framebuffer& framebuffer);
    void process_request_buffer();
    void process_dirty_chunks();
    void sync_upload_buffer();
    void allocate_chunk_grid(unsigned new_render_distance);
    void update_camera(const Camera& camera);

    void write_chunk_to_staging(Chunk& chunk, std::uint32_t chunk_index);
    void write_empty_chunk_to_staging(std::uint32_t chunk_index);

    unsigned render_distance = 0;
    unsigned grid_length = 0;
    glm::ivec3 camera_chunk_pos{};
    glm::ivec3 camera_grid_pos{};

    Shader raycast_shader;
    Framebuffer raycast_framebuffer;

    unsigned int skybox_shader_program;

    SkyBox skybox;
    Shader skybox_shader;
    unsigned int cubemapTexture;

    // Framebuffer skybox_framebuffer;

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
    GpuAllocator voxel_allocator;

    // streaming resources
    struct ChunkUpdateInfo {
        std::uint32_t chunk_index;
        std::uint32_t brick_mask[2];
        std::uint32_t lod: 2;
        std::uint32_t requested: 1;
        std::uint32_t loaded: 1;
        std::uint32_t base_pointer: 28;
        std::uint32_t voxel_base_pointer;
    };
    static_assert(sizeof(ChunkUpdateInfo) == 20);

    struct Request {
        unsigned index;
    };

    Buffer request_buffer;
    std::vector<Request> request_buffer_staging;

    Shader upload_shader;
    Buffer upload_voxel_buffer;
    Buffer upload_chunk_buffer;
    std::vector<Voxel> upload_voxel_buffer_staging;
    std::vector<ChunkUpdateInfo> upload_chunk_buffer_staging;
};
