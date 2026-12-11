#pragma once

struct Color {
    constexpr Color(uint32_t rgba)
        : red(rgba & 0xff), green((rgba << 8) & 0xff),
          blue((rgba << 16) & 0xff), alpha((rgba << 24) & 0xff) {}

    constexpr Color(uint8_t r, uint8_t g, uint8_t b, uint8_t a)
        : red(r), green(g), blue(b), alpha(a) {}

    uint8_t red;
    uint8_t green;
    uint8_t blue;
    uint8_t alpha;
};

enum class VoxelLogic : std::uint8_t {
    // bitpack logic and material into 4 bits
    Solid,
    Liquid,
    Powder,
    Gas,
};

enum class Material : std::uint8_t {
    // bitpack material(2) and logic(2) into 4 bits
    // Solids
    Air = 0b0000,
    Wood = 0b0100,
    Leaf = 0b1000,
    Stone = 0b1100,
    // Fluids
    Water = 0b0001,
    Poison = 0b0101,
    Mud = 0b1001,
    Lava = 0b1101,
    // Powders
    Sand = 0b0010,
    Dirt = 0b0110,
    Snow = 0b1010,
    Ash = 0b1110,
    // Gasses
    Steam = 0b0011,
    Smoke = 0b0111,
    Fart = 0b1011,
    Fire = 0b1111,
};

struct Voxel {
    Material material : 4;
    uint8_t data : 4;

    inline bool is_air() const { return material == Material::Air; }
    inline bool is_water() const { return material == Material::Water; }
    inline VoxelLogic logic() const {
        return static_cast<VoxelLogic>(static_cast<uint8_t>(material) & 0b11);
    }
};

static_assert(sizeof(Voxel) == 1);

constexpr Voxel air = {
    .material = Material::Air,
    .data = 0,
};
constexpr Voxel wood = {
    .material = Material::Wood,
    .data = 0,
};
constexpr Voxel leaf = {
    .material = Material::Leaf,
    .data = 0,
};
constexpr Voxel dirt = {.material = Material::Dirt, .data = 0};
constexpr Voxel sand = {.material = Material::Sand, .data = 0};
constexpr Voxel water = {.material = Material::Water, .data = 0};
constexpr Voxel lava = {.material = Material::Lava, .data = 0};
constexpr Voxel stone = {.material = Material::Stone, .data = 0};
constexpr Voxel fire = {.material = Material::Fire, .data = 15};
constexpr Voxel ash = {.material = Material::Ash, .data = 0};
constexpr Voxel smoke = {.material = Material::Smoke, .data = 0};
