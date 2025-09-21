/*==============================================================================
  BLOCK 0: Headers and namespaces
  - Keep Trade/MeshData before Primitives so MeshTools::Compile sees the type.
==============================================================================*/
#include <Magnum/Platform/GlfwApplication.h>
#include <Magnum/GL/DefaultFramebuffer.h>
#include <Magnum/GL/Renderer.h>
#include <Magnum/GL/Mesh.h>
#include <Magnum/GL/Buffer.h>
#include <Magnum/Shaders/PhongGL.h>
#include <Magnum/Shaders/FlatGL.h>
#include <Magnum/Trade/MeshData.h>
#include <Magnum/Primitives/UVSphere.h>
#include <Magnum/MeshTools/Compile.h>
#include <Magnum/Math/Matrix4.h>
#include <Magnum/Math/Matrix3.h>
#include <Magnum/Math/Color.h>
#include <Magnum/Math/Constants.h>
#include <Corrade/Containers/ArrayView.h>

#include <chemfiles.hpp>

#include <algorithm>
#include <vector>
#include <string>
#include <utility>
#include <cstdio>

#ifdef _WIN32
  #define NOMINMAX
  #include <windows.h>
  #include <commdlg.h>
#endif

#include <imgui.h>
#include <Magnum/ImGuiIntegration/Context.h>
#include <Magnum/ImGuiIntegration/Context.hpp>

using namespace Magnum;
using namespace Magnum::Math::Literals;

/*==============================================================================
  BLOCK 1: Application class
  - Holds state: geometry, atoms, frame, camera, crop.
  - Owns ImGui context and event handlers.
==============================================================================*/
class MoleculeViewer : public Platform::GlfwApplication {
public:
    explicit MoleculeViewer(const Arguments& args);

    /*---- Face selection and cropping ----*/
    enum class CropFace { 
        None, U0, U1, V0, V1, W0, W1,
        Corner000, Corner001, Corner010, Corner011,
        Corner100, Corner101, Corner110, Corner111
    };

private:

    /*---- Room Environment ----*/
    GL::Mesh _roomFloor{NoCreate};
    GL::Mesh _roomWalls{NoCreate};
    GL::Mesh _roomCeiling{NoCreate};
    GL::Buffer _roomFloorVbo{NoCreate}, _roomFloorIbo{NoCreate};
    GL::Buffer _roomWallsVbo{NoCreate}, _roomWallsIbo{NoCreate};
    GL::Buffer _roomCeilingVbo{NoCreate}, _roomCeilingIbo{NoCreate};
    bool _showRoom = true;

    Vector3 _scaleCenter{0.0f};      // Center point for uniform scaling
    Vector3 _initialCropSize{1.0f};  // Initial crop dimensions when scaling starts

    /*---- Frame (unit cell or AABB) ----*/
    GL::Mesh _frame{NoCreate};           // Original full frame - never changes
    GL::Mesh _cropFrame{NoCreate};       // Crop boundary frame - changes with crop
    GL::Buffer _frameVbo{NoCreate}, _frameIbo{NoCreate};
    GL::Buffer _cropFrameVbo{NoCreate}, _cropFrameIbo{NoCreate};
    bool _showFrame = true;
    
    CropFace _hoveredFace = CropFace::None;
    CropFace _draggedFace = CropFace::None;
    Vector2i _dragStartPos{};
    float _dragStartValue = 0.0f;
    bool _showFaceHighlight = false;

    /*---- Face selection methods ----*/
    CropFace pickFace(const Vector2i& mousePos, const Matrix4& VP) const;
    Vector3 mouseToWorldRay(const Vector2i& mousePos, const Matrix4& VP) const;
    bool rayPlaneIntersect(const Vector3& rayOrigin, const Vector3& rayDir, 
                          const Vector3& planeOrigin, const Vector3& planeNormal, float& t) const;
    void renderFaceHighlight(const Matrix4& VP, const Matrix4& P, const Matrix4& V, CropFace face);
    void updateCropFromDrag(const Vector2i& currentPos);
    
    
    /*---- ImGui ----*/
    ImGuiIntegration::Context _imgui{NoCreate};

    /*---- GPU resources ----*/
    GL::Mesh _sphere;                 // atom sphere mesh
    Shaders::PhongGL _phong;          // lit sphere shader
    Shaders::FlatGL3D _flat;          // colored line shader for frame

    /*---- Atom data ----*/
    std::vector<Vector3> _pos;        // atom positions (world units)
    std::vector<std::string> _elem;   // element symbols

    /*---- Normalization captured on load ----*/
    Vector3 _pivot{0.0f};             // recentering pivot used at load
    float   _scale = 1.0f;            // global scale used at load

    /*---- Camera ----*/
    bool _dragging = false;
    Vector2i _lastPos{};
    float _yawDeg   = 0.0f;
    float _pitchDeg = 0.0f;
    float _dist     = 5.0f;

    /*---- UI toggles (future use kept minimal) ----*/
    enum class RenderMode { BallStick, Spacefill, Stick, Wireframe };
    enum class Coloring  { Element, Chain, Residue, BFactor, Monochrome };
    RenderMode _renderMode = RenderMode::BallStick;
    Coloring   _coloring   = Coloring::Element;
    bool  _showHydrogens = true;
    bool  _showBonds     = true;
    bool  _showAxes      = false;
    bool  _ortho         = false;
    int   _bgTheme       = 0;
    bool  _showDemo      = false;
    bool  _showAbout     = false;
    float _atomScale     = 1.0f;
    float _bondRadius    = 0.03f;

    /*---- Crop (fractional coords inside a triclinic cell) ----*/
    struct Cell {
        Vector3 O{0}, A{1,0,0}, B{0,1,0}, C{0,0,1};
        Matrix3 M{Vector3{1,0,0}, Vector3{0,1,0}, Vector3{0,0,1}};     // columns A,B,C
        Matrix3 invM{Vector3{1,0,0}, Vector3{0,1,0}, Vector3{0,0,1}};
        bool    valid = false;
    };
    struct Crop { float u0=0, u1=1, v0=0, v1=1, w0=0, w1=1; };
    Cell _cell;
    Crop _crop;
    bool _cropMode = false;           // future picking mode
    bool  _fadeAll     = false;  // when true render all atoms with alpha=0.25

    /*---- Core overrides ----*/
    void drawEvent() override;
    void viewportEvent(ViewportEvent& e) override;
    void mousePressEvent(MouseEvent& e) override;
    void mouseReleaseEvent(MouseEvent& e) override;
    void mouseMoveEvent(MouseMoveEvent& e) override;
    void mouseScrollEvent(MouseScrollEvent& e) override;
    void keyPressEvent(KeyEvent& e) override;
    void keyReleaseEvent(KeyEvent& e) override;
    void textInputEvent(TextInputEvent& e) override;

