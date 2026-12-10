#pragma once

#include <cstdint>
#include <array>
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

    bool is_air_at(const glm::ivec3 &target) const;
    bool try_move(const glm::ivec3 &direction);
};

class VoxelSimulator {
public:
    explicit VoxelSimulator(VoxelMap &voxel_map);

    void update();

    void mark_active(
        Chunk &chunk, unsigned brick_index, const glm::ivec3 &brick_pos
    );

private:
    void simulate(VoxelContext &ctx);
    void simulate_solid(VoxelContext &ctx);
    void simulate_powder(VoxelContext &ctx);
    void simulate_liquid(VoxelContext &ctx);
    void simulate_gas(VoxelContext &ctx);

    template <std::size_t N>
    bool try_directions(
        VoxelContext &ctx, const std::array<glm::ivec3, N> &directions
    );

    static std::uint32_t direction_offset(
        const glm::ivec3 &pos, std::uint64_t tick, std::uint32_t count
    );

    bool simulating = false;
    std::uint64_t tick = 0;

    VoxelMap &voxel_map;

    struct ActiveBrick {
        Chunk &chunk;
        unsigned brick_index;
        glm::ivec3 brick_pos;
    };

    std::vector<ActiveBrick> active_bricks;
    std::vector<ActiveBrick> next_active_bricks;
};