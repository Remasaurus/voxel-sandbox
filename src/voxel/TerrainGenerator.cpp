#include "TerrainGenerator.h"
#include "VoxFileParser.h"
#include "Voxel.h"
#include "VoxelMap.h"
#include <FastNoise/Generators/Perlin.h>
#include <glm/ext/vector_int3.hpp>
#include <random>
#include <sys/types.h>
#include <FastNoise/FastNoise.h>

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

static constexpr int n_voxels_brick = BrickIndexer::max_length;
static constexpr int n_bricks_chunk = ChunkIndexer::max_length;
static constexpr int n_voxels_chunk = ChunkIndexer::max_length * n_voxels_brick;

std::mt19937 TerrainGenerator::place_rng(int x, int z) const {
                              //nice
    auto mt_seed = std::seed_seq{seed, static_cast<uint32_t>(x),static_cast<uint32_t>(z)};
    return std::mt19937(mt_seed);
}

void TerrainGenerator::stamp_model(Chunk *chunk, const glm::ivec3 *chunk_pos, const VoxModel *model, const glm::ivec3 *spawn_point) const {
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
                // do the same as above but then for voxels
                for (int z = first_voxel.z; z <= last_voxel.z; z++) {
                    for (int y = first_voxel.y; y <= last_voxel.y; y++) {
                        size_t model_index = to_index((glm::ivec3{first_voxel.x,y,z} - *spawn_point), model_width, model_height);
                        for (int x = first_voxel.x; x <= last_voxel.x; x++) {
                            const Voxel& cur_model_voxel = model->voxels[model_index];
                            model_index++;
                            // if model is air we can skip
                            if(cur_model_voxel.is_air()) continue;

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
    // so we can call stamp_model on these chunks later
    for(int z = pos.z - n_of_chunks_reached_z; z<=pos.z; z++){
        for(int x = pos.x - n_of_chunks_reached_x; x<=pos.x; x++){
            auto rng = place_rng(x, z);

            if(rng() % (32) != 0) {
                continue;
            }

            size_t model_index = (rng()%100) < 80 ? 0 : 1;
            const auto& vox_model = vox_models[model_index];
            const auto model_middle = vox_model.dimensions / 2;
            const int world_x = x * vox_per_chunk + static_cast<int>(rng() % vox_per_chunk);
            const int world_z = z * vox_per_chunk + static_cast<int>(rng() % vox_per_chunk);
            const int structure_ground_y = height_at(world_x + model_middle.x, world_z + model_middle.z);

            if(vox_model.voxels.empty()) continue;
            const glm::ivec3 spawn_point{
                world_x,
                structure_ground_y,
                world_z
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
    const glm::ivec3 min_brick_pos = pos << ChunkIndexer::shift;
    const glm::ivec3 min_chunk_vox = min_brick_pos << BrickIndexer::shift;
    
    Chunk chunk;
    auto rng = place_rng(pos.x, pos.z);
    const auto height_map = generate_height_map(pos.x, pos.z);
    const auto height_ranges = get_height_range_brick(height_map);

    for (int z = 0; z < ChunkIndexer::max_length; z++) {
        for (int y = 0; y < ChunkIndexer::max_length; y++) {
            for (int x = 0; x < ChunkIndexer::max_length; x++) {

                const glm::ivec3 current_pos{x,y,z};
                const glm::ivec3 brick_pos = min_brick_pos | current_pos;
                const glm::ivec3 voxel_min = brick_pos << BrickIndexer::shift;

                const auto& range = height_ranges[static_cast<size_t>(z * n_bricks_chunk + x)];
                if(voxel_min.y >= range.max_height) continue;
                const uint index = ChunkIndexer::to_index(current_pos);
                fill_brick(&chunk.at(index), brick_pos, height_map, range, min_chunk_vox);
            }
        }
    }
    // second pass to fill it with vox models
    spawn_structures(&chunk, pos);
    return chunk;
}

int TerrainGenerator::convert_noise_to_height(float value) const {
    constexpr float max_height = 26.f;
    constexpr float min_height = 0.f;
    return static_cast<int>(min_height + (value) * max_height);
}

std::vector<TerrainGenerator::HeightRange> TerrainGenerator::get_height_range_brick(const std::vector<float>& height_map) {
    std::vector<TerrainGenerator::HeightRange>output(n_bricks_chunk * n_bricks_chunk);
    for (int z = 0; z < ChunkIndexer::max_length; z++) {
        for (int x = 0; x < ChunkIndexer::max_length; x++) {
            int max_height = INT_MIN;
            int min_height = INT_MAX;
            const int vox_x_start = x * n_voxels_brick;
            const int vox_z_start = z * n_voxels_brick;

            for (int bz = 0; bz < BrickIndexer::max_length; bz++) {
                for (int bx = 0; bx < BrickIndexer::max_length; bx++) {
                    size_t index = static_cast<size_t>((vox_z_start+bz) * n_voxels_chunk + (vox_x_start+bx)); 
                    float noise = height_map[index];
                    int curr_height = convert_noise_to_height(noise);
                    min_height = std::min(min_height, curr_height);
                    max_height = std::max(max_height, curr_height);
                }
            }
            output[static_cast<size_t>(z * n_bricks_chunk + x)] = {min_height, max_height};
        }
    }
    return output;
}

void TerrainGenerator::fill_brick(
    Brick *brick, const glm::ivec3 &pos, const std::vector<float> &height_map,
    const HeightRange &range, const glm::ivec3 &min_chunk_vox
) const {
    glm::ivec3 voxel_min = pos << BrickIndexer::shift;
    glm::ivec3 voxel_max = voxel_min | BrickIndexer::mask;

    if(voxel_max.y < range.min_height) {
        brick->voxels.fill(dirt);
        return;
    }

    brick->voxels.fill(air);

    for (int z = voxel_min.z; z <= voxel_max.z; z++) {
        for (int x = voxel_min.x; x <= voxel_max.x; x++) {
            const int local_z = z - min_chunk_vox.z;
            const int local_x = x - min_chunk_vox.x;
            size_t index = static_cast<size_t>(local_z * n_voxels_chunk + local_x);
            const int height = convert_noise_to_height(height_map[index]);

            for (int y = voxel_min.y; y <= voxel_max.y; y++) {
            if (y >= height)
                break;

            brick->voxels[BrickIndexer::to_index(x, y, z)] = dirt;
            }
        }
    }
}

static FastNoise::SmartNode<> make_height_noise() {
    auto simplex = FastNoise::New<FastNoise::Simplex>();

    auto fbm = FastNoise::New<FastNoise::FractalFBm>();
    fbm->SetSource(simplex);
    fbm->SetOctaveCount(5);     // layers of detail
    fbm->SetGain(0.5f);         // each octave contributes half as much
    fbm->SetLacunarity(2.0f);   // each octave is twice the frequency

    auto scaled = FastNoise::New<FastNoise::DomainScale>();
    scaled->SetSource(fbm);
    scaled->SetScaling(0.125f);    // ~100 voxel wide features

    return scaled;
}

static const auto generator = make_height_noise();

// only using simplex is way faster tho
//auto generator = FastNoise::New<FastNoise::Simplex>();
std::vector<float> TerrainGenerator::generate_height_map(int chunk_pos_x, int chunk_pos_z) const {
    float x_offset = chunk_pos_x * n_voxels_chunk;
    float y_offset = chunk_pos_z * n_voxels_chunk;
    int x_count = n_voxels_chunk;
    int y_count = n_voxels_chunk;
    float x_step_size = 1.f;
    float y_step_size = 1.f;

    std::vector<float> output(n_voxels_chunk * n_voxels_chunk);

    generator->GenUniformGrid2D(
        output.data(), x_offset, y_offset, x_count, y_count,
        x_step_size, y_step_size, seed
    );
    return output;
}

int TerrainGenerator::height_at(int x, int z) const {
    const float noise = generator->GenSingle2D(
        static_cast<float>(x), static_cast<float>(z), seed);
    return convert_noise_to_height(noise);
}
