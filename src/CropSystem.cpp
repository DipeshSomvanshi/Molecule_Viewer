#include "CropSystem.h"
#include "MoleculeViewer.h"
#include <Magnum/GL/Renderer.h>
#include <Magnum/GL/Buffer.h>
#include <Magnum/GL/Mesh.h>
#include <Magnum/Shaders/FlatGL.h>
#include <Magnum/Math/Constants.h>
#include <Corrade/Containers/ArrayView.h>

using namespace Magnum;

// Helper to access private members - you'll need to add friend declarations or make these public
#define GET_CELL(viewer) (viewer._cell)
#define GET_CROP(viewer) (viewer._crop)
#define GET_DIST(viewer) (viewer._dist)
#define GET_YAW(viewer) (viewer._yawDeg)
#define GET_PITCH(viewer) (viewer._pitchDeg)
#define GET_DRAGGED_FACE(viewer) (viewer._draggedFace)
#define GET_DRAG_START_POS(viewer) (viewer._dragStartPos)
#define GET_DRAG_START_VALUE(viewer) (viewer._dragStartValue)
#define GET_INITIAL_CROP_SIZE(viewer) (viewer._initialCropSize)
#define GET_PHONG(viewer) (viewer._phong)
#define GET_FLAT(viewer) (viewer._flat)
#define GET_SPHERE(viewer) (viewer._sphere)

CropSystem::CropFace CropSystem::pickFace(const MoleculeViewer& viewer, const Vector2i& mousePos, const Matrix4& VP) {
    // Note: You'll need to make these member variables accessible or add friend declarations
    const auto& cell = GET_CELL(viewer);
    const auto& crop = GET_CROP(viewer);
    
    if (!cell.valid) return CropFace::None;
    
    // Get camera position in world space
    const Matrix4 invV = (Matrix4::translation(Vector3::zAxis(-GET_DIST(viewer))) *
                         Matrix4::rotationY(Deg{GET_YAW(viewer)}) *
                         Matrix4::rotationX(Deg{GET_PITCH(viewer)})).inverted();
    const Vector3 rayOrigin = invV.translation();
    const Vector3 rayDir = mouseToWorldRay(viewer, mousePos, VP);
    
    float closestT = Constants::inf();
    CropFace closestFace = CropFace::None;
    
    // Calculate current crop box
    const Vector3 O = cell.O + cell.A*crop.u0 + cell.B*crop.v0 + cell.C*crop.w0;
    const Vector3 cropA = cell.A * (crop.u1 - crop.u0);
    const Vector3 cropB = cell.B * (crop.v1 - crop.v0);
    const Vector3 cropC = cell.C * (crop.w1 - crop.w0);
    
    // Check corners first (higher priority than faces)
    const Vector3 corners[8] = {
        O,                          // 000
        O + cropC,                  // 001
        O + cropB,                  // 010
        O + cropB + cropC,          // 011
        O + cropA,                  // 100
        O + cropA + cropC,          // 101
        O + cropA + cropB,          // 110
        O + cropA + cropB + cropC   // 111
    };
    
    const CropFace cornerTypes[8] = {
        CropFace::Corner000, CropFace::Corner001, CropFace::Corner010, CropFace::Corner011,
        CropFace::Corner100, CropFace::Corner101, CropFace::Corner110, CropFace::Corner111
    };
    
    // Check corner proximity (spherical hit test)
    const float cornerRadius = 0.1f;
    for (int i = 0; i < 8; ++i) {
        const Vector3 toCorner = corners[i] - rayOrigin;
        const float projLength = Math::dot(toCorner, rayDir);
        
        if (projLength > 0.0f) {
            const Vector3 closestPoint = rayOrigin + projLength * rayDir;
            const float distance = (closestPoint - corners[i]).length();
            
            if (distance < cornerRadius && projLength < closestT) {
                closestT = projLength;
                closestFace = cornerTypes[i];
            }
        }
    }
    
    // If no corner selected, check faces
    if (closestFace == CropFace::None) {
        struct FaceTest {
            CropFace face;
            Vector3 center;
            Vector3 normal;
            Vector3 u, v;
            float halfU, halfV;
        };
        
        const FaceTest faces[] = {
            {CropFace::U0, O + 0.5f*(cropB + cropC), -cropA.normalized(),
             cropB.normalized(), cropC.normalized(), cropB.length()/2, cropC.length()/2},
            {CropFace::U1, O + cropA + 0.5f*(cropB + cropC), cropA.normalized(),
             cropB.normalized(), cropC.normalized(), cropB.length()/2, cropC.length()/2},
            {CropFace::V0, O + 0.5f*(cropA + cropC), -cropB.normalized(),
             cropA.normalized(), cropC.normalized(), cropA.length()/2, cropC.length()/2},
            {CropFace::V1, O + cropB + 0.5f*(cropA + cropC), cropB.normalized(),
             cropA.normalized(), cropC.normalized(), cropA.length()/2, cropC.length()/2},
            {CropFace::W0, O + 0.5f*(cropA + cropB), -cropC.normalized(),
             cropA.normalized(), cropB.normalized(), cropA.length()/2, cropB.length()/2},
            {CropFace::W1, O + cropC + 0.5f*(cropA + cropB), cropC.normalized(),
             cropA.normalized(), cropB.normalized(), cropA.length()/2, cropB.length()/2}
        };
        
        for (const auto& faceTest : faces) {
            float t;
            if (rayPlaneIntersect(rayOrigin, rayDir, faceTest.center, faceTest.normal, t)) {
                if (t > 0.0f && t < closestT) {
                    const Vector3 hitPoint = rayOrigin + t * rayDir;
                    const Vector3 localHit = hitPoint - faceTest.center;
                    
                    const float uCoord = Math::dot(localHit, faceTest.u);
                    const float vCoord = Math::dot(localHit, faceTest.v);
                    
                    if (Math::abs(uCoord) <= faceTest.halfU && Math::abs(vCoord) <= faceTest.halfV) {
                        closestT = t;
                        closestFace = faceTest.face;
                    }
                }
            }
        }
    }
    
    return closestFace;
}

