// imgui_demo_only.cpp
#include <Magnum/Platform/GlfwApplication.h>
#include <Magnum/GL/DefaultFramebuffer.h>
#include <Magnum/GL/Renderer.h>
#include <Magnum/Math/Color.h>

#include <imgui.h>
#include <Magnum/ImGuiIntegration/Context.h>
#include <Magnum/ImGuiIntegration/Context.hpp>

using namespace Magnum;

class ImGuiDemoApp : public Platform::GlfwApplication {
public:
    explicit ImGuiDemoApp(const Arguments& args);

private:
    // Magnum overrides
    void drawEvent() override;
    void viewportEvent(ViewportEvent& e) override;
    void mousePressEvent(MouseEvent& e) override;
    void mouseReleaseEvent(MouseEvent& e) override;
    void mouseMoveEvent(MouseMoveEvent& e) override;
    void mouseScrollEvent(MouseScrollEvent& e) override;
    void keyPressEvent(KeyEvent& e) override;
    void keyReleaseEvent(KeyEvent& e) override;
    void textInputEvent(TextInputEvent& e) override;

    ImGuiIntegration::Context _imgui{NoCreate};
};

ImGuiDemoApp::ImGuiDemoApp(const Arguments& args)
: Platform::GlfwApplication{
    args,
    Configuration{}
        .setTitle("ImGui Demo (Magnum)")
        .setSize({1160, 720})
        .setWindowFlags(Configuration::WindowFlag::Resizable)
}{
    // Clear color only; no 3D state needed
    GL::Renderer::setClearColor(Color4{0.08f, 0.08f, 0.10f, 1.0f});

    // Dear ImGui context (single copy)
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable; // demo shows docking items
    ImGui::StyleColorsDark();
    io.Fonts->AddFontDefault(); // add fonts BEFORE creating Integration

    // Magnum ImGui integration (no extra DPI divide)
    _imgui = ImGuiIntegration::Context{
        *ImGui::GetCurrentContext(),
        Vector2{windowSize()},
        windowSize(),
        framebufferSize()
    };
    _imgui.relayout(Vector2{windowSize()}, windowSize(), framebufferSize());
}

void ImGuiDemoApp::viewportEvent(ViewportEvent& e){
    GL::defaultFramebuffer.setViewport({{}, e.framebufferSize()});
    _imgui.relayout(Vector2{e.windowSize()}, e.windowSize(), e.framebufferSize());
}

void ImGuiDemoApp::mousePressEvent(MouseEvent& e){
    if(_imgui.handleMousePressEvent(e)) return;
}
void ImGuiDemoApp::mouseReleaseEvent(MouseEvent& e){
    if(_imgui.handleMouseReleaseEvent(e)) return;
}
void ImGuiDemoApp::mouseMoveEvent(MouseMoveEvent& e){
    if(_imgui.handleMouseMoveEvent(e)) return;
}
void ImGuiDemoApp::mouseScrollEvent(MouseScrollEvent& e){
    if(_imgui.handleMouseScrollEvent(e)) { e.setAccepted(); return; }
}
void ImGuiDemoApp::keyPressEvent(KeyEvent& e){
    if(_imgui.handleKeyPressEvent(e)) return;
}
void ImGuiDemoApp::keyReleaseEvent(KeyEvent& e){
    if(_imgui.handleKeyReleaseEvent(e)) return;
}
void ImGuiDemoApp::textInputEvent(TextInputEvent& e){
    if(_imgui.handleTextInputEvent(e)) return;
}

void ImGuiDemoApp::drawEvent(){
    GL::defaultFramebuffer.clear(GL::FramebufferClear::Color);
    GL::Renderer::enable(GL::Renderer::Feature::Blending);
    GL::Renderer::setBlendEquation(GL::Renderer::BlendEquation::Add);
    GL::Renderer::setBlendFunction(
        GL::Renderer::BlendFunction::SourceAlpha,
        GL::Renderer::BlendFunction::OneMinusSourceAlpha);


    _imgui.newFrame();

    // Optional: create a fullscreen dockspace so the demo can dock
    if(ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_DockingEnable){
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGuiID dockspace_id = ImGui::GetID("MainDockSpace");
        ImGui::DockSpaceOverViewport(dockspace_id, vp, 0, nullptr);
    }

    // Show the official Dear ImGui demo
    ImGui::ShowDemoWindow(); // always visible

    _imgui.drawFrame();
    swapBuffers();
    redraw();
}

MAGNUM_APPLICATION_MAIN(ImGuiDemoApp)
