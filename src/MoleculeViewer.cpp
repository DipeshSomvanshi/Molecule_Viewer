// ========== MoleculeViewer.cpp ==========
#include "MoleculeViewer.h"
#include "Rendering.h"

#include <Magnum/GL/DefaultFramebuffer.h>
#include <Magnum/GL/Renderer.h>
#include <Magnum/Math/Constants.h>
#include <Magnum/Math/Matrix4.h>
#include <Magnum/Primitives/Icosphere.h>
#include <Magnum/Primitives/Cylinder.h>
#include <Magnum/Primitives/Cube.h>
#include <Magnum/MeshTools/Compile.h>
#include <Magnum/SceneGraph/Camera.h>
#include <Magnum/Trade/MeshData.h>

#include <imgui.h>
#include <iostream>

using namespace Magnum;

MoleculeViewer::MoleculeViewer(const Arguments& arguments): 
    Platform::GlfwApplication{arguments, Configuration{}
        .setTitle("Molecular Viewer")
        .setWindowFlags(Configuration::WindowFlag::Resizable)} 
{
    // Initialize ImGui
    _imgui = ImGuiIntegration::Context(Vector2{windowSize()}/dpiScaling(), 
                                      windowSize(), framebufferSize());

    // Setup 3D rendering
    Rendering::setup3D();
    
    // Setup scene graph
    _cameraObject = new Object3D{&_scene};
    _camera = new SceneGraph::Camera3D{*_cameraObject};
    
    // Setup shaders and meshes
    setupShaders();
    setupMeshes();
    
    // Initialize matrices
    updateProjectionMatrix();
    updateViewMatrix();
    
    // Build initial frame
    buildUnitCellFrame();
    buildCropFrame();
    
    std::cout << "MoleculeViewer initialized successfully" << std::endl;
}

MoleculeViewer::~MoleculeViewer() {
    delete _camera;
    delete _cameraObject;
}

void MoleculeViewer::setupShaders() {
    _phongShader = std::make_unique<Shaders::PhongGL>();
    _flatShader = std::make_unique<Shaders::FlatGL3D>();
}

void MoleculeViewer::setupMeshes() {
    // Create atom mesh (icosphere for smooth appearance)
    Trade::MeshData sphereData = Primitives::icosphereSolid(2);
    _atomMesh = MeshTools::compile(sphereData);
    
    // Create bond mesh (cylinder)
    Trade::MeshData cylinderData = Primitives::cylinderSolid(1, 16, 1.0f);
    _bondMesh = MeshTools::compile(cylinderData);
    
    // Create highlight mesh (wireframe cube)
    Trade::MeshData cubeData = Primitives::cubeWireframe();
    _highlightMesh = MeshTools::compile(cubeData);
}

void MoleculeViewer::updateProjectionMatrix() {
    const Vector2 viewport = Vector2{framebufferSize()};
    const Float aspectRatio = viewport.x()/viewport.y();
    
    if(_ortho) {
        Float orthoSize = _cameraDistance * 0.5f;
        _projectionMatrix = Matrix4::orthographicProjection(
            {-orthoSize * aspectRatio, orthoSize * aspectRatio, 
             -orthoSize, orthoSize}, 0.1f, 100.0f);
    } else {
        _projectionMatrix = Matrix4::perspectiveProjection(
            35.0_degf, aspectRatio, 0.1f, 100.0f);
    }
    
    _camera->setProjectionMatrix(_projectionMatrix);
}

void MoleculeViewer::updateViewMatrix() {
    // Convert degrees to radians for trigonometric functions
    Float pitchRad = _cameraAngles.x() * Constants::pi() / 180.0f;
    Float yawRad = _cameraAngles.y() * Constants::pi() / 180.0f;
    
    Vector3 cameraPos = _cameraTarget + Vector3{
        _cameraDistance * Math::cos(pitchRad) * Math::cos(yawRad),
        _cameraDistance * Math::sin(pitchRad),
        _cameraDistance * Math::cos(pitchRad) * Math::sin(yawRad)
    };
    
    _viewMatrix = Matrix4::lookAt(cameraPos, _cameraTarget, Vector3::yAxis());
    _cameraObject->setTransformation(_viewMatrix.inverted());
}

void MoleculeViewer::buildUnitCellFrame() {
    // Create unit cell wireframe (simple cube for now)
    Trade::MeshData frameData = Primitives::cubeWireframe();
    _frameMesh = MeshTools::compile(frameData);
}

void MoleculeViewer::buildCropFrame() {
    // Create crop frame based on crop parameters
    // For now, just use the same wireframe cube scaled by crop parameters
    Trade::MeshData cropData = Primitives::cubeWireframe();
    _cropFrameMesh = MeshTools::compile(cropData);
}