void CropSystem::renderFaceHighlight(const MoleculeViewer& viewer, const Matrix4& VP,
                                    const Matrix4& P, const Matrix4& V, CropFace face) {
    if (face == CropFace::None) return;
    
    const auto& cell = GET_CELL(viewer);
    const auto& crop = GET_CROP(viewer);
    if (!cell.valid) return;
    
    // Calculate current crop box
    const Vector3 O = cell.O + cell.A*crop.u0 + cell.B*crop.v0 + cell.C*crop.w0;
    const Vector3 cropA = cell.A * (crop.u1 - crop.u0);
    const Vector3 cropB = cell.B * (crop.v1 - crop.v0);
    const Vector3 cropC = cell.C * (crop.w1 - crop.w0);
    
    // Handle corner highlighting
    if (face >= CropFace::Corner000 && face <= CropFace::Corner111) {
        const Vector3 corners[8] = {
            O, O + cropC, O + cropB, O + cropB + cropC,
            O + cropA, O + cropA + cropC, O + cropA + cropB, O + cropA + cropB + cropC
        };
        
        int cornerIndex = static_cast<int>(face) - static_cast<int>(CropFace::Corner000);
        Vector3 cornerPos = corners[cornerIndex];
        
        const Matrix4 cornerTransform = Matrix4::translation(cornerPos) * Matrix4::scaling(Vector3{0.08f});
        
        GL::Renderer::enable(GL::Renderer::Feature::Blending);
        GL::Renderer::setBlendFunction(GL::Renderer::BlendFunction::SourceAlpha,
                                       GL::Renderer::BlendFunction::OneMinusSourceAlpha);
        GL::Renderer::disable(GL::Renderer::Feature::FaceCulling);
        
        const Color4 cornerColor = (GET_DRAGGED_FACE(viewer) == face) ? 
            Color4{1.0f, 0.8f, 0.0f, 0.8f} :
            Color4{0.2f, 1.0f, 0.2f, 0.6f};
        
        auto& phong = GET_PHONG(viewer);
        auto& sphere = GET_SPHERE(viewer);
        phong.setDiffuseColor(cornerColor)
             .setAmbientColor(Color3{0.3f})
             .setSpecularColor(Color3{0.1f})
             .setProjectionMatrix(P)
             .setTransformationMatrix(V * cornerTransform)
             .setNormalMatrix((V * cornerTransform).rotationScaling())
             .draw(sphere);
        
        GL::Renderer::enable(GL::Renderer::Feature::FaceCulling);
        GL::Renderer::disable(GL::Renderer::Feature::Blending);
        return;
    }

    // Handle face highlighting
    Vector3 corners[4];
    
    switch(face) {
        case CropFace::U0:
            corners[0] = O; corners[1] = O + cropB;
            corners[2] = O + cropB + cropC; corners[3] = O + cropC;
            break;
        case CropFace::U1:
            corners[0] = O + cropA; corners[1] = O + cropA + cropC;
            corners[2] = O + cropA + cropB + cropC; corners[3] = O + cropA + cropB;
            break;
        case CropFace::V0:
            corners[0] = O; corners[1] = O + cropC;
            corners[2] = O + cropA + cropC; corners[3] = O + cropA;
            break;
        case CropFace::V1:
            corners[0] = O + cropB; corners[1] = O + cropB + cropA;
            corners[2] = O + cropB + cropA + cropC; corners[3] = O + cropB + cropC;
            break;
        case CropFace::W0:
            corners[0] = O; corners[1] = O + cropA;
            corners[2] = O + cropA + cropB; corners[3] = O + cropB;
            break;
        case CropFace::W1:
            corners[0] = O + cropC; corners[1] = O + cropC + cropB;
            corners[2] = O + cropC + cropA + cropB; corners[3] = O + cropC + cropA;
            break;
        default:
            return;
    }
    
    GL::Buffer faceVbo;
    faceVbo.setData(Containers::arrayView(corners), GL::BufferUsage::StreamDraw);
    
    const UnsignedShort indices[] = {0, 1, 2, 0, 2, 3};
    GL::Buffer faceIbo;
    faceIbo.setData(Containers::arrayView(indices), GL::BufferUsage::StreamDraw);
    
    GL::Mesh faceMesh{GL::MeshPrimitive::Triangles};
    faceMesh.setCount(6)
            .addVertexBuffer(faceVbo, 0, Shaders::FlatGL3D::Position{})
            .setIndexBuffer(faceIbo, 0, GL::MeshIndexType::UnsignedShort);
    
    GL::Renderer::enable(GL::Renderer::Feature::Blending);
    GL::Renderer::setBlendFunction(GL::Renderer::BlendFunction::SourceAlpha,
                                   GL::Renderer::BlendFunction::OneMinusSourceAlpha);
    GL::Renderer::disable(GL::Renderer::Feature::FaceCulling);
    
    const Color4 highlightColor = (GET_DRAGGED_FACE(viewer) == face) ? 
        Color4{1.0f, 0.5f, 0.0f, 0.4f} :
        Color4{0.0f, 0.8f, 1.0f, 0.3f};
    
    auto& flat = GET_FLAT(viewer);
    flat.setColor(highlightColor)
        .setTransformationProjectionMatrix(VP)
        .draw(faceMesh);
    
    GL::Renderer::enable(GL::Renderer::Feature::FaceCulling);
    GL::Renderer::disable(GL::Renderer::Feature::Blending);
}

void CropSystem::updateFromDrag(MoleculeViewer& viewer, const Vector2i& currentPos) {
    // Implementation of drag update logic
    // This would need access to viewer's crop state and drag parameters
    // You'll need to expose the necessary member variables or use friend declarations
}

Vector3 CropSystem::mouseToWorldRay(const MoleculeViewer& viewer, const Vector2i& mousePos, const Matrix4& VP) {
    // You'll need to access viewer's windowSize() method
    // Implementation similar to your original mouseToWorldRay function
    return Vector3{0.0f}; // Placeholder
}

bool CropSystem::rayPlaneIntersect(const Vector3& rayOrigin, const Vector3& rayDir,
                                  const Vector3& planeOrigin, const Vector3& planeNormal, float& t) {
    const float denom = Math::dot(rayDir, planeNormal);
    if (Math::abs(denom) < 1e-6f) return false;
    
    t = Math::dot(planeOrigin - rayOrigin, planeNormal) / denom;
    return true;
}