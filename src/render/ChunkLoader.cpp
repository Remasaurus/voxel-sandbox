#include "ChunkLoader.h"
#include "../Log.h"
#include <algorithm>
#include <cstring>
#include <glad/gl.h>

void Fence::wait() {
    if (sync == nullptr) return;

    auto result = glClientWaitSync(static_cast<GLsync>(sync), GL_SYNC_FLUSH_COMMANDS_BIT, GL_TIMEOUT_IGNORED);
    assert(result != GL_WAIT_FAILED);
    glDeleteSync(static_cast<GLsync>(sync));
    sync = nullptr;
}

void Fence::create() {
    sync = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
}

// Return true if it was pending and is now finished
bool Fence::finished() {
    if (sync == nullptr) return false;

    auto result = glClientWaitSync(static_cast<GLsync>(sync), GL_SYNC_FLUSH_COMMANDS_BIT, 0);
    assert(result != GL_WAIT_FAILED);

    // fence completed
    if (result != GL_TIMEOUT_EXPIRED) {
        glDeleteSync(static_cast<GLsync>(sync));
        sync = nullptr;
        return true;
    }

    return false;
}


ChunkLoader::ChunkLoader(VoxelMap& voxel_map): voxel_map_(voxel_map) {
    upload_shader = create_compute_shader("resources/upload.comp");
    unload_shader = create_compute_shader("resources/unload.comp");

    std::uint32_t persistent_flags = GL_MAP_COHERENT_BIT | GL_MAP_PERSISTENT_BIT;

    // Initialize request_buffer

    int alignment;
    glGetIntegerv(GL_SHADER_STORAGE_BUFFER_OFFSET_ALIGNMENT, &alignment);

    assert((alignment & (alignment - 1)) == 0);
    assert(sizeof(RequestBufferFragment) % static_cast<unsigned>(alignment) == 0);

    // request_buffer_stride = align_up(sizeof(RequestBufferFragment), static_cast<unsigned>(alignment));

    unsigned request_buffer_byte_count = sizeof(RequestBufferFragment) * buffer_regions;
    request_buffer = Buffer(
        request_buffer_byte_count,
        persistent_flags | GL_MAP_WRITE_BIT | GL_MAP_READ_BIT
    );

    RequestBufferFragment* request_buffer_start = static_cast<RequestBufferFragment*>(
        request_buffer.map(
            persistent_flags | GL_MAP_WRITE_BIT | GL_MAP_READ_BIT
        )
    );

    assert(request_buffer_start != nullptr);

    for (unsigned i = 0; i < buffer_regions; i++) {
        request_regions[i] = RequestRegion {
            .grid_length = {},
            .buf = request_buffer_start + i,
            .writing_fence = {},
            .ready_for_writing = true 
        };
    }

    // Initialize upload_buffer
    unsigned upload_chunk_buffer_byte_count = sizeof(UploadChunkBufferFragment) * buffer_regions;
    unsigned upload_voxel_buffer_byte_count = sizeof(UploadVoxelBufferFragment) * buffer_regions;

    upload_chunk_buffer = Buffer(upload_chunk_buffer_byte_count, persistent_flags | GL_MAP_WRITE_BIT);
    Log::info("Chunk update buffer is {} MiB", upload_chunk_buffer_byte_count / (1024 * 1024));

    upload_voxel_buffer = Buffer(upload_voxel_buffer_byte_count, persistent_flags | GL_MAP_WRITE_BIT);
    Log::info("Voxel update buffer is {} MiB", upload_voxel_buffer_byte_count / (1024 * 1024));

    ChunkUpdateInfo* chunk_start = static_cast<ChunkUpdateInfo*>(
        upload_chunk_buffer.map(
            persistent_flags | GL_MAP_WRITE_BIT
        )
    );

    assert(chunk_start != nullptr);

    Voxel* voxel_start = static_cast<Voxel*>(
        upload_voxel_buffer.map(
            persistent_flags | GL_MAP_WRITE_BIT
        )
    );
    assert(voxel_start != nullptr);

    for (unsigned i = 0; i < buffer_regions; i++) {
        upload_regions[i] = UploadRegion{
            .chunk_info_begin = chunk_start + max_requests_per_frame * i,
            .chunk_info_end   = chunk_start + max_requests_per_frame * i,
            .voxel_begin = voxel_start + max_voxels_per_frame * i,
            .voxel_end   = voxel_start + max_voxels_per_frame * i,
            .writing_fence = Fence{
                .sync = nullptr
            },
            .uploading_fence = Fence{
                .sync = nullptr
            },
            .ready_for_writing = true,
            .grid_length = 0,
            .camera_pos = {}
        };
    }

    pending_requests.reserve(max_requests_per_frame * buffer_regions);
}

