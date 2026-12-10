#include "VoxelMap.h"
#include <algorithm>
#include <glm/gtx/norm.hpp>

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

// faster than std::ceil(x / n) * n;
unsigned int align_up(unsigned x, unsigned align) {
    unsigned mask = align - 1;
    return (x + mask) & ~mask;
}

glm::ivec3 to_pos(unsigned index, unsigned length) {
    unsigned x = index % length;
    unsigned y = (index / length) % length;
    unsigned z = index / (length * length);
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

void VoxelMap::update() {
    simulator.update();
}

VoxelMap::VoxelMap(TerrainGenerator& generator)
    : terrain_generator(generator),
      simulator(*this) {}

Brick &Chunk::at(std::uint8_t index) {
    std::uint8_t slot = brick_indices[index];

    if (slot != invalid_index) {
        return bricks[slot];
    }

    brick_indices[index] = bricks.size();
    return bricks.emplace_back();
}

bool Chunk::exists(std::uint8_t index) {
    return brick_indices[index] != invalid_index;
}

bool Brick::is_empty() {
    for (unsigned i = 0; i < num_voxels; i++) {
        if (!voxels[i].is_air()) {
            return false;
        }
    }
    return true;
}

Chunk::Chunk() {
    brick_indices.fill(invalid_index);
    bricks.reserve(num_bricks);
}

Chunk &VoxelMap::get_chunk(const glm::ivec3 &pos) {
    auto result = chunks.find(pos);
    if (result != chunks.end()) {
        return result->second;
    }
    return chunks.insert({pos, terrain_generator.get_chunk(pos)}).first->second;
}

Chunk *VoxelMap::get_chunk_no_create(const glm::ivec3 &pos) {
    auto result = chunks.find(pos);
    if (result != chunks.end()) {
        return &result->second;
    }
    return nullptr;
}




Brick &VoxelMap::get_brick(const glm::ivec3 &pos) {
    Chunk &chunk = get_chunk(pos >> ChunkIndexer::shift);
    return chunk.at(ChunkIndexer::to_index(pos));
}

Voxel VoxelMap::get(const glm::ivec3 &pos) {
    Brick &brick = get_brick(pos >> BrickIndexer::shift);
    return brick.voxels[BrickIndexer::to_index(pos)];
}

void VoxelMap::set(const glm::ivec3 &pos, Voxel voxel) {
    Brick &brick = get_brick(pos >> BrickIndexer::shift);
    brick.voxels[BrickIndexer::to_index(pos)] = voxel;
}

int VoxelMap::step_level(const glm::ivec3 &pos) {
    int k = ChunkIndexer::shift + BrickIndexer::shift;
    auto result = chunks.find(pos >> k);

    if (result == chunks.end()) {
        return k;
    }

    k = BrickIndexer::shift;
    unsigned index = ChunkIndexer::to_index(pos >> k);
    if (!result->second.exists(index)) {
        return k;
    }

    Brick &brick = result->second.at(index);

    return brick.voxels[BrickIndexer::to_index(pos)].is_air() ? 0 : -1;
}

std::optional<HitResult>
    VoxelMap::raycast(glm::dvec3 origin, glm::dvec3 dir, double max_distance) {

    // Let pos be current voxel position of ray
    // if pos is x than ray_i in [ pos_i, pos_i + 1),
    // so next voxel boundary is pos + step.
    //
    // Ray is given by P(t) = origin + t * dir
    //
    // target = pos + step
    // Find ts such that P(ts_i)_i = target_i.
    // origin_i + ts_i * dir_i = target_i
    // ts_i = (target_i - origin_i) / dir_i
    // ts = (target - origin) / dir
    //
    // Grab smallest t = min(ts_1, ...)
    //
    // P(t) is now exactly at boundary of new voxel
    // For floating point error we add 0.0001, so it crosses the boundary
    //
    // hit_pos = P(t) = origin + t * dir
    // pos = floor(hit_pos)
    //
    // Optimizations:
    // - ts = (target - origin) / dir = pos / dir + step / dir - origin / dir.
    //   We can precompute (step - origin) / dir = t_start.
    //   Now ts = pos / dir + t_start
    //
    // - Multiplication is faster than division, so precompute inv_dir = 1/dir

    glm::dvec3 inv_dir = 1.0 / dir;
    glm::ivec3 pos = glm::floor(origin);
    glm::dvec3 t_start = (glm::step(0.0, dir) - origin) * inv_dir;

    double max_distance_sq = max_distance * max_distance;
    double t_max = max_distance / glm::length(dir);

    bool within_distance = true;
    while (within_distance) {
        glm::dvec3 ts;
        ts.x = dir.x == 0.0 ? std::numeric_limits<double>::infinity()
                            : t_start.x + pos.x * inv_dir.x;
        ts.y = dir.y == 0.0 ? std::numeric_limits<double>::infinity()
                            : t_start.y + pos.y * inv_dir.y;
        ts.z = dir.z == 0.0 ? std::numeric_limits<double>::infinity()
                            : t_start.z + pos.z * inv_dir.z;

        double t = std::min({ts.x, ts.y, ts.z}) + 0.0001;

        if (t > t_max) {
            within_distance = false;
            t = t_max;
        }

        glm::dvec3 hit_pos = origin + t * dir;
        pos = glm::floor(hit_pos);

        int k = step_level(pos);
        if (k < 0) {
            // 1 means side is hit by the ray.
            glm::bvec3 side_mask = glm::greaterThanEqual(glm::dvec3(t), ts);

            return HitResult{
                .pos = pos,
                .uv = glm::fract(
                    glm::mix(
                        glm::vec2(hit_pos.x, hit_pos.z), glm::vec2(hit_pos.y),
                        glm::vec2(side_mask.x, side_mask.z)
                    )
                ),
                .normal = glm::mix(glm::dvec3(0), -glm::sign(dir), side_mask),
            };
        }

        int m = (1 << k) - 1;
        pos.x = dir.x < 0 ? (pos.x & ~m) : (pos.x | m);
        pos.y = dir.y < 0 ? (pos.y & ~m) : (pos.y | m);
        pos.z = dir.z < 0 ? (pos.z & ~m) : (pos.z | m);
    }

    return std::nullopt;
}
