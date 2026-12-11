#include <cstdlib>
#include <glad/gl.h>

#include "../Log.h"
#include "Renderer.h"

Renderer::Renderer(VoxelMap& voxel_map)
    : stats(chunk_loader.stats, {}, {}),
      chunk_loader(voxel_map),
      voxel_map_(voxel_map) {

    Log::info("Initializing shaders");
    glCreateVertexArrays(1, &empty_vao);

    blit_shader =
        create_pixel_shader("resources/blit.vert", "resources/blit.frag");

    raycast_shader = create_compute_shader("resources/raycast.comp");

    // Initialize skybox
    Log::info("Initializing skybox");
    if (!skybox.initialize()) {
        std::exit(1); // no skybox, no game >:]
    }

    Log::info("Renderer has been setup");
}

Renderer::~Renderer() {}

void Renderer::allocate_chunk_grid(unsigned new_render_distance) {
    render_distance = new_render_distance;
    grid_length = 2 * render_distance + 1;
    Log::info("grid length = {}", grid_length);

    // Initialize chunks
    unsigned chunk_grid_cell_count = grid_length * grid_length * grid_length;

    unsigned chunk_grid_byte_count =
        chunk_grid_cell_count * sizeof(ChunkElement);
    chunk_grid = Buffer(chunk_grid_byte_count);

    // Fill with default data
    std::vector<ChunkElement> chunk_grid_staging(
        chunk_grid_cell_count, ChunkElement{}
    );
    chunk_grid.write(chunk_grid_staging);
    chunk_grid.bind_buffer_base(1);

    Log::info(
        "Chunk grid is {} bytes ({} MiB)", chunk_grid_byte_count,
        chunk_grid_byte_count / (1024 * 1024)
    );
}


void Renderer::blit_framebuffer(
    const Camera &camera, Framebuffer &framebuffer
) {
    blit_shader.use();

    glViewport(0, 0, int(camera.screen_size.x), int(camera.screen_size.y));
    framebuffer.as_texture().bind_texture_unit(0);
    blit_shader.set_uniform("scene", int(0));
    glBindVertexArray(empty_vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

void Renderer::update_camera(const Camera &camera) {

    if (raycast_framebuffer.size() != camera.size) {
        Log::info("Resizing framebuffer to {} x {}", camera.size.x, camera.size.y);
        raycast_framebuffer.resize(camera.size.x, camera.size.y);
    }

    glm::ivec3 current_chunk_pos = voxel_to_chunk_pos(camera.position);

    if (camera.render_distance != render_distance) {
        camera_chunk_pos = current_chunk_pos;
        allocate_chunk_grid(camera.render_distance);
        return;
    }

    if (current_chunk_pos != camera_chunk_pos) {

        glm::ivec3 camera_delta = current_chunk_pos - camera_chunk_pos;
        // Log::info("Camera moved {}, {}, {}", camera_delta.x, camera_delta.y,
        // camera_delta.z);

        // camera_chunk_pos = current_chunk_pos;
        // camera_grid_pos =
        //     wrapped_mod(camera_chunk_pos, static_cast<int>(grid_length));
        //
        // unload_shader.use();
        // unload_shader.set_uniform("camera_grid_pos", camera_grid_pos);
        // unload_shader.set_uniform("grid_length", grid_length);
        //
        // for (int axis = 0; axis < 3; axis++) {
        //     if (camera_delta[axis] == 0)
        //         continue;
        //
        //     unload_shader.set_uniform(
        //         "axis_dir", camera_delta[axis] < 0 ? -(axis + 1) : (axis + 1)
        //     );
        //
        //     // Log::info("Unloading {} planes",
        //     // static_cast<unsigned>(std::abs(camera_delta[axis])));
        //     glDispatchCompute(
        //         std::ceil(grid_length / 8.0), std::ceil(grid_length / 8.0),
        //         static_cast<unsigned>(std::abs(camera_delta[axis]))
        //     );
        // }
        //
        // glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
    }
}

void Renderer::render(const Camera &camera, bool update) {
    if (!update) {
        blit_framebuffer(camera, raycast_framebuffer);
        return;
    }

    update_camera(camera);

    chunk_loader.load_chunks(camera);
    bool binded = chunk_loader.bind_request_buffer();

    glClearColor(1, 0.0, 0.8, 1);
    glClear(GL_COLOR_BUFFER_BIT);

    // Log::info("camera ({}, {}, {})", camera.position.x, camera.position.y, camera.position.z);
    // Log::info("chunk ({}, {}, {})", camera_chunk_pos.x, camera_chunk_pos.y, camera_chunk_pos.z);

    // Raycast voxel
    {
        Measurement m(stats.raycast_dispatch);
        raycast_shader.use();
        raycast_shader.set_uniform("camera_pos", camera.position);
        raycast_shader.set_uniform("camera_pos", camera.position);
        raycast_shader.set_uniform("x_axis", camera.right);
        raycast_shader.set_uniform("y_axis", camera.up);
        raycast_shader.set_uniform("dir", camera.front);
        raycast_shader.set_uniform("focal_length", 1 / std::tanf(0.5 * glm::radians(camera.fov)));
        raycast_shader.set_uniform("render_distance", render_distance << (ChunkIndexer::shift + BrickIndexer::shift));
        raycast_shader.set_uniform("grid_length", grid_length);
        raycast_shader.set_uniform("heatmap", int(heatmap));
        raycast_shader.set_uniform("request_buffer_binded", int(binded));
        skybox.bind(0);
        raycast_shader.set_uniform("skybox", 0);

        raycast_framebuffer.as_texture().bind_image_texture(0, GL_WRITE_ONLY, GL_RGBA32F);
        glDispatchCompute(std::ceil(camera.size.x / 8.0), std::ceil(camera.size.y / 8.0), 1);

        if (binded) {
            chunk_loader.request_buffer_finished();
        }

        glMemoryBarrier(
            GL_SHADER_IMAGE_ACCESS_BARRIER_BIT |
            GL_SHADER_STORAGE_BARRIER_BIT |
            GL_CLIENT_MAPPED_BUFFER_BARRIER_BIT
        );
    }

    // Copy voxel to screen
    {
        Measurement m(stats.blit_to_screen);
        blit_framebuffer(camera, raycast_framebuffer);
    }
}
