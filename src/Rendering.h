#pragma once

#include <Magnum/Shaders/PhongGL.h>
#include <Magnum/Shaders/FlatGL.h>
#include <Magnum/Math/Matrix4.h>
#include <Magnum/GL/Mesh.h>
#include <Magnum/ImGuiIntegration/Context.h>

using namespace Magnum;

// Forward declaration
class MoleculeViewer;

namespace Rendering {
    void drawMenuBar(MoleculeViewer& viewer);
    void setupLighting(Shaders::PhongGL& phong);
    void setup3D();
    void drawFrame(const GL::Mesh& frame, Shaders::FlatGL3D& flat, const Matrix4& P, const Matrix4& V);
    void drawCropFrame(const GL::Mesh& cropFrame, Shaders::FlatGL3D& flat, const Matrix4& P, const Matrix4& V);
    void drawAtoms(const MoleculeViewer& viewer, const Matrix4& P, const Matrix4& V);
    void finishImGui(ImGuiIntegration::Context& imgui);
}