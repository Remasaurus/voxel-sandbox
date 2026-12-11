#include <cstdint>
#include "../voxel/VoxelMap.h"
#include "GpuAllocator.h"
#include "Buffer.h"
#include "Shader.h"
#include "Camera.h"
#include "../Stats.h"

struct Fence {
    void* sync = nullptr;

    void wait();
    bool finished();
    void create();
};


class ChunkLoader {
public:
    ChunkLoader(VoxelMap& voxel_map);

    void load_chunks(const Camera& camera);

    bool bind_request_buffer();

    void request_buffer_finished();

    struct Stats {
        Duration process_completed;
        Duration fill_upload;
        Duration sync_upload;
    } stats;

    static constexpr unsigned max_requests_per_frame = 32768;

    // average 32 bricks + average 256 voxel per brick
    // static constexpr unsigned max_voxels_per_frame = 32768 * 32 * 256; 
    static constexpr unsigned max_voxels_per_frame = max_requests_per_frame * 512; 

private:
    VoxelMap& voxel_map_;

    unsigned current_render_distance;
    unsigned current_grid_length;
    glm::ivec3 camera_grid_pos;
    glm::ivec3 camera_chunk_pos;
    glm::ivec3 previous_camera_chunk_pos;

    bool first_frame = true;

    glm::ivec3 waiting_for;

    void process_completed_requests();
    void fill_upload_buffers();
    void sync_upload_buffers();
    void unload();

    unsigned request_buffer_stride;

    Buffer request_buffer;
    Buffer upload_voxel_buffer;
    Buffer upload_chunk_buffer;

    GpuAllocator voxel_allocator;

    Shader upload_shader;
    Shader unload_shader;

    unsigned current_buffer_region = 0;

    static constexpr unsigned buffer_regions = 3;

    // request
    struct Request {
        unsigned index;
    };
    std::vector<Request> pending_requests;

    struct RequestBufferFragment {
        std::uint32_t request_count;
        Request requests[max_requests_per_frame];
        std::uint32_t padding[3];
    };

    struct RequestRegion {
        unsigned grid_length;
        RequestBufferFragment* buf;

        Fence writing_fence;
        bool ready_for_writing;
    };
    std::array<RequestRegion, buffer_regions> request_regions;

    // upload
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

    struct UploadChunkBufferFragment {
        ChunkUpdateInfo chunk_update_info[max_requests_per_frame];
    };
    struct UploadVoxelBufferFragment {
        Voxel voxels[max_voxels_per_frame];
    };


    struct UploadRegion {
        ChunkUpdateInfo* chunk_info_begin;
        ChunkUpdateInfo* chunk_info_end;

        Voxel* voxel_begin;
        Voxel* voxel_end;

        Fence writing_fence;
        Fence uploading_fence;

        bool ready_for_writing;
        std::uint32_t grid_length;
        glm::ivec3 camera_pos;
    };

    std::array<UploadRegion, buffer_regions> upload_regions;

    void process_request_region(unsigned index);

    void process_dirty_chunks(UploadRegion& region);
    void write_pending_chunks(UploadRegion& region);

    bool write_chunk(Chunk& chunk, std::uint32_t chunk_index, UploadRegion& region);
};
