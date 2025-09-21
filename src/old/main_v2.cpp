#include <Magnum/Platform/GlfwApplication.h>
#include <Magnum/GL/DefaultFramebuffer.h>
#include <Magnum/GL/Renderer.h>
#include <Magnum/GL/Mesh.h>
#include <Magnum/Shaders/PhongGL.h>
#include <Magnum/Shaders/FlatGL.h>       // FlatGL3D
#include <Magnum/Primitives/UVSphere.h>
#include <Magnum/Primitives/Square.h>
#include <Magnum/MeshTools/Compile.h>
#include <Magnum/Math/Matrix4.h>
#include <Magnum/Math/Color.h>
#include <Magnum/Math/Matrix3.h>
#include <Magnum/Trade/MeshData.h>
#include <Corrade/Containers/ArrayView.h>

#include <chemfiles.hpp>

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

class MoleculeViewer : public Platform::GlfwApplication {
public:
    explicit MoleculeViewer(const Arguments& args);

private:
    void drawEvent() override;
    void mousePressEvent(MouseEvent& e) override;
    void mouseReleaseEvent(MouseEvent& e) override;
    void mouseMoveEvent(MouseMoveEvent& e) override;
    void mouseScrollEvent(MouseScrollEvent& e) override;
    void viewportEvent(ViewportEvent& e) override;

    void keyPressEvent(KeyEvent& e) override;
    void keyReleaseEvent(KeyEvent& e) override;
    void textInputEvent(TextInputEvent& e) override;

    ImGuiIntegration::Context _imgui{NoCreate};

    bool loadXYZ(const std::string& path);
#ifdef _WIN32
    static std::string openFileDialogXYZ();
#endif

    // Parallax, camera-space background
    GL::Mesh _bgQuad;            // unit square [-0.5,0.5]^2
    Shaders::FlatGL3D _bgFlat;

    // Molecule rendering
    GL::Mesh _sphere;
    Shaders::PhongGL _phong;
    std::vector<Vector3> _pos;
    std::vector<std::string> _elem;

    // Orbit camera state
    bool _dragging = false;
    Vector2i _lastPos{};
    float _yawDeg = 0.0f;
    float _pitchDeg = 0.0f;
    float _dist = 5.0f;

    enum class RenderMode { BallStick, Spacefill, Stick, Wireframe };
    enum class Coloring  { Element, Chain, Residue, BFactor, Monochrome };

    RenderMode _renderMode = RenderMode::BallStick;
    Coloring   _coloring   = Coloring::Element;

    bool  _showHydrogens = true;
    bool  _showBonds     = true;
    bool  _showAxes      = false;
    bool  _ortho         = false;
    int   _bgTheme       = 0;     // 0 Dark, 1 Gray, 2 Light
    bool  _showDemo      = false;
    bool  _showAbout     = false;

    float _atomScale = 1.0f;      // visual scale
    float _bondRadius= 0.03f;

    void resetCamera();
    void frameMolecule();

};

void MoleculeViewer::resetCamera(){
    _yawDeg = 0.0f; _pitchDeg = 0.0f; _dist = 5.0f;
    std::puts("[View] Reset camera");
}
void MoleculeViewer::frameMolecule(){
    if(_pos.empty()){ _dist = 5.0f; return; }
    Vector3 c{0.0f}; for(const auto& v:_pos) c += v; c /= Float(_pos.size());
    Float r = 0.1f; for(const auto& v:_pos) r = Math::max(r, (v-c).length());
    _dist = Math::max(1.5f, r*1.8f);
    std::puts("[View] Frame molecule");
}

static Color4 elemColor(const std::string& e){
    if(e=="C") return {0.90f, 0.90f, 0.90f, 1.0f}; // whitish carbon
    if(e=="H") return {0.95f, 0.95f, 0.95f, 1.0f};
    if(e=="O") return {1.00f, 0.20f, 0.20f, 1.0f};
    if(e=="N") return {0.20f, 0.45f, 1.00f, 1.0f};
    if(e=="S") return {1.00f, 0.80f, 0.20f, 1.0f};
    return {0.80f, 0.90f, 1.00f, 1.0f};
}

