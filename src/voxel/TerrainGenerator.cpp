#include "TerrainGenerator.h"
#include "VoxFileParser.h"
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

// TODO REWRITE THIS STAMP MODEL IS AN AI GENERATED FUNCTION 
void TerrainGenerator::stamp_model(Chunk &chunk, const glm::ivec3 &chunk_pos, const VoxModel &model,const glm::ivec3 &anchor) const {
    // Convert this chunk's coordinates into its minimum world-space voxel.
    const auto vox_per_chunk = BrickIndexer::max_length * ChunkIndexer::max_length;
    const glm::ivec3 chunk_min = chunk_pos * vox_per_chunk;

    // Find the intersection of the model's world bounds and this chunk.
    // Only voxels in this overlap need to be copied into this chunk.
    const glm::ivec3 overlap_min = glm::max(chunk_min, anchor);
    const glm::ivec3 overlap_max = glm::min(
        chunk_min + glm::ivec3(vox_per_chunk),
        anchor + model.dimensions
    );

    const glm::ivec3 model_start = overlap_min - anchor;
    const glm::ivec3 local_start = overlap_min - chunk_min;
    const size_t model_slice_size = static_cast<size_t>(model.dimensions.x) *
        static_cast<size_t>(model.dimensions.y);

    for (int z = 0; z < overlap_max.z - overlap_min.z; ++z) {
        for (int y = 0; y < overlap_max.y - overlap_min.y; ++y) {
            size_t model_index = static_cast<size_t>(model_start.x) +
                static_cast<size_t>(model_start.y + y) * static_cast<size_t>(model.dimensions.x) +
                static_cast<size_t>(model_start.z + z) * model_slice_size;

            for (int x = 0; x < overlap_max.x - overlap_min.x; ++x, ++model_index) {
                const Voxel& voxel = model.voxels[model_index];

                // Air in the model is transparent: it must not erase terrain.
                if (voxel.material == Material::Air) {
                    continue;
                }

                // Convert the world position to this chunk's local voxel position.
                const glm::ivec3 local_pos = local_start + glm::ivec3{x, y, z};

                // Find which brick stores this voxel.
                const auto brick_index = static_cast<std::uint8_t>(
                    ChunkIndexer::to_index(local_pos >> BrickIndexer::shift));

                // A missing brick has not been initialized with air. Initialize it
                // before writing only part of its voxels.
                const bool new_brick = !chunk.exists(brick_index);
                Brick& brick = chunk.at(brick_index);
                if (new_brick) {
                    brick.voxels.fill(air);
                }

                // Convert the chunk-local position to an index inside that brick.
                brick.voxels[BrickIndexer::to_index(local_pos)] = voxel;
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
            auto terrain_rng = place_rng(x, z);
            const int structure_ground_y = height_distribution(terrain_rng);

            if(rng() % (32) != 0) {
                continue;
            }
            const glm::ivec3 spawn_point{
                x * vox_per_chunk + static_cast<int>(rng() % vox_per_chunk),
                structure_ground_y,
                z * vox_per_chunk + static_cast<int>(rng() % vox_per_chunk)
            };

            stamp_model(*chunk,pos,model,spawn_point);
        }
    }
}

TerrainGenerator::TerrainGenerator() {
    // TODO MAKE PALETTE NOT DOGSHIT
    std::array<Voxel, 256> voxel_palette{};
    voxel_palette.fill(dirt);
    voxel_palette[80] = wood;
    voxel_palette[161] = leaf;
    voxel_palette[162] = leaf;
    voxel_palette[163] = leaf;

    std::array<std::filesystem::path, 3> file_paths {"vox_files/PineFluffy.vox", "vox_files/T-Rex.vox", "vox_files/Fall_Tree.vox"};

    for(size_t i = 0; i< 3; i++) {
        vox_models[i] = *parse_vox_file(file_paths[i], voxel_palette);
        break;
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

