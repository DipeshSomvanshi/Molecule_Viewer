// ========== MoleculeViewer.h ==========
#pragma once

#include <Magnum/Platform/GlfwApplication.h>
#include <Magnum/GL/Mesh.h>
#include <Magnum/GL/Buffer.h>
#include <Magnum/Shaders/PhongGL.h>
#include <Magnum/Shaders/FlatGL.h>
#include <Magnum/Math/Matrix4.h>
#include <Magnum/Math/Color.h>
#include <Magnum/Math/Angle.h>
#include <Magnum/ImGuiIntegration/Context.h>
#include <Magnum/SceneGraph/Camera.h>
#include <Magnum/SceneGraph/MatrixTransformation3D.h>
#include <Magnum/SceneGraph/Scene.h>
#include <Magnum/Trade/MeshData.h>

#include <vector>
#include <string>
#include <memory>

using namespace Magnum;
using namespace Math::Literals;

// Forward declarations
namespace Rendering {
    void drawMenuBar(class MoleculeViewer& viewer);
    void setupLighting(Shaders::PhongGL& phong);
    void setup3D();
    void drawFrame(const GL::Mesh& frame, Shaders::FlatGL3D& flat, const Matrix4& P, const Matrix4& V);
    void drawCropFrame(const GL::Mesh& cropFrame, Shaders::FlatGL3D& flat, const Matrix4& P, const Matrix4& V);
    void drawAtoms(const MoleculeViewer& viewer, const Matrix4& P, const Matrix4& V);
    void drawBonds(const MoleculeViewer& viewer, const Matrix4& P, const Matrix4& V);
    void drawFragmentHighlights(const MoleculeViewer& viewer, const Matrix4& P, const Matrix4& V);
    void finishImGui(ImGuiIntegration::Context& imgui);
    void drawMoleculeInfo(const MoleculeViewer& viewer);
    void drawPerformanceInfo(const MoleculeViewer& viewer);
}

// Data structures
struct Atom {
    Vector3 position{0.0f};
    Color3 color{1.0f};
    float radius = 1.0f;
    float alpha = 1.0f;
    bool visible = true;
    std::string element;
    int atomicNumber = 1;
};

struct Bond {
    Vector3 startPos{0.0f};
    Vector3 endPos{0.0f};
    Color3 color{0.5f};
    float alpha = 1.0f;
    bool visible = true;
    int bondOrder = 1;
    size_t atom1Index = 0;
    size_t atom2Index = 0;
};

struct Fragment {
    std::vector<size_t> atomIndices;
    Vector3 center{0.0f};
    Vector3 boundingBoxSize{1.0f};
    bool highlighted = false;
    std::string name;
};

struct CropParameters {
    float uMin = 0.0f, uMax = 1.0f;
    float vMin = 0.0f, vMax = 1.0f;
    float wMin = 0.0f, wMax = 1.0f;
};

struct MoleculeInfo {
    std::string name = "Unknown";
    std::string formula = "";
    size_t atomCount = 0;
    size_t bondCount = 0;
    float molecularWeight = 0.0f;
};

struct RenderStats {
    size_t atomsRendered = 0;
    size_t bondsRendered = 0;
    size_t drawCalls = 0;
};

typedef SceneGraph::Object<SceneGraph::MatrixTransformation3D> Object3D;
typedef SceneGraph::Scene<SceneGraph::MatrixTransformation3D> Scene3D;

class MoleculeViewer: public Platform::GlfwApplication {
public:
    explicit MoleculeViewer(const Arguments& arguments);
    ~MoleculeViewer();

    // Core functionality
    void loadMolecule(const std::string& filepath);
    void saveMolecule(const std::string& filepath);
    void resetCamera();
    void centerMolecule();
    void detectFragments();
    void showAboutDialog();
    void resetCrop();
    void rebuildFrameFromCrop();

