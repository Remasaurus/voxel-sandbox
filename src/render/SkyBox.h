#pragma once

#include <array>
#include <string_view>
#include <glad/gl.h>

// made using https://github.com/VictorGordan/opengl-tutorials/tree/main/YoutubeOpenGL%2019%20-%20Cubemaps%20%26%20Skyboxes
// and https://learnopengl.com/Advanced-OpenGL/Cubemaps

class SkyBox {
public:
    SkyBox() = default;
    ~SkyBox();

    SkyBox(const SkyBox&) = delete;
    SkyBox& operator=(const SkyBox&) = delete;

    // Initialize the cubemap from six image files
    bool initialize();

    // Bind the cubemap to a texture unit
    void bind(GLuint textureUnit) const;

    // Get the OpenGL texture handle
    GLuint get_texture() const { return skyboxTexture; }

private:
    bool load_textures();

    GLuint skyboxTexture = 0;

    static constexpr std::array<std::string_view, 6> facesCubemap = {
        "night_skybox_images/xpos.png", // right
        "night_skybox_images/xneg.png", // left
        "night_skybox_images/ypos.png", // top
        "night_skybox_images/yneg.png", // bottom
        "night_skybox_images/zpos.png", // front
        "night_skybox_images/zneg.png"  // back
    };
};

