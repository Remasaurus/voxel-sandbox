#include <bit>
#include <cstdlib>
#include <cstring>
#include <glad/gl.h>
#include <imgui.h>

#include "Renderer.h"
#include "../Log.h"

namespace {
    // lod = 0: 8x8x8 brick 512
    // lod = 1: 4x4x4 brick 64
    // lod = 2: 2x2x2 brick 8
    // lod = 3: 1x1x1 brick 1
    std::uint32_t get_lod_level(unsigned distance) {

        static std::array<std::uint32_t, 3> lod_max_distances = {
            5,
            10,
            20,
        };

        for (unsigned i = 0; i < lod_max_distances.size(); i++) {
            if (distance < lod_max_distances[i]) return i;
        }

        return lod_max_distances.size();
    }

    // faster than std::ceil(n / 4) * 4;
    unsigned int round_up_to_4(unsigned n) {
        return (n + 3) & ~3u;
    }

    glm::ivec3 to_pos(unsigned index, unsigned length) {
        unsigned x = index % length;
        unsigned y = (index / length) % length;
        unsigned z = (index / (length * length));
        return {x, y, z};
    }

    glm::ivec3 wrapped_mod(glm::ivec3 v, int i) {
        return (v % i + i) % i;
    }

    glm::ivec3 get_wrapped_offset(glm::ivec3 grid_pos, glm::ivec3 camera_grid_pos, int grid_length) {
        glm::ivec3 offset;
        int max_offset = grid_length / 2;

        for (int axis = 0; axis < 3; axis++) {
            int camera_to_pos = grid_pos[axis] - camera_grid_pos[axis];
            if (camera_to_pos > max_offset) {
                camera_to_pos -= grid_length;

            } else if (camera_to_pos < -max_offset) {
                camera_to_pos += grid_length;

            }
            offset[axis] = camera_to_pos;
        }

        return offset;
    }

    unsigned get_brick_stride(unsigned lod) {
        return 512 >> (lod * 3);
    }
}

Renderer::Renderer(VoxelMap& voxel_map): voxel_map_(voxel_map) {
    Log::info("Initializing shaders");
    glCreateVertexArrays(1, &empty_vao);

    skybox_shader = create_pixel_shader("resources/skybox.vert", "resources/skybox.frag");
    blit_shader =   create_pixel_shader("resources/blit.vert", "resources/blit.frag");

    raycast_shader = create_compute_shader("resources/raycast.comp");
    upload_shader = create_compute_shader("resources/upload.comp");
    unload_shader = create_compute_shader("resources/unload.comp");

    // Initialize request_buffer
    unsigned request_buffer_byte_count = max_requests_per_frame * sizeof(Request) + 4; // 4 is for count
    request_buffer = Buffer(request_buffer_byte_count, GL_CLIENT_STORAGE_BIT | GL_DYNAMIC_STORAGE_BIT);
    request_buffer.bind_buffer_base(4);
    request_buffer_staging.reserve(max_requests_per_frame);
    std::uint32_t zero = 0;
    request_buffer.write(0, sizeof(zero), &zero);

    // Initialize upload_buffer
    unsigned upload_buffer_byte_count = max_requests_per_frame * sizeof(ChunkUpdateInfo);
    upload_chunk_buffer = Buffer(upload_buffer_byte_count);
    upload_chunk_buffer.bind_buffer_base(5);
    upload_chunk_buffer_staging.reserve(max_requests_per_frame);

    // Initialize skybox
    // skybox.initialize(cubemapTexture);

    Log::info("Renderer has been setup");
}

Renderer::~Renderer() {}

void Renderer::allocate_chunk_grid(unsigned new_render_distance) {
    render_distance = new_render_distance;
    grid_length = 2 * render_distance + 1;

    // Initialize chunks
    unsigned full_render_length = 2 * render_distance + 1;
    unsigned chunk_grid_cell_count = full_render_length * full_render_length * full_render_length;

    unsigned chunk_grid_byte_count = chunk_grid_cell_count * sizeof(ChunkElement);
    chunk_grid = Buffer(chunk_grid_byte_count);

    // Fill with default data
    std::vector<ChunkElement> chunk_grid_staging(chunk_grid_cell_count, ChunkElement{});
    chunk_grid.write(chunk_grid_staging);
    chunk_grid.bind_buffer_base(1);

    Log::info("Chunk grid is {} bytes ({} MiB)", chunk_grid_byte_count, chunk_grid_byte_count / (1024 * 1024));
}

void Renderer::write_empty_chunk_to_staging(std::uint32_t chunk_index) {
    ChunkUpdateInfo info;

    info.chunk_index = chunk_index;
    info.lod = 0;
    info.loaded = 1;
    info.requested = 0;
    info.voxel_base_pointer = 0;
    info.brick_mask[0] = 0;
    info.brick_mask[1] = 0;
    info.base_pointer = 0;

    upload_chunk_buffer_staging.push_back(info);

    if (upload_chunk_buffer_staging.size() >= max_requests_per_frame) {
        sync_upload_buffer();
    }
}

