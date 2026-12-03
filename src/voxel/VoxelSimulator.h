#pragma once

#include <glm/glm.hpp>
#include "Voxel.h"

class VoxelMap;
class Chunk;
class Brick;

struct VoxelContext {
    VoxelMap& voxel_map;
    Voxel& voxel;
    glm::ivec3 pos;

    bool try_move(glm::ivec3 direction);

    // bool try_move_down();
    // bool try_move_down_left();
    // bool try_move_down_right();
    // bool try_move_down_forward();
    // bool try_move_down_backward();
};

class VoxelSimulator {
public:
    VoxelSimulator(VoxelMap& voxel_map);
    void update();
    void mark_active(Chunk& chunk, unsigned brick_index, const glm::ivec3& brick_pos);

private:
    void simulate(VoxelContext& ctx);
    void simulate_powder(VoxelContext& ctx);
    void simulate_liquid(VoxelContext& ctx);
    void simulate_gas(VoxelContext& ctx);

    bool simulating = true;

    VoxelMap& voxel_map;

    struct ActiveBrick {
        Chunk& chunk;
        unsigned brick_index;
        glm::ivec3 brick_pos;
    };

    std::vector<ActiveBrick> active_bricks;
    std::vector<ActiveBrick> next_active_bricks;
};
