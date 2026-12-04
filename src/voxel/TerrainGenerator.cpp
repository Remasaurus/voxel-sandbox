#include "TerrainGenerator.h"
#include "VoxFileParser.h"
#include "Voxel.h"
#include "VoxelMap.h"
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

std::mt19937 TerrainGenerator::place_rng(int x, int z) const{
                              //nice
    auto seed = std::seed_seq{69420u, static_cast<uint32_t>(x),static_cast<uint32_t>(z)};
    return std::mt19937(seed);
}

void TerrainGenerator::stamp_model(Chunk *chunk, const glm::ivec3 *chunk_pos, const VoxModel *model, const glm::ivec3 *spawn_point) const {
    constexpr int n_voxels_brick = BrickIndexer::max_length;
    constexpr int n_voxels_chunk = ChunkIndexer::max_length * n_voxels_brick;

    glm::ivec3 min_brick_pos = *chunk_pos << ChunkIndexer::shift;

    const glm::ivec3 chunk_min_voxel_pos =  min_brick_pos << BrickIndexer::shift;
    const glm::ivec3 chunk_max_voxel_pos =  chunk_min_voxel_pos + (n_voxels_chunk - 1);
    
    const glm::ivec3 model_min_voxel_pos = *spawn_point;
    const glm::ivec3 model_max_voxel_pos = *spawn_point + (model->dimensions-1);

    // intersect of model and chunk
    const glm::ivec3 overlap_min = glm::max(chunk_min_voxel_pos, model_min_voxel_pos);
    const glm::ivec3 overlap_max = glm::min(chunk_max_voxel_pos, model_max_voxel_pos);

    // what bricks are overlapped in the chunk
    const glm::ivec3 first_brick = (overlap_min - chunk_min_voxel_pos) >> BrickIndexer::shift;
    const glm::ivec3 last_brick = (overlap_max - chunk_min_voxel_pos) >> BrickIndexer::shift;
    
    const unsigned model_width = static_cast<unsigned>(model->dimensions.x);
    const unsigned model_height = static_cast<unsigned>(model->dimensions.y);
    

    // loop over bricks
    for (int brck_z = first_brick.z; brck_z <= last_brick.z; brck_z++) {
        for (int brck_y = first_brick.y; brck_y <= last_brick.y; brck_y++) {
            for (int brck_x = first_brick.x; brck_x <= last_brick.x; brck_x++) {
                // for every brick overlapped place the part of the model that overlaps so check what part overlap and edit those voxels
                const glm::ivec3 cur_brck_pos{brck_x, brck_y, brck_z};
                const glm::ivec3 brick_min_voxel_pos = chunk_min_voxel_pos + (cur_brck_pos << BrickIndexer::shift);
                const glm::ivec3 brick_max_voxel_pos = brick_min_voxel_pos + (n_voxels_brick - 1); 
                const glm::ivec3 first_voxel = glm::max(overlap_min, brick_min_voxel_pos);
                const glm::ivec3 last_voxel = glm::min(overlap_max, brick_max_voxel_pos);

                Brick* brick = nullptr;

                for (int z = first_voxel.z; z <= last_voxel.z; z++) {
                    for (int y = first_voxel.y; y <= last_voxel.y; y++) {
                        size_t model_index = to_index((glm::ivec3{first_voxel.x,y,z} - *spawn_point), model_width, model_height);
                        for (int x = first_voxel.x; x <= last_voxel.x; x++) {
                            const Voxel& cur_model_voxel = model->voxels[model_index];
                            model_index++;
                            // if model is air we can skip
                            if(cur_model_voxel.material == Material::Air) continue;

                            // index into brick and place the voxel
                            if(!brick) {
                                const auto brick_index = ChunkIndexer::to_index(cur_brck_pos);
                                brick = &chunk->at(brick_index);
                            }

                            const glm::ivec3 rel_brick_pos = glm::ivec3{x,y,z} - chunk_min_voxel_pos;
                            brick->voxels[BrickIndexer::to_index(rel_brick_pos)] = cur_model_voxel;
                        }
                    }
                }
            }
        }
    }
}

void TerrainGenerator::spawn_structures(Chunk *chunk, const glm::ivec3& pos) const {
    const auto& model = vox_models[0];
    if(model.voxels.empty()) {
        return;
    }
    const auto vox_per_chunk = BrickIndexer::max_length * ChunkIndexer::max_length;
    const int n_of_chunks_reached_z = (model.dimensions.z + vox_per_chunk-1) / vox_per_chunk;
    const int n_of_chunks_reached_x = (model.dimensions.x + vox_per_chunk-1) / vox_per_chunk;
    std::uniform_int_distribution<int> height_distribution(0, 16);

    // we check chunks that could have spawned a model that ends party up in this one
    for(int z = pos.z - n_of_chunks_reached_z; z<=pos.z; z++){
        for(int x = pos.x - n_of_chunks_reached_x; x<=pos.x; x++){
            auto rng = place_rng(x, z);
            const int structure_ground_y = rng() % 16;

            if(rng() % (32) != 0) {
                continue;
            }

            size_t model_index = (rng()%100) < 80 ? 0 : 1;
            const auto& vox_model = vox_models[model_index];
            if(vox_model.voxels.empty()) continue;
            const glm::ivec3 spawn_point{
                x * vox_per_chunk + static_cast<int>(rng() % vox_per_chunk),
                structure_ground_y,
                z * vox_per_chunk + static_cast<int>(rng() % vox_per_chunk)
            };

            stamp_model(chunk, &pos, &vox_model, &spawn_point);
        }
    }
}

TerrainGenerator::TerrainGenerator() {
    std::array<Voxel, 256> voxel_palette{};
    voxel_palette.fill(dirt);
    voxel_palette[80] = wood;
    voxel_palette[161] = leaf;
    voxel_palette[162] = leaf;
    voxel_palette[163] = leaf;
    voxel_palette[163] = leaf;
    voxel_palette[163] = leaf;
    
    voxel_palette[251-1] = wood;
    voxel_palette[242-1] = sand;
    voxel_palette[234-1] = sand;
    voxel_palette[250-1] = sand;

    //std::array<std::filesystem::path, n_diff_models> file_paths {"vox_files/PineFluffy.vox", "vox_files/T-Rex.vox", "vox_files/Fall_Tree.vox"};
    std::array<std::filesystem::path, n_diff_models> file_paths {"vox_files/PineFluffy.vox", "vox_files/T-Rex.vox"};

    for(size_t i = 0; i< n_diff_models; i++) {
        vox_models[i] = *parse_vox_file(file_paths[i], voxel_palette);
    }
}

Chunk TerrainGenerator::get_chunk(const glm::ivec3& pos) {
    glm::ivec3 min_brick_pos = pos << ChunkIndexer::shift;
    Chunk chunk;
    auto rng = place_rng(pos.x, pos.z);
    const int height = rng() % 16;
    //const int height = 0;

    for (int z = 0; z < ChunkIndexer::max_length; z++) {
        for (int y = 0; y < ChunkIndexer::max_length; y++) {
            for (int x = 0; x < ChunkIndexer::max_length; x++) {
                const glm::ivec3 current_pos{x,y,z};
                const glm::ivec3 brick_pos = min_brick_pos | current_pos;
                const glm::ivec3 voxel_min = brick_pos << BrickIndexer::shift;
                if(voxel_min.y >= height) continue;
                const uint index = ChunkIndexer::to_index(current_pos);
                fill_brick(&chunk.at(index), brick_pos, height);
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