MoleculeViewer::MoleculeViewer(const Arguments& args)
: Platform::GlfwApplication{
    args,
    Configuration{}
      .setTitle("Molecule Viewer")
      .setSize({1160, 720})
      .setWindowFlags(Configuration::WindowFlag::Resizable)
}
{
    // background
    _bgQuad = MeshTools::compile(Primitives::squareSolid());
    _bgFlat = Shaders::FlatGL3D{};

    // sphere mesh
    _sphere = MeshTools::compile(Primitives::uvSphereSolid(16, 32));

    // GL state
    _phong = Shaders::PhongGL{
        Shaders::PhongGL::Configuration{}.setLightCount(3)
    };

    GL::Renderer::enable(GL::Renderer::Feature::DepthTest);
    GL::Renderer::setClearColor(Color4{0.08f,0.08f,0.10f,1.0f});

    // ImGui
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImGui::GetIO().Fonts->AddFontDefault();
    _imgui = ImGuiIntegration::Context{
        *ImGui::GetCurrentContext(),
        Vector2{windowSize()},
        windowSize(),
        framebufferSize()
    };
    _imgui.relayout(Vector2{windowSize()}, windowSize(), framebufferSize());

    // optional initial molecule
    try {
        chemfiles::Trajectory t("molecule.xyz");
        chemfiles::Frame f = t.read();
        auto& p = f.positions();
        auto& top = f.topology();
        _pos.reserve(p.size()); _elem.reserve(p.size());
        for(size_t i=0;i<p.size();++i){
            _pos.emplace_back(float(p[i][0]), float(p[i][1]), float(p[i][2]));
            _elem.emplace_back(top[i].type());
        }
        if(!_pos.empty()){
            Vector3 c{0.0f}; for(auto& v:_pos) c+=v; c/=Float(_pos.size());
            Float maxr=1.0f; for(auto& v:_pos) maxr = Math::max(maxr,(v-c).length());
            const Float s = 1.6f / maxr;
            for(auto& v:_pos) v = (v - c) * s;
        }
    } catch(const std::exception& e){
        Error{} << "chemfiles error:" << e.what();
    }
}

bool MoleculeViewer::loadXYZ(const std::string& path){
    try{
        chemfiles::Trajectory t(path);
        chemfiles::Frame f = t.read();
        auto& p = f.positions();
        auto& top = f.topology();
        _pos.clear(); _elem.clear();
        _pos.reserve(p.size()); _elem.reserve(p.size());
        for(size_t i=0;i<p.size();++i){
            _pos.emplace_back(float(p[i][0]), float(p[i][1]), float(p[i][2]));
            _elem.emplace_back(top[i].type());
        }
        if(!_pos.empty()){
            Vector3 c{0.0f}; for(auto& v:_pos) c+=v; c/=Float(_pos.size());
            Float maxr=1.0f; for(auto& v:_pos) maxr = Math::max(maxr,(v-c).length());
            const Float s = 1.6f / maxr;
            for(auto& v:_pos) v = (v - c) * s;
        }
        return true;
    }catch(const std::exception& e){
        Error{} << "XYZ load failed:" << e.what();
        return false;
    }
}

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

void MoleculeViewer::viewportEvent(ViewportEvent& e){
    GL::defaultFramebuffer.setViewport({{}, e.framebufferSize()});
    _imgui.relayout(Vector2{e.windowSize()}, e.windowSize(), e.framebufferSize());
}

void MoleculeViewer::mousePressEvent(MouseEvent& e){
    if(_imgui.handleMousePressEvent(e)) return;
    if(e.button() == MouseEvent::Button::Left){
        _dragging = true;
        _lastPos = e.position();
        e.setAccepted();
    }
}

void MoleculeViewer::mouseReleaseEvent(MouseEvent& e){
    if(_imgui.handleMouseReleaseEvent(e)) return;
    if(e.button() == MouseEvent::Button::Left){
        _dragging = false;
        e.setAccepted();
    }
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
    redraw();
    e.setAccepted();
}

void MoleculeViewer::mouseScrollEvent(MouseScrollEvent& e){
    if(_imgui.handleMouseScrollEvent(e)) { e.setAccepted(); return; }
    _dist = Math::clamp(_dist - float(e.offset().y())*0.5f, 1.0f, 50.0f);
    redraw();
    e.setAccepted();
}

void MoleculeViewer::keyPressEvent(KeyEvent& e){
    if(_imgui.handleKeyPressEvent(e)) return;
    if(e.key()==KeyEvent::Key::O && (e.modifiers() & KeyEvent::Modifier::Ctrl)){
#ifdef _WIN32
        if(auto p = openFileDialogXYZ(); !p.empty()) loadXYZ(p);
#endif
        e.setAccepted();
    }
}

