#pragma once

// VoxelMap is based on the BrickMap: https://studenttheses.uu.nl/handle/20.500.12932/20460
//
// Inspirations:
// - Comparison different structures: https://github.com/dubiousconst282/VoxelRT/tree/alt-renderers
// - Brickmap implementation: https://github.com/stijnherfst/BrickMap/tree/master

#include <concepts>
#include <cstdint>
#include <glm/glm.hpp>
#include <iterator>
#define GLM_ENABLE_EXPERIMENTAL // Needed for hashing glm::ivec3
#include <glm/gtx/hash.hpp>
#include <optional>
#include <vector>
#include <array>
#include <bitset>

#include "TerrainGenerator.h"
#include "Voxel.h"
#include "VoxelSimulator.h"


constexpr std::uint32_t to_index(glm::ivec3 pos, unsigned width, unsigned height) {
    return static_cast<unsigned>(pos.x) +
        static_cast<unsigned>(pos.y) * width +
        static_cast<unsigned>(pos.z) * width * height;
}

constexpr std::uint32_t to_index_cube(glm::ivec3 pos, unsigned length, unsigned length_squared) {
    return static_cast<unsigned>(pos.x) +
        static_cast<unsigned>(pos.y) * length +
        static_cast<unsigned>(pos.z) * length_squared;
}

unsigned get_brick_stride(unsigned lod);
glm::ivec3 get_wrapped_offset(glm::ivec3 grid_pos, glm::ivec3 camera_grid_pos, int grid_length);
glm::ivec3 to_pos(unsigned index, unsigned length);
std::uint32_t get_lod_level(unsigned distance);
unsigned int align_up(unsigned x, unsigned align);
glm::ivec3 wrapped_mod(glm::ivec3 v, int i);

template <size_t Shift>
struct BitIndexer {

    static constexpr int shift = Shift;
    static constexpr int mask = (1 << shift) - 1;
    static constexpr int max_length = 1 << shift;
    static constexpr int max_area = max_length * max_length;
    static constexpr int max_volume = max_area * max_length;

    template<typename T>
    static constexpr unsigned to_index(T x, T y, T z) {
        // x + y * max_length + z * max_area but with correct bitshifting
        return static_cast<unsigned>((x & mask) | ((y & mask) << shift) | ((z & mask) << shift * 2));
    }

    template<typename T>
    static constexpr unsigned to_index(glm::vec<3, T> vec) {
        return BitIndexer::to_index(vec.x, vec.y, vec.z);
    }

    static constexpr glm::ivec3 to_pos(unsigned index) {
        int x = index & mask;
        int y = (index >> shift) & mask;
        int z = (index >> shift * 2) & mask;
        return {x, y, z};
    }

};

using BrickIndexer = BitIndexer<3>;
using ChunkIndexer = BitIndexer<2>;

static_assert(BrickIndexer::to_index(-17, 0, 0) == 7);
static_assert(BrickIndexer::to_index(-16, 0, 0) == 0);
static_assert(BrickIndexer::to_index(-15, 0, 0) == 1);

static_assert(BrickIndexer::to_index(7, 0, 0) == 7);
static_assert(BrickIndexer::to_index(8, 0, 0) == 0);
static_assert(BrickIndexer::to_index(9, 0, 0) == 1);


constexpr glm::ivec3 voxel_to_chunk_pos(glm::vec3 voxel_pos) {
    return glm::ivec3(glm::floor(voxel_pos)) >> (ChunkIndexer::shift + BrickIndexer::shift);
}

// Brick is a 8x8x8 set of voxels
class Brick {
public:
    static constexpr std::uint16_t num_voxels = BrickIndexer::max_volume;
    bool active = false;
    bool is_empty();
    std::array<Voxel, num_voxels> voxels;

    // std::bitset<num_voxels> active;
    std::bitset<num_voxels> updated;
};

class Chunk {
public:
    Chunk();

    static constexpr std::uint8_t num_bricks = ChunkIndexer::max_volume;
    Brick &at(std::uint8_t index);
    bool exists(std::uint8_t index);

    std::uint64_t get_mask() {
        std::uint64_t mask = 0;
        for (unsigned i = 0; i < num_bricks; i++) {
            std::uint8_t index = brick_indices.at(i);
            if (index == invalid_index) continue;
            if (bricks[index].is_empty()) continue;

            mask |= 1ULL << i;
        }

        return mask;
    }

    void insert(std::output_iterator<Voxel> auto it, unsigned lod, std::uint64_t mask) {
        assert(lod < 4);

        unsigned stride = 1 << lod;

        for (unsigned i = 0; i < num_bricks; i++) {
            if ((mask & (1ULL << i)) == 0) continue;

            Brick& brick = at(i);

            for (unsigned z = 0; z < BrickIndexer::max_length; z += stride) {
                for (unsigned y = 0; y < BrickIndexer::max_length; y += stride) {
                    for (unsigned x = 0; x < BrickIndexer::max_length; x += stride) {
                        unsigned j = BrickIndexer::to_index(x, y, z);
                        *it++ = brick.voxels[j];
                    }
                }
            }
        }

    }

    bool dirty = false;

private:
    static constexpr std::uint8_t invalid_index = 255; 
    std::vector<Brick> bricks;
    std::array<uint8_t, num_bricks> brick_indices;
};