    // Getters
    bool getShowFrame() const { return _showFrame; }
    bool getShowRoom() const { return _showRoom; }
    bool getFadeAll() const { return _fadeAll; }
    bool getOrtho() const { return _ortho; }
    bool getCropMode() const { return _cropMode; }
    float getAtomScale() const { return _atomScale; }
    float getBondRadius() const { return _bondRadius; }
    const CropParameters& getCropParameters() const { return _cropParams; }
    const std::vector<Atom>& getAtoms() const { return _atoms; }
    const std::vector<Bond>& getBonds() const { return _bonds; }
    const std::vector<Fragment>& getFragments() const { return _fragments; }
    const MoleculeInfo& getMoleculeInfo() const { return _molInfo; }
    const RenderStats& getRenderStats() const { return _renderStats; }
    
    // Shader getters
    Shaders::PhongGL& getPhongShader() { return *_phongShader; }
    const Shaders::PhongGL& getPhongShader() const { return *_phongShader; }
    Shaders::FlatGL3D& getFlatShader() { return *_flatShader; }
    const Shaders::FlatGL3D& getFlatShader() const { return *_flatShader; }
    
    // Mesh getters
    const GL::Mesh& getAtomMesh() const { return _atomMesh; }
    const GL::Mesh& getBondMesh() const { return _bondMesh; }
    const GL::Mesh& getHighlightMesh() const { return _highlightMesh; }

    // Setters
    void setShowFrame(bool show) { _showFrame = show; }
    void setShowRoom(bool show) { _showRoom = show; }
    void setFadeAll(bool fade) { _fadeAll = fade; }
    void setOrtho(bool ortho) { _ortho = ortho; updateProjectionMatrix(); }
    void setCropMode(bool crop) { _cropMode = crop; }
    void setAtomScale(float scale) { _atomScale = scale; }
    void setBondRadius(float radius) { _bondRadius = radius; }
    void setCropParameters(const CropParameters& params) { 
        _cropParams = params; 
        rebuildFrameFromCrop(); 
    }

private:
    void drawEvent() override;
    void viewportEvent(ViewportEvent& event) override;
    void keyPressEvent(KeyEvent& event) override;
    void keyReleaseEvent(KeyEvent& event) override;
    void mousePressEvent(MouseEvent& event) override;
    void mouseReleaseEvent(MouseEvent& event) override;
    void mouseMoveEvent(MouseMoveEvent& event) override;
    void mouseScrollEvent(MouseScrollEvent& event) override;
    void textInputEvent(TextInputEvent& event) override;

    // Internal methods
    void setupMeshes();
    void setupShaders();
    void updateProjectionMatrix();
    void updateViewMatrix();
    void buildUnitCellFrame();
    void buildCropFrame();

    // 3D scene
    Scene3D _scene;
    Object3D* _cameraObject;
    SceneGraph::Camera3D* _camera;
    
    // Rendering
    std::unique_ptr<Shaders::PhongGL> _phongShader;
    std::unique_ptr<Shaders::FlatGL3D> _flatShader;
    GL::Mesh _atomMesh, _bondMesh, _frameMesh, _cropFrameMesh, _highlightMesh;
    
    // ImGui
    ImGuiIntegration::Context _imgui{NoCreate};
    
    // Molecule data
    std::vector<Atom> _atoms;
    std::vector<Bond> _bonds;
    std::vector<Fragment> _fragments;
    MoleculeInfo _molInfo;
    RenderStats _renderStats;
    
    // View state
    Matrix4 _projectionMatrix, _viewMatrix;
    bool _showFrame = true;
    bool _showRoom = false;
    bool _fadeAll = false;
    bool _ortho = false;
    bool _cropMode = false;
    float _atomScale = 1.0f;
    float _bondRadius = 0.1f;
    
    // Cropping
    CropParameters _cropParams;
    
    // Camera control
    Vector2i _previousMousePosition;
    bool _isRotating = false;
    bool _isPanning = false;
    float _cameraDistance = 10.0f;
    Vector3 _cameraTarget{0.0f};
    Vector2 _cameraAngles{-30.0f, 45.0f}; // pitch, yaw in degrees
};