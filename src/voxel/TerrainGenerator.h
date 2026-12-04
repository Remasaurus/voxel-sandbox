#pragma once

#include <glm/ext/vector_int3.hpp>
#include <random>
#include "../voxel/VoxFileParser.h"

class Brick;
class Chunk;

class TerrainGenerator {
public:
    TerrainGenerator();

    //Brick get_brick(const glm::ivec3& pos);
    Chunk get_chunk(const glm::ivec3& pos);

private:
    //static constexpr int ground_y = 0;
    void fill_ground(Brick *brick, const glm::ivec3& voxel_max, int height) const;
    void fill_brick(Brick  *brick, const glm::ivec3& pos, int height) const;
    void spawn_structures(Chunk *chunk, const glm::ivec3& pos) const;
    void stamp_model(Chunk *chunk, const glm::ivec3 *chunk_pos, const VoxModel *model,const glm::ivec3 *spawn_point) const;
    std::mt19937 place_rng(int x, int z) const;

    static constexpr size_t n_diff_models = 2;
    std::array<VoxModel, n_diff_models> vox_models;
};
