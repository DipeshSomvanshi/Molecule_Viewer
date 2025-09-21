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

private:
    /*---- ImGui ----*/
    ImGuiIntegration::Context _imgui{NoCreate};

    /*---- GPU resources ----*/
    GL::Mesh _sphere;                 // atom sphere mesh
    Shaders::PhongGL _phong;          // lit sphere shader
    Shaders::FlatGL3D _flat;          // colored line shader for frame

    /*---- Atom data ----*/
    std::vector<Vector3> _pos;        // atom positions (world units)
    std::vector<std::string> _elem;   // element symbols

    /*---- Frame (unit cell or AABB) ----*/
    GL::Mesh _frame{NoCreate};
    GL::Buffer _frameVbo{NoCreate}, _frameIbo{NoCreate};
    bool _showFrame = true;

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
        if(!_frameVbo.id()) _frameVbo = GL::Buffer{};
        if(!_frameIbo.id()) _frameIbo = GL::Buffer{};
        _frameVbo.setData(Containers::arrayView(p), GL::BufferUsage::StaticDraw);
        _frameIbo.setData(Containers::arrayView(idx), GL::BufferUsage::StaticDraw);
        _frame = GL::Mesh{GL::MeshPrimitive::Lines};
        _frame.setCount(Containers::arraySize(idx))
              .addVertexBuffer(_frameVbo, 0, Shaders::FlatGL3D::Position{})
              .setIndexBuffer(_frameIbo, 0, GL::MeshIndexType::UnsignedShort);
    }
    void buildFrameFromAABB(const Vector3& minP, const Vector3& maxP){
        const Vector3 a = {maxP.x() - minP.x(), 0, 0};
        const Vector3 b = {0, maxP.y() - minP.y(), 0};
        const Vector3 c = {0, 0, maxP.z() - minP.z()};
        buildFrameFromCell(a, b, c, minP);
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
        buildFrameFromCell(A, B, C, O);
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
    GLConfiguration{}.setSampleCount(8)   /* MSAA */
}
{
    /* background: simple white */
    GL::Renderer::setClearColor(Color4{1.0f});

    /* geometry: atom sphere + shaders */
    _sphere = MeshTools::compile(Primitives::uvSphereSolid(16, 32));
    _phong  = Shaders::PhongGL{ Shaders::PhongGL::Configuration{}.setLightCount(3) };
    _flat   = Shaders::FlatGL3D{};

    /* base GL state */
    GL::Renderer::enable(GL::Renderer::Feature::DepthTest);
    GL::Renderer::enable(GL::Renderer::Feature::Multisampling);

    /* ImGui setup */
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

    /* optional initial load; ignore failures */
    try { (void)loadXYZ("molecules/gas.xyz"); } catch(...) {}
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
        } else {
            Vector3 minP{Constants::inf()}, maxP{-Constants::inf()};
            for(const auto& v:_pos){ minP = Math::min(minP, v); maxP = Math::max(maxP, v); }
            const Vector3 A = {maxP.x() - minP.x(), 0, 0};
            const Vector3 B = {0, maxP.y() - minP.y(), 0};
            const Vector3 C = {0, 0, maxP.z() - minP.z()};
            setCell(minP, A, B, C);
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
    if(e.button() == MouseEvent::Button::Left){ _dragging = true; _lastPos = e.position(); e.setAccepted(); }
}
void MoleculeViewer::mouseReleaseEvent(MouseEvent& e){
    if(_imgui.handleMouseReleaseEvent(e)) return;
    if(e.button() == MouseEvent::Button::Left){ _dragging = false; e.setAccepted(); }
}
void MoleculeViewer::mouseMoveEvent(MouseMoveEvent& e){
    if(_imgui.handleMouseMoveEvent(e)) return;
    if(!_dragging) return;
    const Vector2i p = e.position();
    const Vector2i d = p - _lastPos;
    _lastPos = p;
    _yawDeg   += float(d.x()) * 0.3f;
    _pitchDeg += float(d.y()) * 0.3f;
    _pitchDeg = Math::clamp(_pitchDeg, -89.0f, 89.0f);
    redraw(); e.setAccepted();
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
            ImGui::MenuItem("Enable crop mode", nullptr, &_cropMode);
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

    /* depth func tolerant to equal z to reduce cracks on tight surfaces */
    GL::Renderer::setDepthFunction(GL::Renderer::DepthFunction::LessOrEqual);

    /*--- 3D: frame + two-pass atoms ---*/
    GL::Renderer::setDepthMask(true);
    GL::Renderer::enable(GL::Renderer::Feature::DepthTest);
    GL::Renderer::disable(GL::Renderer::Feature::Blending);
    GL::Renderer::enable(GL::Renderer::Feature::FaceCulling);

    /* frame draw */
    if(_showFrame && _frame.id()){
        GL::Renderer::setLineWidth(1.0f);
        _flat.setColor(Color4{0.15f, 0.15f, 0.18f, 1.0f})
             .setTransformationProjectionMatrix(P*V)
             .draw(_frame);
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

    /* atoms: inside solid, outside translucent */

    // Replace your atom rendering section in drawEvent() with this fixed version:

// Replace your atom rendering section with this simplified approach:

/* atoms: handle fade-all first, then normal crop-based rendering */

// Replace your atom rendering section with this wireframe approach:

/* atoms: wireframe mode to see inside structure */

// Replace your atom rendering section with this depth-based cutaway approach:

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