    /*---- IO ----*/
    bool loadXYZ(const std::string& path);
#ifdef _WIN32
    static std::string openFileDialogXYZ();
#endif

    /*---- Small helpers ----*/
    static Color4 elemColor(const std::string& e){
        if(e=="C") return {0.90f, 0.90f, 0.90f, 1.0f};
        if(e=="H") return {0.95f, 0.95f, 0.95f, 1.0f};
        if(e=="O") return {1.00f, 0.20f, 0.20f, 1.0f};
        if(e=="N") return {0.20f, 0.45f, 1.00f, 1.0f};
        if(e=="S") return {1.00f, 0.80f, 0.20f, 1.0f};
        return {0.80f, 0.90f, 1.00f, 1.0f};
    }
    void resetCamera(){
        _yawDeg = 0.0f; _pitchDeg = 0.0f; _dist = 5.0f;
        std::puts("[View] Reset camera");
    }

    /*---- Frame builders ----*/
void buildFrameFromCell(const Vector3& a, const Vector3& b, const Vector3& c, const Vector3& origin){
    const Vector3 p[8] = {
        origin, origin + a, origin + b, origin + a + b,
        origin + c, origin + a + c, origin + b + c, origin + a + b + c
    };
    const UnsignedShort idx[] = {
        0,1, 0,2, 1,3, 2,3,      // bottom
        0,4, 1,5, 2,6, 3,7,      // verticals
        4,5, 4,6, 5,7, 6,7       // top
    };
    
    // Build original frame (never changes after loading)
    if(!_frameVbo.id()) {
        _frameVbo = GL::Buffer{};
        _frameIbo = GL::Buffer{};
        _frameVbo.setData(Containers::arrayView(p), GL::BufferUsage::StaticDraw);
        _frameIbo.setData(Containers::arrayView(idx), GL::BufferUsage::StaticDraw);
        _frame = GL::Mesh{GL::MeshPrimitive::Lines};
        _frame.setCount(Containers::arraySize(idx))
              .addVertexBuffer(_frameVbo, 0, Shaders::FlatGL3D::Position{})
              .setIndexBuffer(_frameIbo, 0, GL::MeshIndexType::UnsignedShort);
    }
}

void createRoomGeometry() {
    const float roomRadius = 200.0f;  // Much larger - 10x bigger
    const float roomHeight = 100.0f;  // Much larger - 10x bigger  
    const int segments = 32;
    
    createFloorGeometry(roomRadius, segments);
    createWallsGeometry(roomRadius, roomHeight, segments);
    createCeilingGeometry(roomRadius, roomHeight, segments);
}

void createFloorGeometry(float radius, int segments) {
    std::vector<Vector3> vertices;
    std::vector<UnsignedShort> indices;
    
    // Center vertex
    vertices.emplace_back(0.0f, -radius * 0.3f, 0.0f); // Floor below molecule
    
    // Create concentric circles for visual interest
    const int rings = 8;
    for(int ring = 0; ring < rings; ++ring) {
        const float ringRadius = radius * (ring + 1) / rings;
        for(int i = 0; i < segments; ++i) {
            const float angle = 2.0f * Constants::pi() * i / segments;
            vertices.emplace_back(
                ringRadius * Math::cos(Rad{angle}),
                -radius * 0.3f,
                ringRadius * Math::sin(Rad{angle})
            );
        }
    }
    
    // Create triangles
    // Center to first ring
    for(int i = 0; i < segments; ++i) {
        indices.push_back(0);
        indices.push_back(1 + i);
        indices.push_back(1 + (i + 1) % segments);
    }
    
    // Ring to ring connections
    for(int ring = 0; ring < rings - 1; ++ring) {
        const int currentRingStart = 1 + ring * segments;
        const int nextRingStart = 1 + (ring + 1) * segments;
        
        for(int i = 0; i < segments; ++i) {
            const int next = (i + 1) % segments;
            
            // First triangle
            indices.push_back(currentRingStart + i);
            indices.push_back(nextRingStart + i);
            indices.push_back(currentRingStart + next);
            
            // Second triangle
            indices.push_back(currentRingStart + next);
            indices.push_back(nextRingStart + i);
            indices.push_back(nextRingStart + next);
        }
    }
    
    _roomFloorVbo = GL::Buffer{};
    _roomFloorIbo = GL::Buffer{};
    _roomFloorVbo.setData(Containers::arrayView(vertices.data(), vertices.size()), GL::BufferUsage::StaticDraw);
    _roomFloorIbo.setData(Containers::arrayView(indices.data(), indices.size()), GL::BufferUsage::StaticDraw);
    
    _roomFloor = GL::Mesh{GL::MeshPrimitive::Triangles};
    _roomFloor.setCount(indices.size())
              .addVertexBuffer(_roomFloorVbo, 0, Shaders::PhongGL::Position{})
              .setIndexBuffer(_roomFloorIbo, 0, GL::MeshIndexType::UnsignedShort);
}

void createWallsGeometry(float radius, float height, int segments) {
    std::vector<Vector3> vertices;
    std::vector<UnsignedShort> indices;
    
    const float floorY = -radius * 0.3f;
    const float ceilingY = floorY + height;
    
    // Create cylinder walls
    for(int i = 0; i < segments; ++i) {
        const float angle = 2.0f * Constants::pi() * i / segments;
        const float x = radius * Math::cos(Rad{angle});
        const float z = radius * Math::sin(Rad{angle});
        
        // Bottom vertex
        vertices.emplace_back(x, floorY, z);
        // Top vertex  
        vertices.emplace_back(x, ceilingY, z);
    }
    
    // Create wall quads
    for(int i = 0; i < segments; ++i) {
        const int next = (i + 1) % segments;
        const int bottomCurrent = i * 2;
        const int topCurrent = i * 2 + 1;
        const int bottomNext = next * 2;
        const int topNext = next * 2 + 1;
        
        // First triangle
        indices.push_back(bottomCurrent);
        indices.push_back(topCurrent);
        indices.push_back(bottomNext);
        
        // Second triangle
        indices.push_back(bottomNext);
        indices.push_back(topCurrent);
        indices.push_back(topNext);
    }
    
    _roomWallsVbo = GL::Buffer{};
    _roomWallsIbo = GL::Buffer{};
    _roomWallsVbo.setData(Containers::arrayView(vertices.data(), vertices.size()), GL::BufferUsage::StaticDraw);
    _roomWallsIbo.setData(Containers::arrayView(indices.data(), indices.size()), GL::BufferUsage::StaticDraw);
    
    _roomWalls = GL::Mesh{GL::MeshPrimitive::Triangles};
    _roomWalls.setCount(indices.size())
              .addVertexBuffer(_roomWallsVbo, 0, Shaders::PhongGL::Position{})
              .setIndexBuffer(_roomWallsIbo, 0, GL::MeshIndexType::UnsignedShort);
}

void createCeilingGeometry(float radius, float height, int segments) {
    std::vector<Vector3> vertices;
    std::vector<UnsignedShort> indices;
    
    const float ceilingY = -radius * 0.3f + height;
    
    // Center vertex
    vertices.emplace_back(0.0f, ceilingY, 0.0f);
    
    // Outer ring
    for(int i = 0; i < segments; ++i) {
        const float angle = 2.0f * Constants::pi() * i / segments;
        vertices.emplace_back(
            radius * Math::cos(Rad{angle}),
            ceilingY,
            radius * Math::sin(Rad{angle})
        );
    }
    
    // Create triangles (reverse winding for ceiling)
    for(int i = 0; i < segments; ++i) {
        indices.push_back(0);
        indices.push_back(1 + (i + 1) % segments);
        indices.push_back(1 + i);
    }
    
    _roomCeilingVbo = GL::Buffer{};
    _roomCeilingIbo = GL::Buffer{};
    _roomCeilingVbo.setData(Containers::arrayView(vertices.data(), vertices.size()), GL::BufferUsage::StaticDraw);
    _roomCeilingIbo.setData(Containers::arrayView(indices.data(), indices.size()), GL::BufferUsage::StaticDraw);    
    _roomCeiling = GL::Mesh{GL::MeshPrimitive::Triangles};
    _roomCeiling.setCount(indices.size())
                .addVertexBuffer(_roomCeilingVbo, 0, Shaders::PhongGL::Position{})
                .setIndexBuffer(_roomCeilingIbo, 0, GL::MeshIndexType::UnsignedShort);
}

void buildCropFrameFromCell(const Vector3& a, const Vector3& b, const Vector3& c, const Vector3& origin){
    const Vector3 p[8] = {
        origin, origin + a, origin + b, origin + a + b,
        origin + c, origin + a + c, origin + b + c, origin + a + b + c
    };
    const UnsignedShort idx[] = {
        0,1, 0,2, 1,3, 2,3,      // bottom
        0,4, 1,5, 2,6, 3,7,      // verticals
        4,5, 4,6, 5,7, 6,7       // top
    };
    
    if(!_cropFrameVbo.id()) _cropFrameVbo = GL::Buffer{};
    if(!_cropFrameIbo.id()) _cropFrameIbo = GL::Buffer{};
    
    _cropFrameVbo.setData(Containers::arrayView(p), GL::BufferUsage::DynamicDraw);
    _cropFrameIbo.setData(Containers::arrayView(idx), GL::BufferUsage::StaticDraw);
    _cropFrame = GL::Mesh{GL::MeshPrimitive::Lines};
    _cropFrame.setCount(Containers::arraySize(idx))
              .addVertexBuffer(_cropFrameVbo, 0, Shaders::FlatGL3D::Position{})
              .setIndexBuffer(_cropFrameIbo, 0, GL::MeshIndexType::UnsignedShort);
}

