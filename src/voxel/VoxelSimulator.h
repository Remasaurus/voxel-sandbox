#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

#include "Voxel.h"

class VoxelMap;
class Chunk;
class Brick;

struct VoxelContext {
    VoxelMap &voxel_map;
    Voxel &voxel;
    glm::ivec3 pos;

    Voxel &voxel_at(const glm::ivec3 &target) const;
    bool try_move(const glm::ivec3 &direction);
    bool try_move_sideways(const glm::ivec3 &direction);
};

class VoxelSimulator {
public:
    explicit VoxelSimulator(VoxelMap &voxel_map);

    void update();

    void mark_active(
        Chunk &chunk, unsigned brick_index, const glm::ivec3 &brick_pos
    );

    void mark_position_active(const glm::ivec3 &pos);

private:
    void simulate(VoxelContext &ctx);
    // powders
    void simulate_ash(VoxelContext &ctx);
    void simulate_powder(VoxelContext &ctx);
    // liquids
    void simulate_liquid(VoxelContext &ctx);
    void simulate_lava(VoxelContext &ctx);
    // gasses
    void simulate_fire(VoxelContext &ctx);
    void simulate_gas(VoxelContext &ctx);

    std::uint32_t get_voxel_hash(const VoxelContext &ctx);
    template <std::size_t N>
    bool try_directions(
        VoxelContext &ctx, const std::array<glm::ivec3, N> &directions
    );
    bool try_sideways_directions(VoxelContext &ctx, const std::uint32_t offset);

    bool simulating = false;
    size_t tick = 0;

    VoxelMap &voxel_map;

    struct ActiveBrick {
        Chunk &chunk;
        unsigned brick_index;
        glm::ivec3 brick_pos;
    };

    std::vector<ActiveBrick> active_bricks;
    std::vector<ActiveBrick> next_active_bricks;
};