void Renderer::write_chunk_to_staging(Chunk &chunk, std::uint32_t chunk_index) {

    ChunkUpdateInfo info;

    info.chunk_index = chunk_index;
    info.lod = 0; // get_lod_level(dist);

    // unsigned dist = static_cast<unsigned>(glm::length2(pos - camera_chunk_pos));
    info.loaded = 1;
    info.requested = 0;

    // Divide by 4 because OpenGL uses 32bit uint.
    info.voxel_base_pointer = upload_voxel_buffer_staging.size() >> 2;

    std::uint64_t mask = chunk.insert(
        std::back_inserter(upload_voxel_buffer_staging), info.lod
    );
    std::memcpy(info.brick_mask, &mask, sizeof(mask));

    unsigned brick_stride = get_brick_stride(info.lod);
    unsigned brick_count = static_cast<unsigned>(std::popcount(mask));

    std::uint32_t base_pointer = voxel_allocator.get_base(chunk_index, brick_stride * brick_count);
    assert(base_pointer < ((1ULL << 28) - 1));

    info.base_pointer = base_pointer;

    // OpenGL uses 32bit integers, so we have to fill it until the boundary
    upload_voxel_buffer_staging.resize(
        round_up_to_4(
            upload_voxel_buffer_staging.size()
        )
    );

    upload_chunk_buffer_staging.push_back(info);

    if (upload_chunk_buffer_staging.size() >= max_requests_per_frame) {
        sync_upload_buffer();
    }
}

void Renderer::process_dirty_chunks() {
    VoxelMap::DirtyChunk dirty_chunk = voxel_map_.pop_dirty_chunk();
    unsigned grid_length_squared = grid_length * grid_length;

    while (dirty_chunk.chunk) {
        auto current = dirty_chunk;
        dirty_chunk = voxel_map_.pop_dirty_chunk();

        glm::ivec3 camera_to_dirty =
            current.chunk_pos - camera_chunk_pos;

        if (glm::any(glm::greaterThan(
            glm::abs(camera_to_dirty),
            glm::ivec3(static_cast<int>(render_distance))
        ))) {
            continue;
        }

        Log::info("Dirty chunk {}, {}, {}", current.chunk_pos.x, current.chunk_pos.y, current.chunk_pos.z);

        glm::ivec3 grid_pos = wrapped_mod(current.chunk_pos, int(grid_length));
        std::uint32_t chunk_index = to_index_cube(grid_pos, grid_length, grid_length_squared);

        write_chunk_to_staging(*current.chunk, chunk_index);
    }
}

void Renderer::process_request_buffer() {
    std::uint32_t request_count;
    request_buffer.read(0, sizeof(request_count), &request_count);
    request_count = std::min(request_count, max_requests_per_frame);

    if (request_count == 0) {
        return;
    }

    request_buffer_staging.resize(request_count);
    request_buffer.read(sizeof(request_count), request_count * sizeof(Request), request_buffer_staging.data());

    for (unsigned i = 0; i < request_count; i++) {
        unsigned index = request_buffer_staging[i].index;
        glm::ivec3 grid_pos = to_pos(index, grid_length);
        glm::ivec3 offset = get_wrapped_offset(grid_pos, camera_grid_pos, static_cast<int>(grid_length));
        glm::ivec3 chunk_pos = offset + camera_chunk_pos;
        Chunk& chunk = voxel_map_.get_chunk(chunk_pos);
        write_chunk_to_staging(chunk, index);

        Log::info("Index {} gets chunk ({}, {}, {})", index, chunk_pos.x, chunk_pos.y, chunk_pos.z);
    }
}

