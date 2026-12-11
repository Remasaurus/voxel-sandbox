#include "VoxelSimulator.h"
#include "Voxel.h"
#include "VoxelMap.h"

namespace {

constexpr std::array<glm::ivec3, 6> neighbours = {
    {
     {0, 1, 0},
     {-1, 0, 0},
     {1, 0, 0},
     {0, 0, -1},
     {0, 0, 1},
     {0, -1, 0},
     }
};

constexpr std::array<glm::ivec3, 26> all_neighbours = {
    {// Up
     {0, 1, 0},
     {-1, 1, 0},
     {1, 1, 0},
     {0, 1, -1},
     {0, 1, 1},
     // Up diagonals
     {-1, 1, -1},
     {-1, 1, 1},
     {1, 1, -1},
     {1, 1, 1},

     // Sideways
     {-1, 0, 0},
     {1, 0, 0},
     {0, 0, -1},
     {0, 0, 1},
     // Sideways diagonals
     {-1, 0, -1},
     {-1, 0, 1},
     {1, 0, -1},
     {1, 0, 1},

     // Bottom
     {0, -1, 0},
     {-1, -1, 0},
     {1, -1, 0},
     {0, -1, -1},
     {0, -1, 1},
     // Bottom diagonals
     {-1, -1, -1},
     {-1, -1, 1},
     {1, -1, -1},
     {1, -1, 1}
    }
};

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

Voxel &VoxelContext::voxel_at(const glm::ivec3 &target) const {
    const glm::ivec3 brick_pos = target >> BrickIndexer::shift;

    Chunk &chunk = voxel_map.get_chunk(brick_pos >> ChunkIndexer::shift);

    const unsigned brick_index = ChunkIndexer::to_index(brick_pos);
    const unsigned voxel_index = BrickIndexer::to_index(target);

    return chunk.at(brick_index).voxels[voxel_index];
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
    voxel = air;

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

bool VoxelContext::try_move_sideways(const glm::ivec3 &direction) {
    const glm::ivec3 target_pos = pos + direction;

    // The destination must be empty.
    if (!voxel_at(target_pos).is_air())
        return false;

    // Only spread sideways if the destination has something underneath it.
    Material under_type = voxel_at(target_pos + down).material;
    if (!(under_type == Material::Air || under_type == voxel.material))
        return false;

    return try_move(direction);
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

void VoxelSimulator::mark_position_active(const glm::ivec3 &pos) {
    const glm::ivec3 brick_pos = pos >> BrickIndexer::shift;
    Chunk &chunk = voxel_map.get_chunk(brick_pos >> ChunkIndexer::shift);
    const unsigned brick_index = ChunkIndexer::to_index(brick_pos);

    voxel_map.mark_brick_active(chunk, brick_index, brick_pos);
}

void VoxelSimulator::update() {
    tick++;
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

std::uint32_t VoxelSimulator::get_voxel_hash(const VoxelContext &ctx) {
    // reuse lowbias32 logic from raycast.comp
    const glm::ivec3 &pos = ctx.pos;
    std::uint32_t hash = static_cast<std::uint32_t>(pos.x) * 0x8da6b343u ^
                         static_cast<std::uint32_t>(pos.y) * 0xd8163841u ^
                         static_cast<std::uint32_t>(pos.z) * 0xcb1ab31fu ^
                         static_cast<std::uint32_t>(tick);

    hash ^= hash >> 16;
    hash *= 0x7feb352du;
    hash ^= hash >> 15;
    hash *= 0x846ca68bu;
    hash ^= hash >> 16;

    return hash;
}

template <size_t N>
bool VoxelSimulator::try_directions(
    VoxelContext &ctx, const std::array<glm::ivec3, N> &directions
) {
    std::uint32_t offset = get_voxel_hash(ctx) % N;
    for (size_t i = 0; i < N; ++i) {
        const std::size_t index = (i + offset) % N;
        if (ctx.try_move(directions[index])) {
            return true;
        }
    }

    return false;
}

bool VoxelSimulator::try_sideways_directions(
    VoxelContext &ctx, const std::uint32_t offset
) {
    // perform search given a starting direction
    for (std::size_t i = 0; i < horizontal_directions.size(); ++i) {
        const std::size_t index = (i + offset) % horizontal_directions.size();

        if (ctx.try_move_sideways(horizontal_directions[index])) {
            return true;
        }
    }

    return false;
}

// Material simulation

void VoxelSimulator::simulate(VoxelContext &ctx) {
    switch (ctx.voxel.material) {
    case Material::Fire:
        simulate_fire(ctx);
        break;
    case Material::Sand:
        simulate_powder(ctx);
        break;
    case Material::Ash:
        simulate_ash(ctx);
        break;
    case Material::Water:
        simulate_liquid(ctx);
        break;
    case Material::Lava:
        simulate_lava(ctx);
        break;
    case Material::Steam:
        simulate_gas(ctx);
        break;
    default:
        break;
    }
}

// Powder simulators

void VoxelSimulator::simulate_powder(VoxelContext &ctx) {
    // Fall downwards, or diagonally downwards if blocked
    try_directions(ctx, down_directions);
}

void VoxelSimulator::simulate_ash(VoxelContext &ctx) {
    // fall downwards at half speed
    if (ctx.voxel.data == 0) {
        ctx.voxel.data++;
        mark_position_active(ctx.pos);
        return;
    }

    // Fall downwards
    ctx.voxel.data = 0;
    try_directions(ctx, down_directions);
}

// Liquid simulators

void VoxelSimulator::simulate_liquid(VoxelContext &ctx) {
    // First attempt to fall downwards
    std::uint8_t saved_dir = ctx.voxel.data;
    for (size_t i = 0; i < down_directions.size(); ++i) {
        ctx.voxel.data = i; // store direction of falling
        if (ctx.try_move(down_directions[i])) {
            return;
        }
    }

    // liquids move sideways
    if (saved_dir == 0) {
        saved_dir = (get_voxel_hash(ctx) % horizontal_directions.size()) + 1;
    }
    ctx.voxel.data = saved_dir;
    try_sideways_directions(ctx, saved_dir - 1);
}

void VoxelSimulator::simulate_lava(VoxelContext &ctx) {
    // Interact with neighbouring voxels
    for (const glm::ivec3 &direction : neighbours) {
        Voxel &neighbour = ctx.voxel_at(ctx.pos + direction);

        // Water solidifies lava into stone
        if (neighbour.material == Material::Water) {
            ctx.voxel = stone;
            return;
        }

        // Ignite neighbouring ignitables
        if ((neighbour.material == Material::Wood ||
             neighbour.material == Material::Leaf)) {
            neighbour = fire;

            // Prevent the ignitable from being simulated again this tick.
            const glm::ivec3 target_pos = ctx.pos + direction;
            const glm::ivec3 brick_pos = target_pos >> BrickIndexer::shift;

            Chunk &chunk =
                voxel_map.get_chunk(brick_pos >> ChunkIndexer::shift);

            const unsigned brick_index = ChunkIndexer::to_index(brick_pos);
            const unsigned voxel_index = BrickIndexer::to_index(target_pos);
            chunk.at(brick_index).updated.set(voxel_index);

            // Schedule its burning for the next tick.
            mark_position_active(target_pos);
        }
    }

    // Attempt to fall downwards
    std::uint8_t saved_dir = ctx.voxel.data;
    for (size_t i = 0; i < down_directions.size(); ++i) {
        ctx.voxel.data = i; // store direction of falling
        if (ctx.try_move(down_directions[i])) {
            return;
        }
    }

    // If blocked, attempt to spread sideways
    // liquids move sideways
    if (saved_dir == 0) {
        saved_dir = (get_voxel_hash(ctx) % horizontal_directions.size()) + 1;
    }
    ctx.voxel.data = saved_dir;
    ctx.try_move_sideways(horizontal_directions[saved_dir - 1]);
}

// Gas simulators

void VoxelSimulator::simulate_gas(VoxelContext &ctx) {
    // rise upwards
    std::uint8_t saved_dir = ctx.voxel.data;
    for (size_t i = 0; i < up_directions.size(); ++i) {
        ctx.voxel.data = i;
        if (ctx.try_move(up_directions[i])) {
            return;
        }
    }

    // gasses move sideways along ceilings
    if (saved_dir == 0) {
        saved_dir = (get_voxel_hash(ctx) % horizontal_directions.size()) + 1;
    }
    ctx.voxel.data = saved_dir;
    // ctx.try_move_sideways(horizontal_directions[saved_dir - 1]); //this works
    // better for lava
    try_sideways_directions(ctx, saved_dir - 1);
}

void VoxelSimulator::simulate_fire(VoxelContext &ctx) {
    if (ctx.voxel.data == 0) {
        ctx.voxel = ash;
        mark_position_active(ctx.pos);
        return; // finished burning
    }

    // TODO: randomly burn voxels
    // Burn neighbouring voxels
    for (const glm::ivec3 &direction : all_neighbours) {
        Voxel &neighbour = ctx.voxel_at(ctx.pos + direction);

        // Water solidifies lava into stone
        if (neighbour.material == Material::Water) {
            ctx.voxel = ash;
            return;
        }

        // Ignite neighbouring wood
        if (neighbour.material == Material::Wood ||
            neighbour.material == Material::Leaf) {
            neighbour = fire;

            // Prevent the wood from being simulated again this tick.
            const glm::ivec3 target_pos = ctx.pos + direction;
            const glm::ivec3 brick_pos = target_pos >> BrickIndexer::shift;

            Chunk &chunk =
                voxel_map.get_chunk(brick_pos >> ChunkIndexer::shift);

            const unsigned brick_index = ChunkIndexer::to_index(brick_pos);
            const unsigned voxel_index = BrickIndexer::to_index(target_pos);
            chunk.at(brick_index).updated.set(voxel_index);

            // Schedule its burning for the next tick.
            mark_position_active(target_pos);
        }
    }

    // decrement fuel and possibly become ash
    --ctx.voxel.data;
    if (ctx.voxel.data == 0) {
        ctx.voxel = ash; // finished burning
        mark_position_active(ctx.pos);
        return;
    }

    // rise upwards
    if (try_directions(ctx, up_directions)) {
        return;
    }
    // rise sidewards on ceilings
    if (!try_sideways_directions(
            ctx, get_voxel_hash(ctx) % horizontal_directions.size()
        )) {
        mark_position_active(ctx.pos);
    }
}