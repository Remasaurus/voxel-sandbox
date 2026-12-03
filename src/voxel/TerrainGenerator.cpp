#include "TerrainGenerator.h"
#include "VoxFileParser.h"
#include "VoxelMap.h"
#include <algorithm>
#include <glm/ext/vector_int3.hpp>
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

//void TerrainGenerator::spawn_structures(Chunk *chunk, const glm::ivec3& pos) const {
//    const auto& model = vox_models[0];
//    if(model.voxels.empty()) {
//        return;
//    }
//
//}
//
//TerrainGenerator::TerrainGenerator() {
//    std::array<Voxel, 256> voxel_palette{};
//    voxel_palette.fill(dirt);
//    std::filesystem::path file_path = "../VoxFiles/test.vox";
//
//    auto parsed_vox_model = parse_vox_file(file_path, voxel_palette);
//    if(parsed_vox_model) {
//        vox_models[0] = std::move(*parsed_vox_model);
//    }
//}

Chunk TerrainGenerator::get_chunk(const glm::ivec3& pos) {
    glm::ivec3 min_brick_pos = pos << ChunkIndexer::shift;
    Chunk chunk;
    for (int z = 0; z < ChunkIndexer::max_length; z++) {
        for (int y = 0; y < ChunkIndexer::max_length; y++) {
            for (int x = 0; x < ChunkIndexer::max_length; x++) {
                const glm::ivec3 current_pos{x,y,z};
                const glm::ivec3 brick_pos = min_brick_pos | current_pos;
                const glm::ivec3 voxel_min = brick_pos << BrickIndexer::shift;
                if(voxel_min.y >= ground_y) continue;
                const uint index = ChunkIndexer::to_index(current_pos);
                fill_brick(&chunk.at(index), brick_pos);
            }
        }
    }
    // second pass to fill it with vox models
//    spawn_structures(&chunk, pos);
    return chunk;
}

void TerrainGenerator::fill_ground(Brick *brick, const glm::ivec3& voxel_min) const {
    glm::ivec3 voxel_max = voxel_min | BrickIndexer::mask;

    if(voxel_max.y < ground_y) {
        brick->voxels.fill(dirt);
        return;
    }

    brick->voxels.fill(air);
    for (int z = voxel_min.z; z <= voxel_max.z; z++)
        for (int y = voxel_min.y; (y <= voxel_max.y) && (y < ground_y); y++) {
            for (int x = voxel_min.x; x <= voxel_max.x; x++) {
                brick->voxels[BrickIndexer::to_index(x, y, z)] = dirt;
            }
        }
}

void TerrainGenerator::fill_brick(Brick *brick, const glm::ivec3& pos) const {
    glm::ivec3 voxel_min = pos << BrickIndexer::shift;
    if(voxel_min.y >= ground_y) {
        return;
    }
    fill_ground(brick, voxel_min);
}

