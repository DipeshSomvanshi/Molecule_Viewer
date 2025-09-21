#pragma once

#include <Magnum/Math/Vector3.h>
#include <Magnum/Math/Matrix4.h>
#include <Magnum/Math/Vector2.h>

using namespace Magnum;

// Forward declaration
class MoleculeViewer;

namespace CropSystem {
    enum class CropFace { 
        None, U0, U1, V0, V1, W0, W1,
        Corner000, Corner001, Corner010, Corner011,
        Corner100, Corner101, Corner110, Corner111
    };

    CropFace pickFace(const MoleculeViewer& viewer, const Vector2i& mousePos, const Matrix4& VP);
    void renderFaceHighlight(const MoleculeViewer& viewer, const Matrix4& VP, 
                            const Matrix4& P, const Matrix4& V, CropFace face);
    void updateFromDrag(MoleculeViewer& viewer, const Vector2i& currentPos);
    
    Vector3 mouseToWorldRay(const MoleculeViewer& viewer, const Vector2i& mousePos, const Matrix4& VP);
    bool rayPlaneIntersect(const Vector3& rayOrigin, const Vector3& rayDir,
                          const Vector3& planeOrigin, const Vector3& planeNormal, float& t);
}