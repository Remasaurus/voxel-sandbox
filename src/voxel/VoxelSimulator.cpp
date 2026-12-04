#include "VoxelSimulator.h"
#include "Voxel.h"
#include "VoxelMap.h"

constexpr glm::ivec3 down_directions[9]{
    {0,  -1, 0 },
    {-1, -1, 0 },
    {1,  -1, 0 },
    {0,  -1, -1},
    {0,  -1, 1 },
    {-1, -1, -1},
    {1,  -1, -1},
    {-1, -1, 1 },
    {1,  -1, 1 },
};

constexpr glm::ivec3 directions[8]{
    {-1, 0, 0 },
    {1,  0, 0 },
    {0,  0, -1},
    {0,  0, 1 },
    {-1, 0, -1},
    {-1, 0, 1 },
    {1,  0, -1},
    {1,  0, 1 },
};

VoxelSimulator::VoxelSimulator(VoxelMap &voxel_map_) : voxel_map(voxel_map_) {}
//
// bool VoxelContext::try_move_down() {
//     unsigned down_voxel = voxel_index + BrickIndexer::max_length;
//     if (down_voxel < Brick::num_voxels) {
//         brick.voxels[down_voxel] = brick.voxels[voxel_index];
//         return true;
//     }
//
//     unsigned down_brick = brick_index + ChunkIndexer::max_length;
//     if (down_brick < Chunk::num_bricks) {
//         chunk.at(down_brick).voxels[voxel_index & BrickIndexer::mask];
//         return true;
//     }
//
//     return false;
// }

bool VoxelContext::try_move(glm::ivec3 direction) {
    glm::ivec3 source_brick_pos = pos >> BrickIndexer::shift;
    Chunk &source_chunk =
        voxel_map.get_chunk(source_brick_pos >> ChunkIndexer::shift);
    unsigned source_brick_index = ChunkIndexer::to_index(source_brick_pos);

    glm::ivec3 target_pos = pos + direction;
    glm::ivec3 brick_pos = target_pos >> BrickIndexer::shift;

    Chunk &chunk = voxel_map.get_chunk(brick_pos >> ChunkIndexer::shift);
    unsigned chunk_index = ChunkIndexer::to_index(brick_pos);

    Brick &brick = chunk.at(chunk_index);
    unsigned voxel_index = BrickIndexer::to_index(target_pos);

    if (brick.voxels[voxel_index].material == Material::Air) {
        brick.voxels[voxel_index] = voxel;
        brick.updated.set(voxel_index);
        voxel = Voxel{};

        voxel_map.mark_brick_active(
            source_chunk, source_brick_index, source_brick_pos
        );
        voxel_map.mark_brick_active(chunk, chunk_index, brick_pos);
        return true;
    }

    return false;
}
void VoxelSimulator::mark_active(
    Chunk &chunk, unsigned brick_index, const glm::ivec3 &brick_pos
) {
    if (chunk.at(brick_index).active)
        return;
    chunk.at(brick_index).active = true;

    if (simulating) {
        next_active_bricks.emplace_back(chunk, brick_index, brick_pos);
    } else {
        active_bricks.emplace_back(chunk, brick_index, brick_pos);
    }
}

void VoxelSimulator::update() {
    for (auto &[chunk, brick_index, pos] : active_bricks) {
        Brick &brick = chunk.at(brick_index);
        brick.active = false;
    }

    for (auto &[chunk, brick_index, pos] : active_bricks) {
        Brick &brick = chunk.at(brick_index);

        for (unsigned i = 0; i < Brick::num_voxels; i++) {
            if (brick.voxels[i].material != Material::Air &&
                brick.updated[i] == 0) {

                VoxelContext ctx(
                    voxel_map, brick.voxels[i],
                    (pos << BrickIndexer::shift) + BrickIndexer::to_pos(i)
                );
                simulate(ctx);
            }
        }
    }

    for (auto &[chunk, brick_index, pos] : active_bricks) {
        Brick &brick = chunk.at(brick_index);
        brick.updated.reset();
    }
    // also reset bricks for next tick
    for (auto &[chunk, brick_index, pos] : next_active_bricks) {
        Brick &brick = chunk.at(brick_index);
        brick.updated.reset();
    }

    active_bricks = std::move(next_active_bricks);
}

void VoxelSimulator::simulate(VoxelContext &ctx) {
    if (ctx.voxel.logic == VoxelLogic::Powder) {
        simulate_powder(ctx);
    } else if (ctx.voxel.logic == VoxelLogic::Liquid) {
        simulate_liquid(ctx);
    } else if (ctx.voxel.logic == VoxelLogic::Gas) {
        simulate_gas(ctx);
    }
}

void VoxelSimulator::simulate_powder(VoxelContext &ctx) {
    // move downwards or over slopes
    for (const auto &direction : down_directions) {
        if (ctx.try_move(direction))
            return;
    }
}

void VoxelSimulator::simulate_liquid(VoxelContext &ctx) {
    // move downwards or over slopes
    for (const auto &direction : down_directions) {
        if (ctx.try_move(direction))
            return;
    }

    // move over a surface
    for (const auto &direction : directions) {
        if (ctx.try_move(direction))
            return;
    }
}

void VoxelSimulator::simulate_gas(VoxelContext &ctx) { (void)ctx; }