struct HitResult {
    glm::ivec3 pos;
    glm::vec2 uv;
    glm::vec3 normal;
};

class VoxelMap {
public:
    VoxelMap(TerrainGenerator& generator);

    Chunk* get_chunk_no_create(const glm::ivec3 &pos);

    Chunk &get_chunk(const glm::ivec3 &pos);
    Brick &get_brick(const glm::ivec3 &pos);
    Voxel get(const glm::ivec3 &pos);

    void set(const glm::ivec3 &pos, Voxel voxel);

    void mark_brick_active(Chunk& chunk, unsigned brick_index, glm::ivec3 brick_pos) {
        simulator.mark_active(chunk, brick_index, brick_pos);
        if (!chunk.dirty) {
            chunk.dirty = true;
            dirty_chunks.emplace_back(&chunk, brick_pos >> ChunkIndexer::shift);
        }
    }

    std::optional<HitResult>
        raycast(glm::dvec3 origin, glm::dvec3 dir, double max_distance);


    struct DirtyChunk {
        Chunk* chunk = nullptr;
        glm::ivec3 chunk_pos;
    };


    DirtyChunk get_dirty_chunk() {
        if (dirty_chunks.empty()) return {};

        auto dirty_chunk = dirty_chunks.back();

        return dirty_chunk;
    }

    void pop_dirty() {
        auto dirty_chunk = dirty_chunks.back();
        dirty_chunk.chunk->dirty = false;
        dirty_chunks.pop_back();
    }


    void update();

    template<std::invocable<glm::ivec3&, Voxel&> Fn, std::invocable<glm::ivec3&, Voxel&> Filter>
    void dispatch(glm::ivec3 min, glm::ivec3 max, Filter&& filter, Fn&& visit) {

        glm::ivec3 brick_min = min >> BrickIndexer::shift;
        glm::ivec3 brick_max = max >> BrickIndexer::shift;

        glm::ivec3 chunk_min = brick_min >> ChunkIndexer::shift;
        glm::ivec3 chunk_max = brick_max >> ChunkIndexer::shift;


        for (int chunk_z = chunk_min.z; chunk_z <= chunk_max.z; chunk_z++) {
            for (int chunk_y = chunk_min.y; chunk_y <= chunk_max.y; chunk_y++) {
                for (int chunk_x = chunk_min.x; chunk_x <= chunk_max.x; chunk_x++) {
                    glm::ivec3 chunk_pos = {chunk_x, chunk_y, chunk_z};

                    glm::ivec3 chunk_brick_min = chunk_pos << ChunkIndexer::shift;
                    glm::ivec3 chunk_brick_max = chunk_brick_min | ChunkIndexer::mask;

                    const glm::ivec3 first_brick{
                        std::max(brick_min.x, chunk_brick_min.x),
                        std::max(brick_min.y, chunk_brick_min.y),
                        std::max(brick_min.z, chunk_brick_min.z),
                    };

                    const glm::ivec3 last_brick{
                        std::min(brick_max.x, chunk_brick_max.x),
                        std::min(brick_max.y, chunk_brick_max.y),
                        std::min(brick_max.z, chunk_brick_max.z),
                    };

                    Chunk& chunk = get_chunk(chunk_pos);

                    for (int brick_z = first_brick.z; brick_z <= last_brick.z; brick_z++) {
                        for (int brick_y = first_brick.y; brick_y <= last_brick.y; brick_y++) {
                            for (int brick_x = first_brick.x; brick_x <= last_brick.x; brick_x++) {

                                glm::ivec3 brick_pos = { brick_x, brick_y, brick_z };

                                glm::ivec3 voxel_min = brick_pos << BrickIndexer::shift;
                                glm::ivec3 voxel_max = voxel_min | BrickIndexer::mask;

                                glm::ivec3 first_voxel{
                                    std::max(min.x, voxel_min.x),
                                    std::max(min.y, voxel_min.y),
                                    std::max(min.z, voxel_min.z),
                                };

                                glm::ivec3 last_voxel{
                                    std::min(max.x, voxel_max.x),
                                    std::min(max.y, voxel_max.y),
                                    std::min(max.z, voxel_max.z)
                                };

                                unsigned brick_index = ChunkIndexer::to_index(brick_pos);
                                Brick& brick = chunk.at(brick_index);


                                for (int z = first_voxel.z; z <= last_voxel.z; z++) {
                                    for (int y = first_voxel.y; y <= last_voxel.y; y++) {
                                        for (int x = first_voxel.x; x <= last_voxel.x; x++) {
                                            unsigned index = BrickIndexer::to_index(x, y, z);

                                            if (!std::invoke(filter, glm::ivec3(x, y, z), brick.voxels[index])) continue;

                                            std::invoke(visit, glm::ivec3(x, y, z), brick.voxels[index]);
                                            mark_brick_active(chunk, brick_index, brick_pos);
                                            // brick.active.set(index);
                                        }
                                    }
                                }

                            }
                        }
                    }


                }
            }
        }
    }

private:
    std::unordered_map<glm::ivec3, Chunk> chunks;

    TerrainGenerator& terrain_generator;

    std::vector<DirtyChunk> dirty_chunks;

    VoxelSimulator simulator;

    int step_level(const glm::ivec3 &pos);
};
