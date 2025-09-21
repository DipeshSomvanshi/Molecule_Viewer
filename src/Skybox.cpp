#include "Skybox.h"
#include <Magnum/GL/Renderer.h>
#include <Magnum/Math/Matrix4.h>
#include <Corrade/Containers/ArrayView.h>

using namespace Magnum;

void Skybox::createGeometry(GL::Mesh& skybox, GL::Buffer& skyboxVbo) {
    // Unit cube vertices for skybox
    const Vector3 vertices[] = {
        // Bottom face (floor)
        {-1.0f, -1.0f, -1.0f}, { 1.0f, -1.0f, -1.0f}, { 1.0f, -1.0f,  1.0f},
        { 1.0f, -1.0f,  1.0f}, {-1.0f, -1.0f,  1.0f}, {-1.0f, -1.0f, -1.0f},
        
        // Top face (ceiling)
        {-1.0f,  1.0f, -1.0f}, { 1.0f,  1.0f,  1.0f}, { 1.0f,  1.0f, -1.0f},
        {-1.0f,  1.0f, -1.0f}, {-1.0f,  1.0f,  1.0f}, { 1.0f,  1.0f,  1.0f},
        
        // Front face
        {-1.0f, -1.0f,  1.0f}, { 1.0f,  1.0f,  1.0f}, {-1.0f,  1.0f,  1.0f},
        {-1.0f, -1.0f,  1.0f}, { 1.0f, -1.0f,  1.0f}, { 1.0f,  1.0f,  1.0f},
        
        // Back face
        {-1.0f, -1.0f, -1.0f}, {-1.0f,  1.0f, -1.0f}, { 1.0f,  1.0f, -1.0f},
        {-1.0f, -1.0f, -1.0f}, { 1.0f,  1.0f, -1.0f}, { 1.0f, -1.0f, -1.0f},
        
        // Left face
        {-1.0f, -1.0f, -1.0f}, {-1.0f, -1.0f,  1.0f}, {-1.0f,  1.0f,  1.0f},
        {-1.0f, -1.0f, -1.0f}, {-1.0f,  1.0f,  1.0f}, {-1.0f,  1.0f, -1.0f},
        
        // Right face
        { 1.0f, -1.0f, -1.0f}, { 1.0f,  1.0f, -1.0f}, { 1.0f,  1.0f,  1.0f},
        { 1.0f, -1.0f, -1.0f}, { 1.0f,  1.0f,  1.0f}, { 1.0f, -1.0f,  1.0f}
    };
    
    skyboxVbo = GL::Buffer{};
    skyboxVbo.setData(Containers::arrayView(vertices), GL::BufferUsage::StaticDraw);
    
    skybox = GL::Mesh{GL::MeshPrimitive::Triangles};
    skybox.setCount(36)
          .addVertexBuffer(skyboxVbo, 0, Shaders::FlatGL3D::Position{});
}

void Skybox::render(const GL::Mesh& skybox, Shaders::FlatGL3D& flat,
                   const Matrix4& P, float yawDeg, float pitchDeg) {
    // CRITICAL: Create view matrix with NO translation (rotation only)
    Matrix4 skyboxView = Matrix4::rotationY(Deg{yawDeg}) * Matrix4::rotationX(Deg{pitchDeg});
    
    // Set depth testing to render behind everything
    GL::Renderer::setDepthFunction(GL::Renderer::DepthFunction::LessOrEqual);
    GL::Renderer::setDepthMask(false); // Don't write to depth buffer
    
    // Render the skybox cube with flat white color
    flat.setColor(Color4{0.96f, 0.96f, 0.98f, 1.0f})  // Light room color
        .setTransformationProjectionMatrix(P * skyboxView)  // NO translation!
        .draw(skybox);
    
    // Restore normal depth state for foreground objects
    GL::Renderer::setDepthMask(true);
    GL::Renderer::setDepthFunction(GL::Renderer::DepthFunction::Less);
}