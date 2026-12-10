#include "VoxelSimulator.h"
#include "Voxel.h"
#include "VoxelMap.h"

namespace {

constexpr std::array<glm::ivec3, 5> down_directions = {
    {{0, -1, 0}, {-1, -1, 0}, {1, -1, 0}, {0, -1, -1}, {0, -1, 1}}
};

constexpr std::array<glm::ivec3, 5> up_directions = {
    {{0, 1, 0}, {-1, 1, 0}, {1, 1, 0}, {0, 1, -1}, {0, 1, 1}}
};

constexpr std::array<glm::ivec3, 4> horizontal_directions = {
    {{-1, 0, 0}, {1, 0, 0}, {0, 0, -1}, {0, 0, 1}}
};

constexpr glm::ivec3 down = {0, -1, 0};

} // namespace

VoxelSimulator::VoxelSimulator(VoxelMap &voxel_map_) : voxel_map(voxel_map_) {}

bool VoxelContext::is_air_at(const glm::ivec3 &target) const {
    const glm::ivec3 brick_pos = target >> BrickIndexer::shift;

    Chunk &chunk = voxel_map.get_chunk(brick_pos >> ChunkIndexer::shift);

    const unsigned brick_index = ChunkIndexer::to_index(brick_pos);
    const unsigned voxel_index = BrickIndexer::to_index(target);

    return chunk.at(brick_index).voxels[voxel_index].is_air();
}

bool VoxelContext::try_move(const glm::ivec3 &direction) {
    // determine voxel at target position
    const glm::ivec3 target_pos = pos + direction;
    const glm::ivec3 brick_pos = target_pos >> BrickIndexer::shift;

    const unsigned brick_index = ChunkIndexer::to_index(brick_pos);
    const unsigned voxel_index = BrickIndexer::to_index(target_pos);

    Chunk &target_chunk = voxel_map.get_chunk(brick_pos >> ChunkIndexer::shift);
    Brick &target_brick = target_chunk.at(brick_index);
    Voxel &target_voxel = target_brick.voxels[voxel_index];

    // Move the voxel if possible
    if (!target_voxel.is_air())
        return false;

    target_voxel = voxel;
    voxel = Voxel{};

    // Prevent the destination voxel from being simulated again this tick
    target_brick.updated.set(voxel_index);

    // Activate both bricks for the next simulation tick
    const glm::ivec3 source_brick_pos = pos >> BrickIndexer::shift;

    Chunk &source_chunk =
        voxel_map.get_chunk(source_brick_pos >> ChunkIndexer::shift);

    const unsigned source_brick_index =
        ChunkIndexer::to_index(source_brick_pos);

    voxel_map.mark_brick_active(
        source_chunk, source_brick_index, source_brick_pos
    );
    voxel_map.mark_brick_active(target_chunk, brick_index, brick_pos);

    return true;
}

void VoxelSimulator::mark_active(
    Chunk &chunk, unsigned brick_index, const glm::ivec3 &brick_pos
) {
    Brick &brick = chunk.at(brick_index);
    if (brick.active)
        return;

    brick.active = true;

    // schedule brick for updating
    auto &target = simulating ? next_active_bricks : active_bricks;
    target.emplace_back(chunk, brick_index, brick_pos);
}

void VoxelSimulator::update() {
    ++tick;
    simulating = true;

    // Allow active bricks to be scheduled again during this simulation step
    for (const ActiveBrick &active : active_bricks)
        active.chunk.at(active.brick_index).active = false;

    // Simulate all voxels in currently active bricks
    for (const ActiveBrick &active : active_bricks) {
        Brick &brick = active.chunk.at(active.brick_index);

        const glm::ivec3 brick_origin = active.brick_pos << BrickIndexer::shift;

        for (unsigned i = 0; i < Brick::num_voxels; ++i) {
            Voxel &voxel = brick.voxels[i];

            if (voxel.is_air() || brick.updated[i])
                continue;

            VoxelContext ctx{
                voxel_map, voxel, brick_origin + BrickIndexer::to_pos(i)
            };

            simulate(ctx);
        }
    }

    simulating = false;

    // Reset update masks for bricks processed this tick
    for (const ActiveBrick &active : active_bricks)
        active.chunk.at(active.brick_index).updated.reset();

    // Newly activated bricks are processed next tick
    for (const ActiveBrick &active : next_active_bricks)
        active.chunk.at(active.brick_index).updated.reset();

    // Swap instead of copying the active brick list
    active_bricks.clear();
    active_bricks.swap(next_active_bricks);
}

// Direction selection

std::uint32_t VoxelSimulator::direction_offset(
    const glm::ivec3 &pos, std::uint64_t tick, std::uint32_t count
) {
    // A small integer hash avoids a dependency on a random-number generator
    std::uint32_t hash = static_cast<std::uint32_t>(pos.x) * 0x8da6b343u ^
                         static_cast<std::uint32_t>(pos.y) * 0xd8163841u ^
                         static_cast<std::uint32_t>(pos.z) * 0xcb1ab31fu ^
                         static_cast<std::uint32_t>(tick);

    hash ^= hash >> 16;
    hash *= 0x7feb352du;
    hash ^= hash >> 15;
    hash *= 0x846ca68bu;
    hash ^= hash >> 16;

    return hash % count;
}

template <std::size_t N>
bool VoxelSimulator::try_directions(
    VoxelContext &ctx, const std::array<glm::ivec3, N> &directions
) {
    const std::uint32_t offset =
        direction_offset(ctx.pos, tick, static_cast<std::uint32_t>(N));

    for (std::size_t i = 0; i < N; ++i) {
        const std::size_t index = (i + offset) % N;

        if (ctx.try_move(directions[index]))
            return true;
    }

    return false;
}

// Material simulation

void VoxelSimulator::simulate(VoxelContext &ctx) {
    switch (ctx.voxel.logic()) {
    case VoxelLogic::Solid:
        simulate_solid(ctx);
        break;
    case VoxelLogic::Powder:
        simulate_powder(ctx);
        break;
    case VoxelLogic::Liquid:
        simulate_liquid(ctx);
        break;
    case VoxelLogic::Gas:
        simulate_gas(ctx);
        break;
    default:
        break;
    }
}

void VoxelSimulator::simulate_solid(VoxelContext &ctx) { (void)ctx; }

void VoxelSimulator::simulate_powder(VoxelContext &ctx) {
    // Fall downwards, or diagonally downwards if blocked
    try_directions(ctx, down_directions);
}

void VoxelSimulator::simulate_liquid(VoxelContext &ctx) {
    // First attempt to fall downwards or diagonally
    if (try_directions(ctx, down_directions))
        return;

    // If blocked, spread horizontally across supported positions
    try_directions(ctx, horizontal_directions);
}

void VoxelSimulator::simulate_gas(VoxelContext &ctx) {
    // rise upwards
    if (try_directions(ctx, up_directions))
        return;

    // spread horizontally if it cannot rise
    try_directions(ctx, horizontal_directions);
}