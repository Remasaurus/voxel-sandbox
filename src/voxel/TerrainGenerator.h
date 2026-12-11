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
    struct HeightRange{
        int min_height;
        int max_height;
    };

    //static constexpr int ground_y = 0;
    void fill_brick(Brick  *brick, const glm::ivec3& pos, const std::vector<float>& height_map, const HeightRange& range, const glm::ivec3& min_chunk_vox) const;
    void spawn_structures(Chunk *chunk, const glm::ivec3& pos) const;
    void stamp_model(Chunk *chunk, const glm::ivec3 *chunk_pos, const VoxModel *model,const glm::ivec3 *spawn_point) const;
    std::mt19937 place_rng(int x, int z) const;
    std::vector<float> generate_height_map(int chunk_pos_x, int chunk_pos_z) const;



    int convert_noise_to_height(float value) const;
    std::vector<HeightRange> get_height_range_brick(const std::vector<float>& height_map);
    int height_at(int x, int z) const;

    static constexpr size_t n_diff_models = 2;
    static constexpr uint32_t seed = 69420;
    std::array<VoxModel, n_diff_models> vox_models;



};