    /*---- Cell + crop utils ----*/
    void setCell(const Vector3& O, const Vector3& A, const Vector3& B, const Vector3& C){
        _cell.O = O; _cell.A = A; _cell.B = B; _cell.C = C;
        _cell.M = Matrix3{A, B, C};                 // columns
        _cell.invM = _cell.M.inverted();
        _cell.valid = true;
    }
    Vector3 frac(const Vector3& X) const { return _cell.invM * (X - _cell.O); }
    bool insideFrac(const Vector3& q) const {
        return q.x() >= _crop.u0 && q.x() <= _crop.u1 &&
               q.y() >= _crop.v0 && q.y() <= _crop.v1 &&
               q.z() >= _crop.w0 && q.z() <= _crop.w1;
    }
    void resetCrop(){ _crop = {}; _crop.u1=_crop.v1=_crop.w1=1.0f; }

    void rebuildFrameFromCrop(){
    if(!_cell.valid) return;
    const Vector3 O = _cell.O + _cell.A*_crop.u0 + _cell.B*_crop.v0 + _cell.C*_crop.w0;
    const Vector3 A = _cell.A*(_crop.u1 - _crop.u0);
    const Vector3 B = _cell.B*(_crop.v1 - _crop.v0);
    const Vector3 C = _cell.C*(_crop.w1 - _crop.w0);
    buildCropFrameFromCell(A, B, C, O);  // Build crop frame, not original frame
}

};

/*==============================================================================
  BLOCK 2: Construction
  - Window + GL setup
  - White background
  - Build the sphere and shaders
  - Set up ImGui
==============================================================================*/
MoleculeViewer::MoleculeViewer(const Arguments& args)
: Platform::GlfwApplication{
    args,
    Configuration{}
        .setTitle("Molecule Viewer")
        .setSize({1160, 720})
        .setWindowFlags(Configuration::WindowFlag::Resizable),
    GLConfiguration{}.setSampleCount(8)
}
{
    GL::Renderer::setClearColor(Color4{0.98f, 0.98f, 0.98f, 1.0f}); // Very light gray instead of pure white
    _sphere = MeshTools::compile(Primitives::uvSphereSolid(16, 32));
    _phong  = Shaders::PhongGL{ Shaders::PhongGL::Configuration{}.setLightCount(3) };
    _flat   = Shaders::FlatGL3D{};
    GL::Renderer::enable(GL::Renderer::Feature::DepthTest);
    GL::Renderer::enable(GL::Renderer::Feature::Multisampling);
    
    // Create room geometry
    createRoomGeometry();
    
    ImGui::CreateContext();
    ImGui::StyleColorsLight();
    ImGui::GetIO().Fonts->AddFontDefault();
    _imgui = ImGuiIntegration::Context{
        *ImGui::GetCurrentContext(),
        Vector2{windowSize()},
        windowSize(),
        framebufferSize()
    };
    _imgui.relayout(Vector2{windowSize()}, windowSize(), framebufferSize());
    try { (void)loadXYZ("molecules/gas.xyz"); } catch(...) {}
}