void ChunkLoader::unload() {
    glm::ivec3 camera_delta = camera_chunk_pos - previous_camera_chunk_pos;
    if (camera_delta == glm::ivec3(0)) return;

    // Log::info("Camera moved {}, {}, {}", camera_delta.x, camera_delta.y,
        // camera_delta.z);

    unload_shader.use();
    unload_shader.set_uniform("camera_grid_pos", camera_grid_pos);
    unload_shader.set_uniform("grid_length", current_grid_length);

    for (int axis = 0; axis < 3; axis++) {
        if (camera_delta[axis] == 0)
            continue;

        unload_shader.set_uniform(
            "axis_dir", camera_delta[axis] < 0 ? -(axis + 1) : (axis + 1)
        );

        // Log::info("Unloading {} planes",
        // static_cast<unsigned>(std::abs(camera_delta[axis])));
        glDispatchCompute(
            std::ceil(current_grid_length / 8.0),
            std::ceil(current_grid_length / 8.0),
            static_cast<unsigned>(std::abs(camera_delta[axis]))
        );
    }
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
}


void ChunkLoader::load_chunks(const Camera& camera) {
    current_render_distance = camera.render_distance;
    current_grid_length = 2 * camera.render_distance + 1;

    if (first_frame) {
        camera_chunk_pos = voxel_to_chunk_pos(camera.position);
        first_frame = false;
    }

    previous_camera_chunk_pos = camera_chunk_pos;
    camera_chunk_pos = voxel_to_chunk_pos(camera.position);

    camera_grid_pos = wrapped_mod(camera_chunk_pos, static_cast<int>(current_grid_length));


    {
        Measurement m(stats.process_completed);
        process_completed_requests();
    }
    {
        Measurement m(stats.fill_upload);
        fill_upload_buffers();
    }
    {
        Measurement m(stats.sync_upload);
        sync_upload_buffers();
    }

    unload();
}

bool ChunkLoader::bind_request_buffer() {
    for (unsigned i = 0; i < buffer_regions; i++) {
        if (request_regions[i].ready_for_writing) {
            current_buffer_region = i;
            break;
        }
    }

    RequestRegion& region = request_regions[current_buffer_region];

    if (!region.ready_for_writing) {
        // region.writing_fence.wait();
        // process_request_region(current_buffer_region);
        return false;
    }

    region.buf->request_count = 0;

    request_buffer.bind_buffer_range(
        4,
        sizeof(RequestBufferFragment) * current_buffer_region,
        sizeof(RequestBufferFragment)
    );

    region.grid_length = current_grid_length;

    return true;
}

void ChunkLoader::request_buffer_finished() {
    request_regions[current_buffer_region].ready_for_writing = false;
    request_regions[current_buffer_region].writing_fence.create();
}


void ChunkLoader::process_completed_requests() {
    for (unsigned i = 0; i < buffer_regions; i++) {
        Fence& has_finished_requesting = request_regions[i].writing_fence;

        if (!has_finished_requesting.finished()) continue;

        process_request_region(i);
        request_regions[i].ready_for_writing = true;
    }
}

void ChunkLoader::process_request_region(unsigned region_index) {
    RequestRegion& region = request_regions[region_index];

    if (region.grid_length != current_grid_length) return;

    std::uint32_t count = std::min(region.buf->request_count, max_requests_per_frame);
    if (count == 0) return;

    std::copy_n(
        region.buf->requests,
        count,
        std::back_inserter(pending_requests)
    );
}

void ChunkLoader::fill_upload_buffers() {
    for (unsigned i = 0; i < buffer_regions; i++) {
        UploadRegion& region = upload_regions[i];

        if (!region.ready_for_writing) {
            if (!region.uploading_fence.finished()) continue;

            region.ready_for_writing = true;
        }

        region.chunk_info_end = region.chunk_info_begin;
        region.voxel_end = region.voxel_begin;
        region.camera_pos = camera_chunk_pos;
        region.grid_length = current_grid_length;

        // Dirty chunks have priority
        process_dirty_chunks(region);
        write_pending_chunks(region);

        bool has_changed = region.chunk_info_end != region.chunk_info_begin;
        if (!has_changed) {
            break;
        }

        // Log::info("Filled region {} with data", i);
        region.ready_for_writing = false;
        region.writing_fence.create();
    }
}

void ChunkLoader::process_dirty_chunks(UploadRegion& region) {
    VoxelMap::DirtyChunk dirty_chunk = voxel_map_.pop_dirty_chunk();
    unsigned grid_length_squared = current_grid_length * current_grid_length;

    while (dirty_chunk.chunk) {

        glm::ivec3 camera_to_dirty = dirty_chunk.chunk_pos - camera_chunk_pos;

        if (glm::any(glm::greaterThan(
            glm::abs(camera_to_dirty),
            glm::ivec3(static_cast<int>(current_render_distance))
        ))) {
            dirty_chunk = voxel_map_.pop_dirty_chunk();
            continue;
        }

        // if (dirty_chunk.chunk_pos != glm::ivec3(0)) {
        //     dirty_chunk = voxel_map_.pop_dirty_chunk();
        //     continue;
        // }

        Log::info("Dirty chunk {}, {}, {}", dirty_chunk.chunk_pos.x, dirty_chunk.chunk_pos.y, dirty_chunk.chunk_pos.z);

        glm::ivec3 grid_pos = wrapped_mod(dirty_chunk.chunk_pos, static_cast<int>(current_grid_length));
        std::uint32_t chunk_index = to_index_cube(grid_pos, current_grid_length, grid_length_squared);

        // FIXME: chunk is lost to the void
        if (!write_chunk(*dirty_chunk.chunk, chunk_index, region)) break;
        dirty_chunk = voxel_map_.pop_dirty_chunk();
    }
}

