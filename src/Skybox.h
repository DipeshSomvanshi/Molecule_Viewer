#pragma once

#include <Magnum/GL/Mesh.h>
#include <Magnum/GL/Buffer.h>
#include <Magnum/Shaders/FlatGL.h>
#include <Magnum/Math/Matrix4.h>

using namespace Magnum;

namespace Skybox {
    void createGeometry(GL::Mesh& skybox, GL::Buffer& skyboxVbo);
    void render(const GL::Mesh& skybox, Shaders::FlatGL3D& flat, 
                const Matrix4& P, float yawDeg, float pitchDeg);
}