void MoleculeViewer::drawEvent() {
    GL::defaultFramebuffer.clear(GL::FramebufferClear::Color | GL::FramebufferClear::Depth);
    
    // Update matrices
    updateViewMatrix();
    
    // Reset render stats
    _renderStats.atomsRendered = 0;
    _renderStats.bondsRendered = 0;
    _renderStats.drawCalls = 0;
    
    // Draw frame if enabled
    if(_showFrame) {
        Rendering::drawFrame(_frameMesh, *_flatShader, _projectionMatrix, _viewMatrix);
        _renderStats.drawCalls++;
    }
    
    // Draw crop frame if in crop mode
    if(_cropMode) {
        Rendering::drawCropFrame(_cropFrameMesh, *_flatShader, _projectionMatrix, _viewMatrix);
        _renderStats.drawCalls++;
    }
    
    // Draw atoms
    if(!_atoms.empty()) {
        Rendering::drawAtoms(*this, _projectionMatrix, _viewMatrix);
        _renderStats.atomsRendered = _atoms.size();
        _renderStats.drawCalls++;
    }
    
    // Draw bonds
    if(!_bonds.empty()) {
        Rendering::drawBonds(*this, _projectionMatrix, _viewMatrix);
        _renderStats.bondsRendered = _bonds.size();
        _renderStats.drawCalls++;
    }
    
    // Draw fragment highlights
    if(!_fragments.empty()) {
        Rendering::drawFragmentHighlights(*this, _projectionMatrix, _viewMatrix);
    }
    
    // ImGui rendering
    _imgui.newFrame();
    
    /* Enable text input, if needed */
    if(ImGui::GetIO().WantTextInput && !isTextInputActive())
        startTextInput();
    else if(!ImGui::GetIO().WantTextInput && isTextInputActive())
        stopTextInput();
    
    // Draw menu bar
    Rendering::drawMenuBar(*this);
    
    // Draw info panels
    Rendering::drawMoleculeInfo(*this);
    Rendering::drawPerformanceInfo(*this);
    
    /* Update application cursor */
    _imgui.updateApplicationCursor(*this);
    
    // Render the frame
    _imgui.drawFrame();
    
    swapBuffers();
    redraw();
}

void MoleculeViewer::viewportEvent(ViewportEvent& event) {
    GL::defaultFramebuffer.setViewport({{}, event.framebufferSize()});
    _imgui.relayout(Vector2{event.windowSize()}/event.dpiScaling(),
                   event.windowSize(), event.framebufferSize());
    updateProjectionMatrix();
}

void MoleculeViewer::keyPressEvent(KeyEvent& event) {
    if(_imgui.handleKeyPressEvent(event)) return;
    
    switch(event.key()) {
        case KeyEvent::Key::F:
            _showFrame = !_showFrame;
            break;
        case KeyEvent::Key::C:
            _cropMode = !_cropMode;
            break;
        case KeyEvent::Key::R:
            resetCrop();
            rebuildFrameFromCrop();
            break;
        case KeyEvent::Key::Esc:
            exit();
            break;
        default:
            break;
    }
}

void MoleculeViewer::keyReleaseEvent(KeyEvent& event) {
    if(_imgui.handleKeyReleaseEvent(event)) return;
}

void MoleculeViewer::mousePressEvent(MouseEvent& event) {
    if(_imgui.handleMousePressEvent(event)) return;
    
    if(event.button() == MouseEvent::Button::Left) {
        _isRotating = true;
        _previousMousePosition = event.position();
    } else if(event.button() == MouseEvent::Button::Middle) {
        _isPanning = true;
        _previousMousePosition = event.position();
    }
}

void MoleculeViewer::mouseReleaseEvent(MouseEvent& event) {
    if(_imgui.handleMouseReleaseEvent(event)) return;
    
    if(event.button() == MouseEvent::Button::Left) {
        _isRotating = false;
    } else if(event.button() == MouseEvent::Button::Middle) {
        _isPanning = false;
    }
}

void MoleculeViewer::mouseMoveEvent(MouseMoveEvent& event) {
    if(_imgui.handleMouseMoveEvent(event)) return;
    
    const Vector2i delta = event.position() - _previousMousePosition;
    
    if(_isRotating) {
        _cameraAngles.y() += delta.x() * 0.01f;
        _cameraAngles.x() += delta.y() * 0.01f;
        
        // Clamp pitch to avoid gimbal lock
        _cameraAngles.x() = Math::clamp(_cameraAngles.x(), -80.0f, 80.0f);
    } else if(_isPanning) {
        Vector3 right = Vector3{1.0f, 0.0f, 0.0f};
        Vector3 up = Vector3{0.0f, 1.0f, 0.0f};
        
        Float panSpeed = _cameraDistance * 0.001f;
        _cameraTarget += right * (-delta.x() * panSpeed) + up * (delta.y() * panSpeed);
    }
    
    _previousMousePosition = event.position();
}

