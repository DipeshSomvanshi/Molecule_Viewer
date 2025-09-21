#pragma once

#include <Magnum/Math/Vector3.h>
#include <Magnum/Math/Matrix3.h>
#include <Magnum/GL/Mesh.h>
#include <Magnum/GL/Buffer.h>
#include <vector>
#include <string>

using namespace Magnum;

namespace FileIO {
    struct Cell {
        Vector3 O{0}, A{1,0,0}, B{0,1,0}, C{0,0,1};
        Matrix3 M{Vector3{1,0,0}, Vector3{0,1,0}, Vector3{0,0,1}};
        Matrix3 invM{Vector3{1,0,0}, Vector3{0,1,0}, Vector3{0,0,1}};
        bool valid = false;
    };

    bool loadXYZ(const std::string& path, 
                 std::vector<Vector3>& pos, 
                 std::vector<std::string>& elem,
                 Cell& cell,
                 Vector3& pivot,
                 float& scale,
                 GL::Buffer& frameVbo,
                 GL::Buffer& frameIbo,
                 GL::Mesh& frame);

#ifdef _WIN32
    std::string openFileDialog();
#endif
}
