#include "TerrainGenerator.h"
#include "VoxFileParser.h"
#include "VoxelMap.h"
#include <algorithm>
#include <glm/ext/vector_int3.hpp>
#include <random>
#include <sys/types.h>

//Brick TerrainGenerator::get_brick(const glm::ivec3& pos) {
//    glm::ivec3 voxel_min = pos << BrickIndexer::shift;
//    Brick output_brick;
//    if(voxel_min.y >= ground_y) {
//        output_brick.voxels.fill(air);
//    } else {
//        fill_ground(&output_brick, voxel_min);
//    }
//
//    return output_brick;
//}

// pos is the position of chunk in the world
// to go to vox position i need to 
// chunk.at maakt een brick
// check if brick is empty and do no brickref chunk.at

std::mt19937 TerrainGenerator::place_rng(int x, int z) {
    auto seed = std::seed_seq{69420u, static_cast<uint32_t>(x),static_cast<uint32_t>(z)};
    return std::mt19937(seed);
}

void TerrainGenerator::spawn_structures(Chunk *chunk, const glm::ivec3& pos) const {
    const auto& model = vox_models[0];
    if(model.voxels.empty()) {
        return;
    }
    const auto vox_per_chunk = BrickIndexer::max_length * ChunkIndexer::max_length;
    const int n_of_chunks_reached_z = model.dimensions.z + (vox_per_chunk-1) / vox_per_chunk;
    const int n_of_chunks_reached_x = model.dimensions.x + (vox_per_chunk-1) / vox_per_chunk;

    // we check chunks that could have spawned a model that ends party up in this one
    for(int z = pos.z - n_of_chunks_reached_z; z<=pos.z; z++){
        for(int x = pos.x - n_of_chunks_reached_x; x<=pos.x; x++){
        }
    }

}

TerrainGenerator::TerrainGenerator() {
    std::array<Voxel, 256> voxel_palette{};
    voxel_palette.fill(dirt);
    std::filesystem::path file_path = "../VoxFiles/test.vox";

    auto parsed_vox_model = parse_vox_file(file_path, voxel_palette);
    if(parsed_vox_model) {
        vox_models[0] = std::move(*parsed_vox_model);
    }
}

Chunk TerrainGenerator::get_chunk(const glm::ivec3& pos) {
    glm::ivec3 min_brick_pos = pos << ChunkIndexer::shift;
    Chunk chunk;
    auto rng = place_rng(pos.x, pos.z);
    std::uniform_int_distribution<int> hd(0,16);
    const int height = hd(rng);
    //const int height = 0;

    for (int z = 0; z < ChunkIndexer::max_length; z++) {
        for (int y = 0; y < ChunkIndexer::max_length; y++) {
            for (int x = 0; x < ChunkIndexer::max_length; x++) {
                const glm::ivec3 current_pos{x,y,z};
                const glm::ivec3 brick_pos = min_brick_pos | current_pos;
                const glm::ivec3 voxel_min = brick_pos << BrickIndexer::shift;
                if(voxel_min.y >= height) continue;
                const uint index = ChunkIndexer::to_index(current_pos);
                fill_ground(&chunk.at(index), brick_pos, height);
            }
        }
    }
    // second pass to fill it with vox models
    spawn_structures(&chunk, pos);
    return chunk;
}

void TerrainGenerator::fill_ground(Brick *brick, const glm::ivec3& voxel_min, int height) const {
    glm::ivec3 voxel_max = voxel_min | BrickIndexer::mask;

    if(voxel_max.y < height) {
        brick->voxels.fill(dirt);
        return;
    }

    brick->voxels.fill(air);
    for (int z = voxel_min.z; z <= voxel_max.z; z++)
        for (int y = voxel_min.y; y <= voxel_max.y; y++) {
            if(y >= height) break;
            for (int x = voxel_min.x; x <= voxel_max.x; x++) {
                brick->voxels[BrickIndexer::to_index(x, y, z)] = dirt;
            }
        }
}

void TerrainGenerator::fill_brick(Brick *brick, const glm::ivec3& pos, int height) const {
    glm::ivec3 voxel_min = pos << BrickIndexer::shift;
    if(voxel_min.y >= height) {
        return;
    }
    fill_ground(brick, voxel_min, height);
}

