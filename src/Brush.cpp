#include "Brush.h"
#include "Log.h"
#include <glm/gtx/norm.hpp>

bool Brush::within_radius(const glm::ivec3 &pos, const glm::ivec3 voxel_pos) {
    return glm::length2(glm::vec3(pos - voxel_pos)) <
           static_cast<int>(radius * radius);
}

void Brush::fill(VoxelMap &map, const glm::ivec3 &pos, Voxel new_voxel) {

    glm::ivec3 min = bounding_box_min(pos);
    glm::ivec3 max = bounding_box_max(pos);

    Log::info("Bounding box min {}, {}, {}", min.x, min.y, min.z);
    Log::info("Bounding box max {}, {}, {}", max.x, max.y, max.z);

    map.dispatch(
        min, max,
        [&](const glm::ivec3 &voxel_pos, Voxel &vox) {
            return within_radius(pos, voxel_pos) && vox.is_air();
        },
        [&](const glm::ivec3 &voxel_pos, Voxel &vox) {
            (void)voxel_pos;
            vox = new_voxel;
        }
    );
}

void Brush::replace(VoxelMap &map, const glm::ivec3 &pos, Voxel new_voxel) {
    glm::ivec3 min = bounding_box_min(pos);
    glm::ivec3 max = bounding_box_max(pos);

    Log::info("Bounding box min {}, {}, {}", min.x, min.y, min.z);
    Log::info("Bounding box max {}, {}, {}", max.x, max.y, max.z);

    map.dispatch(
        min, max,
        [&](const glm::ivec3 &voxel_pos, Voxel &vox) {
            (void)vox;
            return within_radius(pos, voxel_pos);
        },
        [&](glm::ivec3 voxel_pos, Voxel &vox) {
            (void)voxel_pos;
            vox = new_voxel;
        }
    );
}

void Brush::ignite(VoxelMap &map, const glm::ivec3 &pos) {
    map.dispatch(
        bounding_box_min(pos), bounding_box_max(pos),
        [&](const glm::ivec3 &voxel_pos, Voxel &vox) {
            (void)vox;
            return within_radius(pos, voxel_pos);
        },
        [&](glm::ivec3 voxel_pos, Voxel &vox) {
            (void)vox;
            (void)voxel_pos;
        }
    );
}

glm::ivec3 Brush::bounding_box_min(const glm::ivec3 &pos) {
    return pos - glm::ivec3(static_cast<int>(radius));
}

glm::ivec3 Brush::bounding_box_max(const glm::ivec3 &pos) {
    return pos + glm::ivec3(static_cast<int>(radius));
}
