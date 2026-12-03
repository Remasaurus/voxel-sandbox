#pragma once
#include <filesystem>
#include <iostream>
#include <stb_image.h>
//#include <glm/glm.hpp>

//#include "libs.h"

// using
// https://github.com/VictorGordan/opengl-tutorials/tree/main/YoutubeOpenGL%2019%20-%20Cubemaps%20%26%20Skyboxes 
// and
// https://learnopengl.com/Advanced-OpenGL/Cubemaps

class SkyBox {
    public:
    void initialize(unsigned int &cubemapTexture);

    private: 
    void create_buffers();
    void load_textures();
    
    unsigned int skyboxTexture;

    // All the faces of the cubemap
    std::string facesCubemap[6] = {
        "skybox_images/px.png", // right
        "skybox_images/nx.png", // left
        "skybox_images/py.png", // top
        "skybox_images/ny.png", // bottom
        "skybox_images/pz.png", // front
        "skybox_images/nz.png"  // back
    };
};