void MoleculeViewer::keyReleaseEvent(KeyEvent& e){
    if(_imgui.handleKeyReleaseEvent(e)) return;
}

void MoleculeViewer::textInputEvent(TextInputEvent& e){
    if(_imgui.handleTextInputEvent(e)) return;
}

void MoleculeViewer::drawEvent() {
    // 0) Clear both color + depth every frame
    GL::defaultFramebuffer.clear(GL::FramebufferClear::Color|GL::FramebufferClear::Depth);

    // 1) Start ImGui frame (no GL state changes here)
    _imgui.newFrame();

    // Optional dockspace
    if(ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_DockingEnable){
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGui::DockSpaceOverViewport(ImGui::GetID("MainDockSpace"), vp);
    }

    // Menu
    if(ImGui::BeginMainMenuBar()){
        if(ImGui::BeginMenu("File")){
    #ifdef _WIN32
            if(ImGui::MenuItem("Open…", "Ctrl+O")){
                if(auto p = openFileDialogXYZ(); !p.empty()) loadXYZ(p);
            }
    #else
            ImGui::MenuItem("Open…", "Ctrl+O", false, false);
    #endif
            if(ImGui::MenuItem("Reload")) { std::puts("[File] Reload (not wired)"); }
            ImGui::Separator();
            if(ImGui::MenuItem("Save screenshot…")) { std::puts("[File] Screenshot (not wired)"); }
            ImGui::Separator();
            if(ImGui::MenuItem("Exit")) std::exit(0);
            ImGui::EndMenu();
        }

        if(ImGui::BeginMenu("View")){
            if(ImGui::MenuItem("Reset camera")) resetCamera();
            if(ImGui::MenuItem("Frame molecule", "F")) frameMolecule();
            ImGui::Separator();
            // Projection
            if(ImGui::BeginMenu("Projection")){
                bool persp = !_ortho, ortho = _ortho;
                if(ImGui::MenuItem("Perspective", nullptr, persp)) { _ortho = false; std::puts("[View] Perspective"); }
                if(ImGui::MenuItem("Orthographic", nullptr, ortho)) { _ortho = true;  std::puts("[View] Orthographic"); }
                ImGui::EndMenu();
            }
            ImGui::MenuItem("Show axes", nullptr, &_showAxes);
            // Background theme
            if(ImGui::BeginMenu("Background")){
                if(ImGui::MenuItem("Dark",   nullptr, _bgTheme==0)) _bgTheme=0;
                if(ImGui::MenuItem("Gray",   nullptr, _bgTheme==1)) _bgTheme=1;
                if(ImGui::MenuItem("Light",  nullptr, _bgTheme==2)) _bgTheme=2;
                ImGui::EndMenu();
            }
            ImGui::EndMenu();
        }

        if(ImGui::BeginMenu("Display")){
            // Render mode
            if(ImGui::BeginMenu("Render mode")){
                if(ImGui::MenuItem("Ball & stick", nullptr, _renderMode==RenderMode::BallStick)) _renderMode=RenderMode::BallStick;
                if(ImGui::MenuItem("Spacefill (CPK)", nullptr, _renderMode==RenderMode::Spacefill)) _renderMode=RenderMode::Spacefill;
                if(ImGui::MenuItem("Stick", nullptr, _renderMode==RenderMode::Stick)) _renderMode=RenderMode::Stick;
                if(ImGui::MenuItem("Wireframe", nullptr, _renderMode==RenderMode::Wireframe)) _renderMode=RenderMode::Wireframe;
                ImGui::EndMenu();
            }
            // Coloring
            if(ImGui::BeginMenu("Coloring")){
                if(ImGui::MenuItem("By element", nullptr, _coloring==Coloring::Element)) _coloring=Coloring::Element;
                if(ImGui::MenuItem("By chain",   nullptr, _coloring==Coloring::Chain))   _coloring=Coloring::Chain;
                if(ImGui::MenuItem("By residue", nullptr, _coloring==Coloring::Residue)) _coloring=Coloring::Residue;
                if(ImGui::MenuItem("By B-factor",nullptr, _coloring==Coloring::BFactor)) _coloring=Coloring::BFactor;
                if(ImGui::MenuItem("Monochrome", nullptr, _coloring==Coloring::Monochrome)) _coloring=Coloring::Monochrome;
                ImGui::EndMenu();
            }
            // Toggles + sizes
            ImGui::MenuItem("Show hydrogens", nullptr, &_showHydrogens);
            ImGui::MenuItem("Show bonds",     nullptr, &_showBonds);
            ImGui::Separator();
            ImGui::SliderFloat("Atom scale", &_atomScale, 0.5f, 2.0f, "%.2f");
            ImGui::SliderFloat("Bond radius",&_bondRadius, 0.01f, 0.10f, "%.3f");
            ImGui::EndMenu();
        }

        if(ImGui::BeginMenu("Select")){
            if(ImGui::MenuItem("Select element…")) { std::puts("[Select] Element (not wired)"); }
            if(ImGui::MenuItem("Select residue…")) { std::puts("[Select] Residue (not wired)"); }
            ImGui::Separator();
            if(ImGui::MenuItem("Invert selection")) { std::puts("[Select] Invert (not wired)"); }
            if(ImGui::MenuItem("Clear selection"))  { std::puts("[Select] Clear (not wired)"); }
            ImGui::EndMenu();
        }

        if(ImGui::BeginMenu("Tools")){
            if(ImGui::MenuItem("Measure distance")) { std::puts("[Tools] Distance (not wired)"); }
            if(ImGui::MenuItem("Measure angle"))    { std::puts("[Tools] Angle (not wired)"); }
            if(ImGui::MenuItem("Measure dihedral")) { std::puts("[Tools] Dihedral (not wired)"); }
            ImGui::Separator();
            if(ImGui::MenuItem("Add hydrogens"))    { std::puts("[Tools] Add H (not wired)"); }
            if(ImGui::MenuItem("Minimize geometry")){ std::puts("[Tools] Minimize (not wired)"); }
            ImGui::EndMenu();
        }

        if(ImGui::BeginMenu("Help")){
            ImGui::MenuItem("ImGui Demo", "F1", &_showDemo);
            if(ImGui::MenuItem("About")) _showAbout = true;
            ImGui::EndMenu();
        }

        ImGui::EndMainMenuBar();
    }

    // Optional windows
    if(_showDemo)  ImGui::ShowDemoWindow(&_showDemo);
    if(_showAbout){
        if(ImGui::Begin("About Molecule Viewer", &_showAbout, ImGuiWindowFlags_AlwaysAutoResize)){
            ImGui::TextUnformatted("Molecule Viewer\nRender modes, coloring, and tools are WIP.\n© You.");
        }
        ImGui::End();
    }

    // Camera (define once)
    const float aspect = Vector2{windowSize()}.aspectRatio();
    const Deg fov{35.0f};

    Matrix4 P;
    #ifdef HAVE_ORTHO_TOGGLE   // or just use perspective if you don't have _ortho
    if(_ortho){
        const float orthoH = 2.5f;
        P = Matrix4::orthographicProjection({orthoH*aspect, orthoH}, 0.01f, 100.0f);
    } else
    #endif
    {
        P = Matrix4::perspectiveProjection(fov, aspect, 0.01f, 100.0f);
    }

    const Matrix4 V =
        Matrix4::translation(Vector3::zAxis(-_dist)) *
        Matrix4::rotationY(Deg{_yawDeg}) *
        Matrix4::rotationX(Deg{_pitchDeg});

    // world-space directions (photography-ish angles)
    const Vector3 keyWs  = Vector3{-0.6f, -0.3f, -1.0f}.normalized(); // front-left, above
    const Vector3 fillWs = Vector3{+0.8f, -0.1f, -1.0f}.normalized(); // front-right, softer
    const Vector3 rimWs  = Vector3{ 0.0f, +0.2f, +1.0f}.normalized(); // behind, toward camera

    // convert to VIEW space (PhongGL expects lights in view space)
    // 3-point lighting in VIEW space
    const Matrix3 R = V.rotationScaling();

    const Vector4 lightsVs[] = {
        Vector4{(R*keyWs ).normalized(), 0.0f},
        Vector4{(R*fillWs).normalized(), 0.0f},
        Vector4{(R*rimWs ).normalized(), 0.0f}
    };
    const Color3 colors[] = {
        1.00f*Color3{1.0f,0.98f,0.95f},  // key
        0.40f*Color3{1.0f,1.0f,1.0f},    // fill
        0.80f*Color3{1.0f,1.0f,1.0f}     // rim
    };

    _phong
    .setLightPositions(Containers::arrayView(lightsVs))
    .setLightColors(Containers::arrayView(colors))
    .setAmbientColor(Color4{0.05f})
    .setShininess(64.0f);


    // 3) Background: no depth test, NO depth writes
    GL::Renderer::disable(GL::Renderer::Feature::DepthTest);
    GL::Renderer::setDepthMask(false);

    const float z = -6.0f;
    const float viewH = 2.0f * (-z) * Math::tan(Rad{fov}/2.0f);
    const float viewW = viewH * aspect;
    const float halfH = viewH*0.5f;
    const float parX = Math::clamp(_yawDeg/60.0f,  -0.5f, 0.5f);
    const float parY = Math::clamp(_pitchDeg/60.0f, -0.5f, 0.5f);

    Matrix4 skyTr =
        Matrix4::translation({ parX*0.15f, parY*0.10f, z }) *
        Matrix4::scaling({ viewW, halfH, 1.0f }) *
        Matrix4::translation({ 0.0f, +1.0f, 0.0f });
    const Deg floorTilt{65.0f};
    Matrix4 floorTr =
        Matrix4::translation({ -parX*0.10f, -parY*0.05f, z }) *
        Matrix4::rotationX(-floorTilt) *
        Matrix4::scaling({ viewW, halfH, 1.0f }) *
        Matrix4::translation({ 0.0f, -1.0f, 0.0f });
    Matrix4 bandTr =
        Matrix4::translation({ 0.0f, 0.0f, z }) *
        Matrix4::scaling({ viewW, 0.03f*viewH, 1.0f });

    _bgFlat.setColor({0.13f,0.13f,0.16f})
        .setTransformationProjectionMatrix(P * (skyTr * Matrix4::translation({0.0f, +0.25f, 0.0f})))
        .draw(_bgQuad);
    _bgFlat.setColor({0.11f,0.11f,0.14f})
        .setTransformationProjectionMatrix(P * (skyTr * Matrix4::translation({0.0f, -0.25f, 0.0f})))
        .draw(_bgQuad);
    _bgFlat.setColor({0.07f,0.07f,0.09f})
        .setTransformationProjectionMatrix(P * floorTr)
        .draw(_bgQuad);
    _bgFlat.setColor({0.06f,0.06f,0.08f})
        .setTransformationProjectionMatrix(P * bandTr)
        .draw(_bgQuad);
    for(int i=1;i<=18;++i){
        const float t = std::pow(0.86f, float(i));
        const float y = -t;
        const float thick = 0.006f * (1.0f + 0.8f*(1.0f-t));
        Matrix4 lineTr =
            floorTr *
            Matrix4::translation({0.0f, y, 0.0f}) *
            Matrix4::scaling({1.0f, thick, 1.0f});
        _bgFlat.setColor({0.095f,0.095f,0.11f})
            .setTransformationProjectionMatrix(P * lineTr)
            .draw(_bgQuad);
    }

    // 4) 3D atoms: depth test ON, depth writes ON, blending OFF
    GL::Renderer::setDepthMask(true);
    GL::Renderer::enable(GL::Renderer::Feature::DepthTest);
    GL::Renderer::disable(GL::Renderer::Feature::Blending);


    if(_pos.empty()){
        // fallback sphere so you see something
        const Matrix4 M  = Matrix4::scaling(Vector3{0.35f});
        const Matrix4 MV = V * M;
        _phong.setDiffuseColor(Color4{0.8f,0.8f,0.9f,1.0f})
              .setProjectionMatrix(P)
              .setTransformationMatrix(MV)
              .setNormalMatrix(MV.rotationScaling())
              .draw(_sphere);
    } else {
        for(std::size_t i=0;i<_pos.size();++i){
            const float r = 0.05f;
            const Matrix4 M  = Matrix4::translation(_pos[i]) * Matrix4::scaling(Vector3{r});
            const Matrix4 MV = V * M;
            _phong.setDiffuseColor(elemColor(_elem[i]))
                  .setProjectionMatrix(P)
                  .setTransformationMatrix(MV)
                  .setNormalMatrix(MV.rotationScaling())
                  .draw(_sphere);
        }
    }

    // 5) ImGui: depth test OFF, alpha blending ON
    GL::Renderer::disable(GL::Renderer::Feature::DepthTest);
    GL::Renderer::enable(GL::Renderer::Feature::Blending);
    GL::Renderer::setBlendEquation(GL::Renderer::BlendEquation::Add);
    GL::Renderer::setBlendFunction(GL::Renderer::BlendFunction::SourceAlpha,
                                   GL::Renderer::BlendFunction::OneMinusSourceAlpha);

    _imgui.drawFrame();
    swapBuffers();
    redraw();
}

MAGNUM_APPLICATION_MAIN(MoleculeViewer)