void Renderer::sync_upload_buffer() {
    if (upload_chunk_buffer_staging.size()) {
        Log::info("{}", upload_chunk_buffer_staging.size());
        upload_chunk_buffer.write(upload_chunk_buffer_staging);

        if (!upload_voxel_buffer_staging.empty()) {

            if (upload_voxel_buffer.size() < upload_voxel_buffer_staging.size()) {
                unsigned new_size = std::bit_ceil(upload_voxel_buffer_staging.size());
                Log::info("Reallocating voxel upload buffer {} bytes", new_size);
                upload_voxel_buffer = Buffer(new_size);
                upload_voxel_buffer.bind_buffer_base(6);
            }

            upload_voxel_buffer.write(upload_voxel_buffer_staging);
        }

        upload_shader.use();
        upload_shader.set_uniform("upload_count", unsigned(upload_chunk_buffer_staging.size()));
        glDispatchCompute(std::ceil(upload_chunk_buffer_staging.size() / 64.0), 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
        upload_chunk_buffer_staging.clear();
        upload_voxel_buffer_staging.clear();

        // reset count
        std::uint32_t zero = 0;
        request_buffer.write(0, sizeof(zero), &zero);
    }
}

void Renderer::blit_framebuffer(const Camera& camera, Framebuffer& framebuffer) {
    blit_shader.use();

    glViewport(0, 0, int(camera.screen_size.x), int(camera.screen_size.y));
    framebuffer.as_texture().bind_texture_unit(0);
    blit_shader.set_uniform("scene", int(0));
    glBindVertexArray(empty_vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

void Renderer::update_camera(const Camera& camera) {
    glm::ivec3 current_chunk_pos = glm::ivec3(glm::floor(camera.position)) >> (ChunkIndexer::shift + BrickIndexer::shift);


    if (current_chunk_pos != camera_chunk_pos) {
        
        glm::ivec3 camera_delta = current_chunk_pos - camera_chunk_pos;
        // Log::info("Camera moved {}, {}, {}", camera_delta.x, camera_delta.y, camera_delta.z);

        camera_chunk_pos = current_chunk_pos;
        camera_grid_pos = wrapped_mod(camera_chunk_pos, static_cast<int>(grid_length));

        unload_shader.use();
        unload_shader.set_uniform("camera_grid_pos", camera_grid_pos);
        unload_shader.set_uniform("grid_length", grid_length);

        for (int axis = 0; axis < 3; axis++) {
            if (camera_delta[axis] == 0) continue;

            unload_shader.set_uniform("axis_dir", camera_delta[axis] < 0 
                    ? -(axis + 1) : (axis + 1));

            // Log::info("Unloading {} planes", static_cast<unsigned>(std::abs(camera_delta[axis])));
            glDispatchCompute(
                std::ceil(grid_length / 8.0),
                std::ceil(grid_length / 8.0),
                static_cast<unsigned>(std::abs(camera_delta[axis]))
            );
        }
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
    }
}

void Renderer::render(const Camera &camera, bool update) {
    if (!update) {
        blit_framebuffer(camera, raycast_framebuffer);
        return;
    }

    if (raycast_framebuffer.size() != camera.size) {
        Log::info("Resizing framebuffer to {} x {}", camera.size.x, camera.size.y);
        raycast_framebuffer.resize(camera.size.x, camera.size.y);
    }

    update_camera(camera);

    if (camera.render_distance != render_distance) {
        allocate_chunk_grid(camera.render_distance);
    }

    glClearColor(1, 0.0, 0.8, 1);
    glClear(GL_COLOR_BUFFER_BIT);

    // Log::info("camera ({}, {}, {})", camera.position.x, camera.position.y, camera.position.z);
    // Log::info("chunk ({}, {}, {})", camera_chunk_pos.x, camera_chunk_pos.y, camera_chunk_pos.z);

    // Raycast voxel
    raycast_shader.use();
    raycast_shader.set_uniform("camera_pos", camera.position);
    raycast_shader.set_uniform("x_axis", camera.right);
    raycast_shader.set_uniform("y_axis", camera.up);
    raycast_shader.set_uniform("dir", camera.front);
    raycast_shader.set_uniform("focal_length", 1 / std::tanf(0.5 * glm::radians(camera.fov)));
    raycast_shader.set_uniform("render_distance", render_distance << (ChunkIndexer::shift + BrickIndexer::shift));
    raycast_shader.set_uniform("grid_length", grid_length);
    raycast_shader.set_uniform("heatmap", int(heatmap));

    raycast_framebuffer.as_texture().bind_image_texture(0, GL_WRITE_ONLY, GL_RGBA32F);
    glDispatchCompute(std::ceil(camera.size.x / 8.0), std::ceil(camera.size.y / 8.0), 1);

    //glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT | GL_SHADER_STORAGE_BARRIER_BIT);
    glMemoryBarrier(
    GL_SHADER_IMAGE_ACCESS_BARRIER_BIT |
    GL_SHADER_STORAGE_BARRIER_BIT |
    GL_BUFFER_UPDATE_BARRIER_BIT |
    GL_TEXTURE_FETCH_BARRIER_BIT
);
    // glMemoryBarrier(GL_ALL_BARRIER_BITS);

    process_request_buffer();
    process_dirty_chunks();
    sync_upload_buffer();

    // Copy voxel to screen
    blit_framebuffer(camera, raycast_framebuffer);

    // skybox
    // skybox.initialize(cubemapTexture);

    // glDepthFunc(GL_LEQUAL);  // change depth function so depth test passes when values are equal to depth buffer's content
    // skybox_shader.use();
    // glm::mat4 view = glm::mat4(glm::mat3(camera.view())); // remove translation from the view matrix    
    // glm::mat4 projection =  camera.projection();
    // skybox_shader.set_uniform("view", view);
    // skybox_shader.set_uniform("projection", projection);
    // // skybox cube
    // glActiveTexture(GL_TEXTURE0);
    // glBindTexture(GL_TEXTURE_CUBE_MAP, cubemapTexture);
    // glDrawArrays(GL_TRIANGLES, 0, 36);
    // glBindVertexArray(0);
    // glDepthFunc(GL_LESS); // set depth function back to default


    // // update shader uniform
    // double  timeValue = glfwGetTime();
    // float greenValue = static_cast<float>(sin(timeValue) / 2.0 + 0.5);
    // int vertexColorLocation = glGetUniformLocation(skybox_shader_program, "ourColor");
    // glUniform4f(vertexColorLocation, 0.0f, greenValue, 0.0f, 1.0f);
    // glDrawArrays(GL_TRIANGLES, 0, 3);

 
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
}