MoleculeViewer::CropFace MoleculeViewer::pickFace(const Vector2i& mousePos, const Matrix4& VP) const {
    if (!_cell.valid || !_cropMode) return CropFace::None;
    
    // Get camera position in world space
    const Matrix4 invV = (Matrix4::translation(Vector3::zAxis(-_dist)) *
                         Matrix4::rotationY(Deg{_yawDeg}) *
                         Matrix4::rotationX(Deg{_pitchDeg})).inverted();
    const Vector3 rayOrigin = invV.translation();
    const Vector3 rayDir = mouseToWorldRay(mousePos, VP);
    
    float closestT = Constants::inf();
    CropFace closestFace = CropFace::None;
    
    // Calculate current crop box
    const Vector3 O = _cell.O + _cell.A*_crop.u0 + _cell.B*_crop.v0 + _cell.C*_crop.w0;
    const Vector3 cropA = _cell.A * (_crop.u1 - _crop.u0);
    const Vector3 cropB = _cell.B * (_crop.v1 - _crop.v0);  
    const Vector3 cropC = _cell.C * (_crop.w1 - _crop.w0);
    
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
    const float cornerRadius = 0.1f; // Adjust for easier/harder corner selection
    for (int i = 0; i < 8; ++i) {
        const Vector3 toCorner = corners[i] - rayOrigin;
        const float projLength = Math::dot(toCorner, rayDir);
        
        if (projLength > 0.0f) { // In front of camera
            const Vector3 closestPoint = rayOrigin + projLength * rayDir;
            const float distance = (closestPoint - corners[i]).length();
            
            if (distance < cornerRadius && projLength < closestT) {
                closestT = projLength;
                closestFace = cornerTypes[i];
            }
        }
    }
    
    // If no corner selected, check faces (existing code)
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

// Add face geometry creation and rendering:
void MoleculeViewer::renderFaceHighlight(const Matrix4& VP, const Matrix4& P, const Matrix4& V, CropFace face) {
    if (face == CropFace::None || !_cell.valid) return;
    
    // Calculate current crop box
    const Vector3 O = _cell.O + _cell.A*_crop.u0 + _cell.B*_crop.v0 + _cell.C*_crop.w0;
    const Vector3 cropA = _cell.A * (_crop.u1 - _crop.u0);
    const Vector3 cropB = _cell.B * (_crop.v1 - _crop.v0);  
    const Vector3 cropC = _cell.C * (_crop.w1 - _crop.w0);
    
    // Handle corner highlighting
    if (face >= CropFace::Corner000 && face <= CropFace::Corner111) {
        const Vector3 corners[8] = {
            O, O + cropC, O + cropB, O + cropB + cropC,
            O + cropA, O + cropA + cropC, O + cropA + cropB, O + cropA + cropB + cropC
        };
        
        int cornerIndex = static_cast<int>(face) - static_cast<int>(CropFace::Corner000);
        Vector3 cornerPos = corners[cornerIndex];
        
        // Render corner as a small sphere highlight
        const Matrix4 cornerTransform = Matrix4::translation(cornerPos) * Matrix4::scaling(Vector3{0.08f});
        
        GL::Renderer::enable(GL::Renderer::Feature::Blending);
        GL::Renderer::setBlendFunction(GL::Renderer::BlendFunction::SourceAlpha,
                                       GL::Renderer::BlendFunction::OneMinusSourceAlpha);
        GL::Renderer::disable(GL::Renderer::Feature::FaceCulling);
        
        const Color4 cornerColor = (_draggedFace == face) ? 
            Color4{1.0f, 0.8f, 0.0f, 0.8f} :  // Bright yellow when dragging
            Color4{0.2f, 1.0f, 0.2f, 0.6f};   // Green when hovering
        
        _phong.setDiffuseColor(cornerColor)
              .setAmbientColor(Color3{0.3f})
              .setSpecularColor(Color3{0.1f})
              .setProjectionMatrix(P)
              .setTransformationMatrix(V * cornerTransform)
              .setNormalMatrix((V * cornerTransform).rotationScaling())
              .draw(_sphere);
        
        GL::Renderer::enable(GL::Renderer::Feature::FaceCulling);
        GL::Renderer::disable(GL::Renderer::Feature::Blending);
        return;
    }

    // Handle face highlighting (existing code)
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
    
    // Render face highlight (existing code)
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
    
    const Color4 highlightColor = (_draggedFace == face) ? 
        Color4{1.0f, 0.5f, 0.0f, 0.4f} :
        Color4{0.0f, 0.8f, 1.0f, 0.3f};
    
    _flat.setColor(highlightColor)
         .setTransformationProjectionMatrix(VP)
         .draw(faceMesh);
    
    GL::Renderer::enable(GL::Renderer::Feature::FaceCulling);
    GL::Renderer::disable(GL::Renderer::Feature::Blending);
}


// Improved drag sensitivity based on face normal:

void MoleculeViewer::updateCropFromDrag(const Vector2i& currentPos) {
    if (_draggedFace == CropFace::None) return;
    
    const Vector2i delta = currentPos - _dragStartPos;
    const float sensitivity = 0.001f;
    
    // Handle corner scaling
    if (_draggedFace >= CropFace::Corner000 && _draggedFace <= CropFace::Corner111) {
        const float scaleChange = -float(delta.x() + delta.y()) * sensitivity * 2.0f; // 2x sensitivity for scaling
        const float scaleFactor = Math::max(0.1f, 1.0f + scaleChange); // Minimum 10% of original size
        
        // Calculate new crop dimensions centered around _scaleCenter
        const Vector3 currentCenter = Vector3{(_crop.u0 + _crop.u1) * 0.5f, 
                                             (_crop.v0 + _crop.v1) * 0.5f, 
                                             (_crop.w0 + _crop.w1) * 0.5f};
        
        const Vector3 newSize = _initialCropSize * scaleFactor;
        const Vector3 halfSize = newSize * 0.5f;
        
        // Update crop parameters
        _crop.u0 = Math::max(0.0f, currentCenter.x() - halfSize.x());
        _crop.u1 = Math::min(1.0f, currentCenter.x() + halfSize.x());
        _crop.v0 = Math::max(0.0f, currentCenter.y() - halfSize.y());
        _crop.v1 = Math::min(1.0f, currentCenter.y() + halfSize.y());
        _crop.w0 = Math::max(0.0f, currentCenter.z() - halfSize.z());
        _crop.w1 = Math::min(1.0f, currentCenter.z() + halfSize.z());
        
        rebuildFrameFromCrop();
        return;
    }
    
    // Handle face dragging (existing code)
    const float deltaValue = -float(delta.x() + delta.y()) * sensitivity;
    float newValue = Math::clamp(_dragStartValue + deltaValue, 0.0f, 1.0f);
    
    switch (_draggedFace) {
        case CropFace::U0: _crop.u0 = Math::min(newValue, _crop.u1 - 1e-3f); break;
        case CropFace::U1: _crop.u1 = Math::max(newValue, _crop.u0 + 1e-3f); break;
        case CropFace::V0: _crop.v0 = Math::min(newValue, _crop.v1 - 1e-3f); break;
        case CropFace::V1: _crop.v1 = Math::max(newValue, _crop.v0 + 1e-3f); break;
        case CropFace::W0: _crop.w0 = Math::min(newValue, _crop.w1 - 1e-3f); break;
        case CropFace::W1: _crop.w1 = Math::max(newValue, _crop.w0 + 1e-3f); break;
        default: break;
    }
    
    rebuildFrameFromCrop();
}

Vector3 MoleculeViewer::mouseToWorldRay(const Vector2i& mousePos, const Matrix4& VP) const {
    const Vector2 windowSize = Vector2{this->windowSize()};
    const Vector2 normalized = Vector2{mousePos} / windowSize * 2.0f - Vector2{1.0f};
    const Vector2 flippedY = {normalized.x(), -normalized.y()};
    
    // Unproject to get world ray direction
    const Matrix4 invVP = VP.inverted();
    const Vector4 nearPoint = invVP * Vector4{flippedY.x(), flippedY.y(), -1.0f, 1.0f};
    const Vector4 farPoint = invVP * Vector4{flippedY.x(), flippedY.y(), 1.0f, 1.0f};
    
    const Vector3 rayDir = (farPoint.xyz()/farPoint.w() - nearPoint.xyz()/nearPoint.w()).normalized();
    return rayDir;
}

bool MoleculeViewer::rayPlaneIntersect(const Vector3& rayOrigin, const Vector3& rayDir,
                                      const Vector3& planeOrigin, const Vector3& planeNormal, float& t) const {
    const float denom = Math::dot(rayDir, planeNormal);
    if (Math::abs(denom) < 1e-6f) return false; // Ray parallel to plane
    
    t = Math::dot(planeOrigin - rayOrigin, planeNormal) / denom;
    return true;
}

/*==============================================================================
  BLOCK 3: File load (XYZ via chemfiles)
  - Read atoms
  - Detect unit cell if present
  - Normalize to fit view
  - Define triclinic cell for cropping + build initial frame
==============================================================================*/
bool MoleculeViewer::loadXYZ(const std::string& path){
    try{
        chemfiles::Trajectory t(path);
        chemfiles::Frame f = t.read();
        auto& p   = f.positions();
        auto& top = f.topology();

        _pos.clear(); _elem.clear();
        _pos.reserve(p.size()); _elem.reserve(p.size());
        for(size_t i=0;i<p.size();++i){
            _pos.emplace_back(float(p[i][0]), float(p[i][1]), float(p[i][2]));
            _elem.emplace_back(top[i].type());
        }

        bool haveCell = false;
        Vector3 aVec{}, bVec{}, cVec{};
        {
            const auto cell = f.cell();
            if(cell.volume() > 0.0){
                const auto M = cell.matrix();          // rows A,B,C
                aVec = Vector3{float(M[0][0]), float(M[0][1]), float(M[0][2])};
                bVec = Vector3{float(M[1][0]), float(M[1][1]), float(M[1][2])};
                cVec = Vector3{float(M[2][0]), float(M[2][1]), float(M[2][2])};
                haveCell = true;
            }
        }

        /* pick pivot: cell center if available, else centroid */
        Vector3 pivot{0.0f};
        if(haveCell) pivot = 0.5f*(aVec + bVec + cVec);
        else {
            for(const auto& v:_pos) pivot += v;
            if(!_pos.empty()) pivot /= Float(_pos.size());
        }

        /* scale so content fits ~1.6 units radius */
        Float maxr = 1.0f;
        for(const auto& v:_pos) maxr = Math::max(maxr, (v - pivot).length());
        if(haveCell){
            maxr = Math::max(maxr, (aVec - pivot).length());
            maxr = Math::max(maxr, (bVec - pivot).length());
            maxr = Math::max(maxr, (cVec - pivot).length());
            maxr = Math::max(maxr, (aVec+bVec+cVec - pivot).length());
        }
        const Float s = 1.6f / Math::max(1.0f, maxr);
        _pivot = pivot;
        _scale = s;

        /* apply normalization to atoms */
        for(auto& v:_pos) v = (v - pivot) * s;

        /* define cell consistent with scaled atoms */
        if(haveCell){
            const Vector3 O = (Vector3{0.0f} - _pivot) * _scale;
            setCell(O, aVec*_scale, bVec*_scale, cVec*_scale);
            // Build original frame from full cell
            buildFrameFromCell(aVec*_scale, bVec*_scale, cVec*_scale, O);
        } else {
            Vector3 minP{Constants::inf()}, maxP{-Constants::inf()};
            for(const auto& v:_pos){ minP = Math::min(minP, v); maxP = Math::max(maxP, v); }
            const Vector3 A = {maxP.x() - minP.x(), 0, 0};
            const Vector3 B = {0, maxP.y() - minP.y(), 0};
            const Vector3 C = {0, 0, maxP.z() - minP.z()};
            setCell(minP, A, B, C);
            // Build original frame from full AABB
            buildFrameFromCell(A, B, C, minP);
        }
        resetCrop();
        rebuildFrameFromCrop();
        return true;
    }catch(const std::exception& e){
        Error{} << "XYZ load failed:" << e.what();
        return false;
    }
}

/*==============================================================================
  BLOCK 4: Native file dialog (Windows only)
==============================================================================*/
#ifdef _WIN32
std::string MoleculeViewer::openFileDialogXYZ(){
    wchar_t file[MAX_PATH] = L"";
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFilter = L"XYZ files (*.xyz)\0*.xyz\0All files (*.*)\0*.*\0";
    ofn.lpstrFile   = file;
    ofn.nMaxFile    = MAX_PATH;
    ofn.Flags       = OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;
    if(GetOpenFileNameW(&ofn)){
        int len = WideCharToMultiByte(CP_UTF8,0,file,-1,nullptr,0,nullptr,nullptr);
        std::string out(len-1,'\0');
        WideCharToMultiByte(CP_UTF8,0,file,-1,out.data(),len,nullptr,nullptr);
        return out;
    }
    return {};
}
#endif

/*==============================================================================
  BLOCK 5: Event handlers (viewport, mouse, wheel, keys, text)
==============================================================================*/
void MoleculeViewer::viewportEvent(ViewportEvent& e){
    GL::defaultFramebuffer.setViewport({{}, e.framebufferSize()});
    _imgui.relayout(Vector2{e.windowSize()}, e.windowSize(), e.framebufferSize());
}

void MoleculeViewer::mousePressEvent(MouseEvent& e){
    if(_imgui.handleMousePressEvent(e)) return;
    
    if(e.button() == MouseEvent::Button::Left){
        if (_cropMode && _hoveredFace != CropFace::None) {
            _draggedFace = _hoveredFace;
            _dragStartPos = e.position();
            
            // Store initial values for scaling
            if (_draggedFace >= CropFace::Corner000 && _draggedFace <= CropFace::Corner111) {
                _scaleCenter = Vector3{(_crop.u0 + _crop.u1) * 0.5f, 
                                      (_crop.v0 + _crop.v1) * 0.5f, 
                                      (_crop.w0 + _crop.w1) * 0.5f};
                _initialCropSize = Vector3{_crop.u1 - _crop.u0, 
                                          _crop.v1 - _crop.v0, 
                                          _crop.w1 - _crop.w0};
            } else {
                // Store starting value for face dragging
                switch (_draggedFace) {
                    case CropFace::U0: _dragStartValue = _crop.u0; break;
                    case CropFace::U1: _dragStartValue = _crop.u1; break;
                    case CropFace::V0: _dragStartValue = _crop.v0; break;
                    case CropFace::V1: _dragStartValue = _crop.v1; break;
                    case CropFace::W0: _dragStartValue = _crop.w0; break;
                    case CropFace::W1: _dragStartValue = _crop.w1; break;
                    default: break;
                }
            }
            e.setAccepted();
        } else {
            _dragging = true;
            _lastPos = e.position();
            e.setAccepted();
        }
    }
}

void MoleculeViewer::mouseReleaseEvent(MouseEvent& e){
    if(_imgui.handleMouseReleaseEvent(e)) return;
    
    if(e.button() == MouseEvent::Button::Left){
        if (_draggedFace != CropFace::None) {
            _draggedFace = CropFace::None;
        } else {
            _dragging = false;
        }
        e.setAccepted();
    }
}

void MoleculeViewer::mouseMoveEvent(MouseMoveEvent& e){
    if(_imgui.handleMouseMoveEvent(e)) return;
    
    const Vector2i currentPos = e.position();
    
    if (_draggedFace != CropFace::None) {
        // Handle face dragging
        updateCropFromDrag(currentPos);
        redraw();
        e.setAccepted();
    } else if (_cropMode) {
        // Update hovered face for highlighting
        const Matrix4 P = _ortho ? 
            Matrix4::orthographicProjection({2.5f*Vector2{windowSize()}.aspectRatio(), 2.5f}, 0.01f, 100.0f) :
            Matrix4::perspectiveProjection(Deg{35.0f}, Vector2{windowSize()}.aspectRatio(), 0.01f, 100.0f);
        const Matrix4 V = Matrix4::translation(Vector3::zAxis(-_dist)) *
                         Matrix4::rotationY(Deg{_yawDeg}) * Matrix4::rotationX(Deg{_pitchDeg});
        
        _hoveredFace = pickFace(currentPos, P * V);
        redraw();
        e.setAccepted();
    } else if (_dragging) {
        // Normal camera movement
        const Vector2i d = currentPos - _lastPos;
        _lastPos = currentPos;
        _yawDeg   += float(d.x()) * 0.3f;
        _pitchDeg += float(d.y()) * 0.3f;
        _pitchDeg = Math::clamp(_pitchDeg, -89.0f, 89.0f);
        redraw();
        e.setAccepted();
    }
}

void MoleculeViewer::mouseScrollEvent(MouseScrollEvent& e){
    if(_imgui.handleMouseScrollEvent(e)) { e.setAccepted(); return; }
    _dist = Math::clamp(_dist - float(e.offset().y())*0.5f, 1.0f, 50.0f);
    redraw(); e.setAccepted();
}

void MoleculeViewer::keyPressEvent(KeyEvent& e){
    if(_imgui.handleKeyPressEvent(e)) return;

    /* toggle frame with F (no modifiers) */
    if(e.key()==KeyEvent::Key::F &&
       !(e.modifiers() & (KeyEvent::Modifier::Ctrl|KeyEvent::Modifier::Alt|KeyEvent::Modifier::Shift))){
        _showFrame = !_showFrame; redraw(); e.setAccepted(); return;
    }

    /* toggle crop mode with C (no modifiers) */
    if(e.key()==KeyEvent::Key::C &&
       !(e.modifiers() & (KeyEvent::Modifier::Ctrl|KeyEvent::Modifier::Alt|KeyEvent::Modifier::Shift))){
        _cropMode = !_cropMode; 
        std::puts(_cropMode ? "[Crop] Crop mode enabled" : "[Crop] Crop mode disabled");
        redraw(); e.setAccepted(); return;
    }

#ifdef _WIN32
    if(e.key()==KeyEvent::Key::O && (e.modifiers() & KeyEvent::Modifier::Ctrl)){
        if(auto p = openFileDialogXYZ(); !p.empty()) loadXYZ(p);
        e.setAccepted(); return;
    }
#endif
}

void MoleculeViewer::keyReleaseEvent(KeyEvent& e){
    if(_imgui.handleKeyReleaseEvent(e)) return;
}

void MoleculeViewer::textInputEvent(TextInputEvent& e){
    if(_imgui.handleTextInputEvent(e)) return;
}

/*==============================================================================
  BLOCK 6: Draw loop
  - Build UI
  - Build camera and lights
  - Draw frame
  - Two-pass atoms: inside solid, outside translucent (sorted)
  - Draw ImGui
==============================================================================*/
void MoleculeViewer::drawEvent() {
    /*--- clear ---*/
    GL::defaultFramebuffer.clear(GL::FramebufferClear::Color|GL::FramebufferClear::Depth);

    /*--- begin ImGui frame ---*/
    _imgui.newFrame();

    /*--- menu bar ---*/
    if(ImGui::BeginMainMenuBar()){
        if(ImGui::BeginMenu("File")){
#ifdef _WIN32
            if(ImGui::MenuItem("Open…", "Ctrl+O")){
                if(auto p = openFileDialogXYZ(); !p.empty()) loadXYZ(p);
            }
#else
            ImGui::MenuItem("Open…", "Ctrl+O", false, false);
#endif
            if(ImGui::MenuItem("Exit")) std::exit(0);
            ImGui::EndMenu();
        }

        if(ImGui::BeginMenu("View")){
            if(ImGui::MenuItem("Reset camera")) resetCamera();
            ImGui::MenuItem("Show frame", "F", &_showFrame);
            ImGui::MenuItem("Show room environment", nullptr, &_showRoom); 
            ImGui::MenuItem("Fade whole object", nullptr, &_fadeAll);
            ImGui::Separator();
            if(ImGui::BeginMenu("Projection")){
                bool persp = !_ortho, ortho = _ortho;
                if(ImGui::MenuItem("Perspective", nullptr, persp)) _ortho = false;
                if(ImGui::MenuItem("Orthographic", nullptr, ortho)) _ortho = true;
                ImGui::EndMenu();
            }
            ImGui::EndMenu();
        }

        if(ImGui::BeginMenu("Crop")){
            ImGui::MenuItem("Enable crop mode", "C", &_cropMode); 
            if(ImGui::MenuItem("Reset crop", "R")) { resetCrop(); rebuildFrameFromCrop(); }
            bool changed = false;
            changed |= ImGui::SliderFloat("u0", &_crop.u0, 0.0f, _crop.u1 - 1e-3f, "%.3f");
            changed |= ImGui::SliderFloat("u1", &_crop.u1, _crop.u0 + 1e-3f, 1.0f, "%.3f");
            changed |= ImGui::SliderFloat("v0", &_crop.v0, 0.0f, _crop.v1 - 1e-3f, "%.3f");
            changed |= ImGui::SliderFloat("v1", &_crop.v1, _crop.v0 + 1e-3f, 1.0f, "%.3f");
            changed |= ImGui::SliderFloat("w0", &_crop.w0, 0.0f, _crop.w1 - 1e-3f, "%.3f");
            changed |= ImGui::SliderFloat("w1", &_crop.w1, _crop.w0 + 1e-3f, 1.0f, "%.3f");
            if(changed) rebuildFrameFromCrop();
            ImGui::EndMenu();
        }

        if(ImGui::BeginMenu("Help")){
            ImGui::MenuItem("ImGui Demo", "F1", &_showDemo);
            if(ImGui::MenuItem("About")) _showAbout = true;
            ImGui::EndMenu();
        }
        ImGui::EndMainMenuBar();
    }

    if(_showDemo) ImGui::ShowDemoWindow(&_showDemo);
    if(_showAbout){
        if(ImGui::Begin("About Molecule Viewer", &_showAbout, ImGuiWindowFlags_AlwaysAutoResize)){
            ImGui::TextUnformatted("Molecule Viewer\nFrame + crop + two-pass alpha.");
        }
        ImGui::End();
    }

    /*--- camera ---*/
    const float aspect = Vector2{windowSize()}.aspectRatio();
    const Deg fov{35.0f};
    Matrix4 P = _ortho
        ? Matrix4::orthographicProjection({2.5f*aspect, 2.5f}, 0.01f, 100.0f)
        : Matrix4::perspectiveProjection(fov, aspect, 0.01f, 100.0f);

    const Matrix4 V =
        Matrix4::translation(Vector3::zAxis(-_dist)) *
        Matrix4::rotationY(Deg{_yawDeg}) *
        Matrix4::rotationX(Deg{_pitchDeg});

    /*--- lights in view space ---*/
    const Vector4 lightsVs[] = {
        Vector4{Vector3{-0.6f, -0.3f, -1.0f}.normalized(), 0.0f},
        Vector4{Vector3{ +0.8f, -0.1f, -1.0f}.normalized(), 0.0f},
        Vector4{Vector3{  0.0f, +0.2f, +1.0f}.normalized(), 0.0f}
    };
    const Color3 colors[] = {
        1.00f*Color3{1.0f,0.98f,0.95f},
        0.40f*Color3{1.0f,1.0f,1.0f},
        0.80f*Color3{1.0f,1.0f,1.0f}
    };
    _phong.setLightPositions(Containers::arrayView(lightsVs))
          .setLightColors(Containers::arrayView(colors))
          .setShininess(48.0f);

// Fix the room rendering in drawEvent() to stay fixed in world space

if(_showRoom) {
    // Save current matrices
    Matrix4 originalP = P;
    
    // Create infinite projection matrix by setting far plane to infinity
    Matrix4 skyboxP = Matrix4::perspectiveProjection(Deg{35.0f}, 
        Vector2{windowSize()}.aspectRatio(), 0.01f, Constants::inf());
    
    // Remove translation from view matrix (rotation only)
    Matrix4 skyboxV = V;
    skyboxV.translation() = Vector3{0.0f};
    
    // Disable depth testing and writing for skybox
    GL::Renderer::disable(GL::Renderer::Feature::DepthTest);
    GL::Renderer::setDepthMask(false);
    
    // Render room at infinite distance
    _phong.setAmbientColor(Color3{0.15f})
          .setSpecularColor(Color3{0.05f})
          .setShininess(8.0f)
          .setDiffuseColor(Color4{0.95f, 0.95f, 0.97f, 1.0f})
          .setProjectionMatrix(skyboxP)  // Infinite projection
          .setTransformationMatrix(skyboxV)  // Rotation-only view
          .setNormalMatrix(skyboxV.rotationScaling())
          .draw(_roomFloor);
    
    _phong.setAmbientColor(Color3{0.12f})
          .setSpecularColor(Color3{0.02f})
          .setShininess(4.0f)
          .setDiffuseColor(Color4{0.97f, 0.97f, 0.98f, 1.0f})
          .setProjectionMatrix(skyboxP)
          .setTransformationMatrix(skyboxV)
          .setNormalMatrix(skyboxV.rotationScaling())
          .draw(_roomWalls);
    
    _phong.setAmbientColor(Color3{0.18f})
          .setSpecularColor(Color3{0.01f})
          .setShininess(2.0f)
          .setDiffuseColor(Color4{0.98f, 0.98f, 0.99f, 1.0f})
          .setProjectionMatrix(skyboxP)
          .setTransformationMatrix(skyboxV)
          .setNormalMatrix(skyboxV.rotationScaling())
          .draw(_roomCeiling);
    
    // Restore depth state for molecule rendering
    GL::Renderer::enable(GL::Renderer::Feature::DepthTest);
    GL::Renderer::setDepthMask(true);
}

/* depth func tolerant to equal z to reduce cracks on tight surfaces */
    GL::Renderer::setDepthFunction(GL::Renderer::DepthFunction::LessOrEqual);

    /*--- 3D: frame + two-pass atoms ---*/
    GL::Renderer::setDepthMask(true);
    GL::Renderer::enable(GL::Renderer::Feature::DepthTest);
    GL::Renderer::disable(GL::Renderer::Feature::Blending);
    GL::Renderer::enable(GL::Renderer::Feature::FaceCulling);

    /* frame draw */
    if(_showFrame && _frame.id()){
        // Draw original frame (prominent, never changes)
        GL::Renderer::setLineWidth(2.5f);  // Thicker line for prominence
        _flat.setColor(Color4{0.1f, 0.1f, 0.15f, 1.0f})  // Darker, more prominent
            .setTransformationProjectionMatrix(P*V)
            .draw(_frame);
    }

    if(_cropMode && _cropFrame.id()){
    GL::Renderer::setLineWidth(1.5f);  // Thinner than original frame
    _flat.setColor(Color4{0.8f, 0.2f, 0.2f, 1.0f})  // Red color for crop boundary
         .setTransformationProjectionMatrix(P*V)
         .draw(_cropFrame);
    }

    /* atom draw helper */
    auto drawAtom = [&](std::size_t i, float alpha){
        const float r = 0.045f*_atomScale;
        const Matrix4 M  = Matrix4::translation(_pos[i]) * Matrix4::scaling(Vector3{r});
        const Matrix4 MV = V * M;
        const Color4 base = elemColor(_elem[i]);
        _phong.setDiffuseColor(Color4{base.rgb(), alpha})
              .setProjectionMatrix(P)
              .setTransformationMatrix(MV)
              .setNormalMatrix(MV.rotationScaling())
              .draw(_sphere);
    };

if (_cropMode && _hoveredFace != CropFace::None) {
    renderFaceHighlight(P * V, P, V, _hoveredFace);  
}

/* atoms: depth-based cutaway to reveal internal structure */
if(_pos.empty()){
    // Default sphere when no atoms loaded
    const Matrix4 M  = Matrix4::scaling(Vector3{0.35f});
    const Matrix4 MV = V * M;
    _phong.setAmbientColor(Color3{0.02f}).setSpecularColor(Color3{0.3f});
    _phong.setDiffuseColor(Color4{0.8f,0.8f,0.9f, 1.0f})
          .setProjectionMatrix(P)
          .setTransformationMatrix(MV)
          .setNormalMatrix(MV.rotationScaling())
          .draw(_sphere);
}
else if(_fadeAll){
    /* CUTAWAY MODE: Only render atoms closer than a certain distance to camera */
    
    // Calculate distances and find cutaway threshold
    std::vector<std::pair<float,std::size_t>> distances;
    distances.reserve(_pos.size());
    
    for(std::size_t i=0; i<_pos.size(); ++i){
        const Vector3 worldPos = _pos[i];
        const Vector3 viewPos = (V * Vector4{worldPos, 1.0f}).xyz();
        const float dist = viewPos.length();
        distances.emplace_back(dist, i);
    }
    
    // Sort by distance (closest first)
    std::sort(distances.begin(), distances.end(),
              [](const auto& a, const auto& b){ return a.first < b.first; });
    
    // Only render the closest 60% of atoms (adjust this percentage as needed)
    const std::size_t cutoffCount = static_cast<std::size_t>(_pos.size() * 0.6f);
    
    // Normal solid rendering for visible atoms
    GL::Renderer::setDepthMask(true);
    GL::Renderer::enable(GL::Renderer::Feature::DepthTest);
    GL::Renderer::disable(GL::Renderer::Feature::Blending);
    GL::Renderer::enable(GL::Renderer::Feature::FaceCulling);
    
    _phong.setAmbientColor(Color3{0.02f}).setSpecularColor(Color3{0.3f});
    
    for(std::size_t idx = 0; idx < cutoffCount && idx < distances.size(); ++idx){
        const std::size_t i = distances[idx].second;
        const float r = 0.045f * _atomScale;
        const Matrix4 M  = Matrix4::translation(_pos[i]) * Matrix4::scaling(Vector3{r});
        const Matrix4 MV = V * M;
        const Color4 base = elemColor(_elem[i]);
        
        _phong.setDiffuseColor(Color4{base.rgb(), 1.0f})
              .setProjectionMatrix(P)
              .setTransformationMatrix(MV)
              .setNormalMatrix(MV.rotationScaling())
              .draw(_sphere);
    }
}
else if(_cell.valid){
    /* CROP MODE: Inside solid, outside hidden completely */
    
    GL::Renderer::setDepthMask(true);
    GL::Renderer::enable(GL::Renderer::Feature::DepthTest);
    GL::Renderer::disable(GL::Renderer::Feature::Blending);
    GL::Renderer::enable(GL::Renderer::Feature::FaceCulling);
    _phong.setAmbientColor(Color3{0.02f}).setSpecularColor(Color3{0.3f});
    
    // Only render atoms INSIDE the crop region
    for(std::size_t i=0; i<_pos.size(); ++i){
        const Vector3 q = frac(_pos[i]);
        // Check if atom is INSIDE the crop region
        if(!(q.x() >= _crop.u0 && q.x() <= _crop.u1 &&
             q.y() >= _crop.v0 && q.y() <= _crop.v1 &&
             q.z() >= _crop.w0 && q.z() <= _crop.w1)) continue;

        const float r = 0.045f * _atomScale;
        const Matrix4 M  = Matrix4::translation(_pos[i]) * Matrix4::scaling(Vector3{r});
        const Matrix4 MV = V * M;
        const Color4 base = elemColor(_elem[i]);
        _phong.setDiffuseColor(Color4{base.rgb(), 1.0f})
              .setProjectionMatrix(P)
              .setTransformationMatrix(MV)
              .setNormalMatrix(MV.rotationScaling())
              .draw(_sphere);
    }
}
else {
    /* NO CELL: Render all atoms solid */
    GL::Renderer::setDepthMask(true);
    GL::Renderer::enable(GL::Renderer::Feature::DepthTest);
    GL::Renderer::disable(GL::Renderer::Feature::Blending);
    GL::Renderer::enable(GL::Renderer::Feature::FaceCulling);
    _phong.setAmbientColor(Color3{0.02f}).setSpecularColor(Color3{0.3f});
    
    for(std::size_t i=0; i<_pos.size(); ++i){
        const float r = 0.045f * _atomScale;
        const Matrix4 M  = Matrix4::translation(_pos[i]) * Matrix4::scaling(Vector3{r});
        const Matrix4 MV = V * M;
        const Color4 base = elemColor(_elem[i]);
        _phong.setDiffuseColor(Color4{base.rgb(), 1.0f})
              .setProjectionMatrix(P)
              .setTransformationMatrix(MV)
              .setNormalMatrix(MV.rotationScaling())
              .draw(_sphere);
    }
}

/*--- ImGui draw ---*/
    GL::Renderer::disable(GL::Renderer::Feature::FaceCulling);
    GL::Renderer::disable(GL::Renderer::Feature::DepthTest);
    GL::Renderer::enable(GL::Renderer::Feature::Blending);
    GL::Renderer::setBlendEquation(GL::Renderer::BlendEquation::Add);
    GL::Renderer::setBlendFunction(GL::Renderer::BlendFunction::SourceAlpha,
                                   GL::Renderer::BlendFunction::OneMinusSourceAlpha);

    _imgui.drawFrame();
    swapBuffers();
    redraw();
}

/*==============================================================================
  BLOCK 7: Entry point
==============================================================================*/
MAGNUM_APPLICATION_MAIN(MoleculeViewer)
