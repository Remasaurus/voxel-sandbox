#pragma once

#include <cstdint>
#include <glm/ext/vector_uint3_sized.hpp>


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
    Static,
    Liquid,
    Powder,
    Gas,
};

enum class Material : std::uint8_t {
    Air,

    // Solids
    Dirt,
    Wood,
    Leaf,

    // Powders
    Sand,

    // Fluids
    Water,

    // Gas
    Steam,
};

// 4 material
// 2 logic
// 2 ignition


struct Voxel {
    VoxelLogic logic: 2;
    Material material: 4;
    std::uint8_t ignition: 2;


    bool is_air() { return material == Material::Air; }
};

static_assert(sizeof(Voxel) == 1);

constexpr Voxel air = {
    .logic = VoxelLogic::Static, 
    .material = Material::Air,
    .ignition = 0,
};
constexpr Voxel wood = {
    .logic = VoxelLogic::Static, 
    .material = Material::Wood,
    .ignition = 0,
};
constexpr Voxel leaf = {
    .logic = VoxelLogic::Static, 
    .material = Material::Leaf,
    .ignition = 0,
};
constexpr Voxel dirt = {
    .logic = VoxelLogic::Powder, 
    .material = Material::Dirt,
    .ignition = 0,
};
constexpr Voxel sand = {
    .logic = VoxelLogic::Powder, 
    .material = Material::Sand,
    .ignition = 0,
};
constexpr Voxel water = {
    .logic = VoxelLogic::Liquid, 
    .material = Material::Water,
    .ignition = 0,
};