void ChunkLoader::write_pending_chunks(UploadRegion& region) {
    // unsigned grid_length_squared = current_grid_length * current_grid_length;
    // Chunk chunk;
    // for (unsigned i = 0; i < Chunk::num_bricks; i++) {
    //     chunk.at(i);
    // }

    while (!pending_requests.empty()) {
        std::uint32_t index = pending_requests.back().index;

        glm::ivec3 grid_pos = to_pos(index, current_grid_length);
        glm::ivec3 offset = get_wrapped_offset(grid_pos, camera_grid_pos, static_cast<int>(current_grid_length));

        glm::ivec3 chunk_pos = camera_chunk_pos + offset;

        Chunk& chunk = voxel_map_.get_chunk(chunk_pos);

        // Log::info("Writing chunk ({}, {}, {}) to index {}", chunk_pos.x, chunk_pos.y, chunk_pos.z, index);
        //
        if (!write_chunk(chunk, index, region)) {
            break;
        }
        pending_requests.pop_back();
    }
}

bool ChunkLoader::write_chunk(Chunk& chunk, std::uint32_t chunk_index, UploadRegion& region) {

    const unsigned chunk_count = region.chunk_info_end - region.chunk_info_begin;
    if (chunk_count >= max_requests_per_frame) return false;

    // Log::info("Writing to index {}", chunk_index);

    ChunkUpdateInfo info;

    // unsigned dist = static_cast<unsigned>(glm::length2(pos - camera_chunk_pos));
    info.lod = 0; // get_lod_level(dist);
    std::uint64_t mask = chunk.get_mask();

    unsigned brick_stride = get_brick_stride(info.lod);
    unsigned brick_count = static_cast<unsigned>(std::popcount(mask));
    unsigned byte_count = brick_stride * brick_count;
    unsigned aligned_byte_count = align_up(byte_count, 4);

    std::uint32_t voxel_offset = region.voxel_end - region.voxel_begin;

    if (voxel_offset + aligned_byte_count > max_voxels_per_frame) return false;

    assert(voxel_offset % 4 == 0);

    info.chunk_index = chunk_index;
    info.loaded = 1;
    info.requested = 0;

    // voxels are addressed as uint
    info.voxel_base_pointer = voxel_offset >> 2;

    std::memcpy(info.brick_mask, &mask, sizeof(mask));

    chunk.insert(
        region.voxel_end, info.lod, mask
    );
    region.voxel_end = region.voxel_begin + voxel_offset + aligned_byte_count;

    std::uint32_t base_pointer = voxel_allocator.get_base(chunk_index, byte_count);
    assert(base_pointer < (1ULL << 28));

    info.base_pointer = base_pointer;

    *region.chunk_info_end++ = info;

    return true;
}



void ChunkLoader::sync_upload_buffers() {
    bool uploaded = false;
    for (unsigned i = 0; i < buffer_regions; i++) {
        UploadRegion& region = upload_regions[i];

        if (region.ready_for_writing ||
            !region.writing_fence.finished()) continue;

        if (region.grid_length != current_grid_length) {

            region.ready_for_writing = true;
            continue;
        }

        std::uint32_t chunk_count = region.chunk_info_end - region.chunk_info_begin;
        std::uint32_t voxel_count = region.voxel_end - region.voxel_begin;

        // Log::info("Region {} has finished writing: Updating {} chunks and {} voxels", i, chunk_count, voxel_count);

        if (chunk_count == 0) continue;

        if (!uploaded) {
            upload_shader.use();
            uploaded = true;
        }

        upload_chunk_buffer.bind_buffer_range(
            5,
            sizeof(UploadChunkBufferFragment) * i,
            chunk_count * sizeof(ChunkUpdateInfo)
        );
        upload_voxel_buffer.bind_buffer_range(
            6,
            sizeof(UploadVoxelBufferFragment) * i,
            std::max(voxel_count, 4u)
        );

        upload_shader.set_uniform("upload_count", chunk_count);
        glDispatchCompute(
            (chunk_count + 63) / 64, 1, 1
        );

        region.uploading_fence.create();
    }

    if (!uploaded) {
        glMemoryBarrier(
            GL_SHADER_STORAGE_BARRIER_BIT
        );
    }
}