void MoleculeViewer::mouseScrollEvent(MouseScrollEvent& event) {
    if(_imgui.handleMouseScrollEvent(event)) {
        /* Prevent scrolling the page */
        event.setAccepted();
        return;
    }
    
    Float zoomSpeed = 0.1f;
    _cameraDistance *= (1.0f - event.offset().y() * zoomSpeed);
    _cameraDistance = Math::max(_cameraDistance, 1.0f);
    
    updateProjectionMatrix();
    event.setAccepted();
}

void MoleculeViewer::textInputEvent(TextInputEvent& event) {
    if(_imgui.handleTextInputEvent(event)) return;
}

// Molecule manipulation methods
void MoleculeViewer::loadMolecule(const std::string& filepath) {
    std::cout << "Loading molecule from: " << filepath << std::endl;
    
    // Clear existing data
    _atoms.clear();
    _bonds.clear();
    _fragments.clear();
    
    // For demonstration, create a simple water molecule
    _atoms.resize(3);
    
    // Oxygen
    _atoms[0].position = {0.0f, 0.0f, 0.0f};
    _atoms[0].color = {1.0f, 0.0f, 0.0f}; // Red
    _atoms[0].radius = 0.66f;
    _atoms[0].element = "O";
    _atoms[0].atomicNumber = 8;
    
    // Hydrogen 1
    _atoms[1].position = {0.96f, 0.0f, 0.0f};
    _atoms[1].color = {1.0f, 1.0f, 1.0f}; // White
    _atoms[1].radius = 0.31f;
    _atoms[1].element = "H";
    _atoms[1].atomicNumber = 1;
    
    // Hydrogen 2
    _atoms[2].position = {-0.24f, 0.93f, 0.0f};
    _atoms[2].color = {1.0f, 1.0f, 1.0f}; // White
    _atoms[2].radius = 0.31f;
    _atoms[2].element = "H";
    _atoms[2].atomicNumber = 1;
    
    // Create bonds
    _bonds.resize(2);
    
    // O-H bond 1
    _bonds[0].startPos = _atoms[0].position;
    _bonds[0].endPos = _atoms[1].position;
    _bonds[0].color = {0.5f, 0.5f, 0.5f};
    _bonds[0].atom1Index = 0;
    _bonds[0].atom2Index = 1;
    
    // O-H bond 2
    _bonds[1].startPos = _atoms[0].position;
    _bonds[1].endPos = _atoms[2].position;
    _bonds[1].color = {0.5f, 0.5f, 0.5f};
    _bonds[1].atom1Index = 0;
    _bonds[1].atom2Index = 2;
    
    // Update molecule info
    _molInfo.name = "Water";
    _molInfo.formula = "H2O";
    _molInfo.atomCount = _atoms.size();
    _molInfo.bondCount = _bonds.size();
    _molInfo.molecularWeight = 18.015f;
    
    centerMolecule();
}

void MoleculeViewer::saveMolecule(const std::string& filepath) {
    std::cout << "Saving molecule to: " << filepath << std::endl;
    // TODO: Implement file saving
}

void MoleculeViewer::resetCamera() {
    _cameraDistance = 10.0f;
    _cameraTarget = Vector3{0.0f};
    _cameraAngles = {-30.0f, 45.0f}; // degrees
    updateProjectionMatrix();
}

void MoleculeViewer::centerMolecule() {
    if(_atoms.empty()) return;
    
    // Calculate center of mass
    Vector3 center{0.0f};
    for(const auto& atom : _atoms) {
        center += atom.position;
    }
    center /= float(_atoms.size());
    
    // Center the molecule at origin
    for(auto& atom : _atoms) {
        atom.position -= center;
    }
    
    // Update bond positions
    for(auto& bond : _bonds) {
        if(bond.atom1Index < _atoms.size() && bond.atom2Index < _atoms.size()) {
            bond.startPos = _atoms[bond.atom1Index].position;
            bond.endPos = _atoms[bond.atom2Index].position;
        }
    }
    
    _cameraTarget = Vector3{0.0f};
}

void MoleculeViewer::detectFragments() {
    std::cout << "Detecting molecular fragments..." << std::endl;
    // TODO: Implement fragment detection algorithm
}

void MoleculeViewer::showAboutDialog() {
    // This would be shown in ImGui - for now just print
    std::cout << "Molecular Viewer v1.0\nBuilt with Magnum Engine" << std::endl;
}

void MoleculeViewer::resetCrop() {
    _cropParams = CropParameters{};
}

void MoleculeViewer::rebuildFrameFromCrop() {
    buildCropFrame();
}