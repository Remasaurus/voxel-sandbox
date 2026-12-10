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
        "skybox_images/px.png", // right
        "skybox_images/nx.png", // left
        "skybox_images/py.png", // top
        "skybox_images/ny.png", // bottom
        "skybox_images/pz.png", // front
        "skybox_images/nz.png"  // back
    };
};

