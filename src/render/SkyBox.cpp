#include "SkyBox.h"

#include "../Log.h"
#include <stb_image.h>

SkyBox::~SkyBox() {
    if (skyboxTexture != 0) {
        glDeleteTextures(1, &skyboxTexture);
    }
}

bool SkyBox::initialize() {
    if (skyboxTexture != 0) {
        glDeleteTextures(1, &skyboxTexture);
        skyboxTexture = 0;
    }

    return load_textures();
}

constexpr int TEXTURE_DIM = 512;

bool SkyBox::load_textures() {
    glGenTextures(1, &skyboxTexture);
    glBindTexture(GL_TEXTURE_CUBE_MAP, skyboxTexture);

    stbi_set_flip_vertically_on_load(false);

    for (unsigned int i = 0; i < facesCubemap.size(); ++i) {
        const auto &face = facesCubemap[i];

        int width, height, channels;

        unsigned char *data =
            stbi_load(face.data(), &width, &height, &channels, STBI_rgb_alpha);

        if (!data) {
            Log::error(
                "Failed to load cubemap face: {}\n{}", face,
                stbi_failure_reason()
            );
            glDeleteTextures(1, &skyboxTexture);
            skyboxTexture = 0;
            return false;
        }

        // Cubemap faces must have identical square dimensions.
        if (width != TEXTURE_DIM || height != TEXTURE_DIM) {
            Log::error(
                "Invalid cubemap face size: {} ({}x{})", face, width, height
            );
            stbi_image_free(data);

            glDeleteTextures(1, &skyboxTexture);
            skyboxTexture = 0;
            return false;
        }

        glTexImage2D(
            GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_RGBA8, width, height, 0,
            GL_RGBA, GL_UNSIGNED_BYTE, data
        );

        stbi_image_free(data);
    }

    // Texture filtering.
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    // Prevent seams between cubemap faces.
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_CUBE_MAP, 0);

    return true;
}

void SkyBox::bind(GLuint textureUnit) const {
    glActiveTexture(GL_TEXTURE0 + textureUnit);
    glBindTexture(GL_TEXTURE_CUBE_MAP, skyboxTexture);
}
