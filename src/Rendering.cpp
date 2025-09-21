// ========== Rendering.cpp ==========
#include "Rendering.h"
#include "MoleculeViewer.h"

#include <Magnum/GL/Renderer.h>
#include <Magnum/Math/Constants.h>
#include <Magnum/Math/Matrix4.h>
#include <Magnum/Math/Color.h>
#include <imgui.h>
#include <algorithm>
#include <cstdlib>

using namespace Magnum;

void Rendering::drawMenuBar(MoleculeViewer& viewer) {
    if(ImGui::BeginMainMenuBar()) {
        if(ImGui::BeginMenu("File")) {
            if(ImGui::MenuItem("Load Molecule", "Ctrl+O")) {
                viewer.loadMolecule("test.mol");
            }
            if(ImGui::MenuItem("Save Molecule", "Ctrl+S")) {
                viewer.saveMolecule("output.mol");
            }
            ImGui::Separator();
            if(ImGui::MenuItem("Exit")) {
                std::exit(0);
            }
            ImGui::EndMenu();
        }
        
        if(ImGui::BeginMenu("View")) {
            bool showFrame = viewer.getShowFrame();
            bool showRoom = viewer.getShowRoom();
            bool fadeAll = viewer.getFadeAll();
            bool ortho = viewer.getOrtho();
            bool cropMode = viewer.getCropMode();
            
            if(ImGui::MenuItem("Show Frame", "F", &showFrame)) {
                viewer.setShowFrame(showFrame);
            }
            if(ImGui::MenuItem("Show Room", nullptr, &showRoom)) {
                viewer.setShowRoom(showRoom);
            }
            if(ImGui::MenuItem("Fade All", nullptr, &fadeAll)) {
                viewer.setFadeAll(fadeAll);
            }
            if(ImGui::MenuItem("Orthographic", "O", &ortho)) {
                viewer.setOrtho(ortho);
            }
            if(ImGui::MenuItem("Crop Mode", "C", &cropMode)) {
                viewer.setCropMode(cropMode);
            }
            
            ImGui::Separator();
            if(ImGui::MenuItem("Reset Camera", "R")) {
                viewer.resetCamera();
            }
            if(ImGui::MenuItem("Center Molecule")) {
                viewer.centerMolecule();
            }
            
            ImGui::EndMenu();
        }
        
        if(ImGui::BeginMenu("Analysis")) {
            if(ImGui::MenuItem("Detect Fragments")) {
                viewer.detectFragments();
            }
            ImGui::EndMenu();
        }
        
        if(ImGui::BeginMenu("Help")) {
            if(ImGui::MenuItem("About")) {
                viewer.showAboutDialog();
            }
            ImGui::EndMenu();
        }
        
        ImGui::EndMainMenuBar();
    }
}

void Rendering::setupLighting(Shaders::PhongGL& phong) {
    phong.setLightPositions({{10.0f, 10.0f, 10.0f, 0.0f}})
         .setLightColors({Color3{1.0f}})
         .setAmbientColor(Color3{0.3f});
}

void Rendering::setup3D() {
    GL::Renderer::enable(GL::Renderer::Feature::DepthTest);
    GL::Renderer::enable(GL::Renderer::Feature::FaceCulling);
    GL::Renderer::setClearColor(Color4{0.2f, 0.2f, 0.2f, 1.0f});
}

void Rendering::drawFrame(const GL::Mesh& frame, Shaders::FlatGL3D& flat, const Matrix4& P, const Matrix4& V) {
    flat.setTransformationProjectionMatrix(P * V)
        .setColor(Color3{0.8f, 0.8f, 0.8f});
    
    GL::Renderer::setLineWidth(2.0f);
    frame.draw(flat);
    GL::Renderer::setLineWidth(1.0f);
}

void Rendering::drawCropFrame(const GL::Mesh& cropFrame, Shaders::FlatGL3D& flat, const Matrix4& P, const Matrix4& V) {
    flat.setTransformationProjectionMatrix(P * V)
        .setColor(Color3{1.0f, 0.5f, 0.0f}); // Orange color for crop frame
    
    GL::Renderer::setLineWidth(3.0f);
    cropFrame.draw(flat);
    GL::Renderer::setLineWidth(1.0f);
}

void Rendering::drawAtoms(const MoleculeViewer& viewer, const Matrix4& P, const Matrix4& V) {
    const auto& atoms = viewer.getAtoms();
    const auto& atomMesh = viewer.getAtomMesh();
    auto& phongShader = const_cast<MoleculeViewer&>(viewer).getPhongShader();
    
    // Setup lighting
    setupLighting(phongShader);
    
    float atomScale = viewer.getAtomScale();
    bool fadeAll = viewer.getFadeAll();
    
    // Enable blending for transparency
    GL::Renderer::enable(GL::Renderer::Feature::Blending);
    GL::Renderer::setBlendFunction(GL::Renderer::BlendFunction::SourceAlpha, 
                                   GL::Renderer::BlendFunction::OneMinusSourceAlpha);
    
    for(const auto& atom : atoms) {
        if(!atom.visible) continue;
        
        // Calculate transformation matrix
        Matrix4 transformation = Matrix4::translation(atom.position) * 
                                Matrix4::scaling(Vector3{atom.radius * atomScale});
        
        // Set material properties
        Color4 atomColor{atom.color, fadeAll ? 0.3f : atom.alpha};
        
        phongShader.setTransformationMatrix(transformation)
                   .setProjectionMatrix(P)
                   .setNormalMatrix(transformation.normalMatrix())
                   .setDiffuseColor(atomColor.rgb())
                   .setAmbientColor(atomColor.rgb() * 0.3f)
                   .setSpecularColor(Color3{0.8f});
        
        atomMesh.draw(phongShader);
    }
    
    GL::Renderer::disable(GL::Renderer::Feature::Blending);
}

void Rendering::drawBonds(const MoleculeViewer& viewer, const Matrix4& P, const Matrix4& V) {
    const auto& bonds = viewer.getBonds();
    const auto& bondMesh = viewer.getBondMesh();
    auto& phongShader = const_cast<MoleculeViewer&>(viewer).getPhongShader();
    
    // Setup lighting
    setupLighting(phongShader);
    
    float bondRadius = viewer.getBondRadius();
    bool fadeAll = viewer.getFadeAll();
    
    // Enable blending for transparency
    GL::Renderer::enable(GL::Renderer::Feature::Blending);
    GL::Renderer::setBlendFunction(GL::Renderer::BlendFunction::SourceAlpha, 
                                   GL::Renderer::BlendFunction::OneMinusSourceAlpha);
    
    for(const auto& bond : bonds) {
        if(!bond.visible) continue;
        
        Vector3 bondVector = bond.endPos - bond.startPos;
        float bondLength = bondVector.length();
        Vector3 bondCenter = (bond.startPos + bond.endPos) * 0.5f;
        
        // Calculate rotation to align cylinder with bond direction
        Vector3 up = Vector3::yAxis();
        Vector3 bondDir = bondVector.normalized();
        
        Matrix4 transformation;
        if(Math::abs(Math::dot(up, bondDir)) < 0.99f) {
            Vector3 rotAxis = Math::cross(up, bondDir).normalized();
            Rad angle = Math::acos(Math::dot(up, bondDir));
            transformation = Matrix4::translation(bondCenter) *
                           Matrix4::rotation(angle, rotAxis) *
                           Matrix4::scaling(Vector3{bondRadius, bondLength * 0.5f, bondRadius});
        } else {
            // Handle case where bond is parallel to Y axis
            transformation = Matrix4::translation(bondCenter) *
                           Matrix4::scaling(Vector3{bondRadius, bondLength * 0.5f, bondRadius});
        }
        
        // Set material properties
        Color4 bondColor{bond.color, fadeAll ? 0.3f : bond.alpha};
        
        phongShader.setTransformationMatrix(transformation)
                   .setProjectionMatrix(P)
                   .setNormalMatrix(transformation.normalMatrix())
                   .setDiffuseColor(bondColor.rgb())
                   .setAmbientColor(bondColor.rgb() * 0.3f)
                   .setSpecularColor(Color3{0.4f});
        
        bondMesh.draw(phongShader);
    }
    
    GL::Renderer::disable(GL::Renderer::Feature::Blending);
}

void Rendering::drawFragmentHighlights(const MoleculeViewer& viewer, const Matrix4& P, const Matrix4& V) {
    const auto& fragments = viewer.getFragments();
    const auto& highlightMesh = viewer.getHighlightMesh();
    auto& flatShader = const_cast<MoleculeViewer&>(viewer).getFlatShader();
    
    GL::Renderer::setLineWidth(2.0f);
    
    for(const auto& fragment : fragments) {
        if(!fragment.highlighted) continue;
        
        Matrix4 transformation = Matrix4::translation(fragment.center) *
                               Matrix4::scaling(fragment.boundingBoxSize);
        
        flatShader.setTransformationProjectionMatrix(P * V * transformation)
                  .setColor(Color3{1.0f, 1.0f, 0.0f}); // Yellow highlight
        
        highlightMesh.draw(flatShader);
    }
    
    GL::Renderer::setLineWidth(1.0f);
}

void Rendering::finishImGui(ImGuiIntegration::Context& imgui) {
    imgui.drawFrame();
}

void Rendering::drawMoleculeInfo(const MoleculeViewer& viewer) {
    const auto& molInfo = viewer.getMoleculeInfo();
    
    if(ImGui::Begin("Molecule Information")) {
        ImGui::Text("Name: %s", molInfo.name.c_str());
        ImGui::Text("Formula: %s", molInfo.formula.c_str());
        ImGui::Text("Atoms: %zu", molInfo.atomCount);
        ImGui::Text("Bonds: %zu", molInfo.bondCount);
        ImGui::Text("Molecular Weight: %.3f g/mol", molInfo.molecularWeight);
        
        ImGui::Separator();
        
        // Rendering controls
        float atomScale = viewer.getAtomScale();
        float bondRadius = viewer.getBondRadius();
        
        if(ImGui::SliderFloat("Atom Scale", const_cast<float*>(&atomScale), 0.1f, 3.0f)) {
            const_cast<MoleculeViewer&>(viewer).setAtomScale(atomScale);
        }
        
        if(ImGui::SliderFloat("Bond Radius", const_cast<float*>(&bondRadius), 0.01f, 0.5f)) {
            const_cast<MoleculeViewer&>(viewer).setBondRadius(bondRadius);
        }
        
        // Crop controls
        if(viewer.getCropMode()) {
            ImGui::Separator();
            ImGui::Text("Crop Parameters");
            
            auto cropParams = viewer.getCropParameters();
            bool changed = false;
            
            changed |= ImGui::SliderFloat("U Min", &cropParams.uMin, 0.0f, 1.0f);
            changed |= ImGui::SliderFloat("U Max", &cropParams.uMax, 0.0f, 1.0f);
            changed |= ImGui::SliderFloat("V Min", &cropParams.vMin, 0.0f, 1.0f);
            changed |= ImGui::SliderFloat("V Max", &cropParams.vMax, 0.0f, 1.0f);
            changed |= ImGui::SliderFloat("W Min", &cropParams.wMin, 0.0f, 1.0f);
            changed |= ImGui::SliderFloat("W Max", &cropParams.wMax, 0.0f, 1.0f);
            
            if(changed) {
                const_cast<MoleculeViewer&>(viewer).setCropParameters(cropParams);
            }
            
            if(ImGui::Button("Reset Crop")) {
                const_cast<MoleculeViewer&>(viewer).resetCrop();
            }
        }
    }
    ImGui::End();
}

void Rendering::drawPerformanceInfo(const MoleculeViewer& viewer) {
    const auto& renderStats = viewer.getRenderStats();
    
    if(ImGui::Begin("Performance")) {
        ImGui::Text("Atoms Rendered: %zu", renderStats.atomsRendered);
        ImGui::Text("Bonds Rendered: %zu", renderStats.bondsRendered);
        ImGui::Text("Draw Calls: %zu", renderStats.drawCalls);
        
        ImGui::Separator();
        ImGui::Text("Application average %.3f ms/frame (%.1f FPS)", 
                   1000.0f / ImGui::GetIO().Framerate, ImGui::GetIO().Framerate);
        
        // Fragment information
        const auto& fragments = viewer.getFragments();
        if(!fragments.empty()) {
            ImGui::Separator();
            ImGui::Text("Fragments: %zu", fragments.size());
            
            for(size_t i = 0; i < fragments.size(); ++i) {
                const auto& fragment = fragments[i];
                bool highlighted = fragment.highlighted;
                
                if(ImGui::Checkbox(("Fragment " + std::to_string(i)).c_str(), &highlighted)) {
                    // This would need a setter method in MoleculeViewer
                    // const_cast<Fragment&>(fragment).highlighted = highlighted;
                }
                ImGui::SameLine();
                ImGui::Text("(%zu atoms)", fragment.atomIndices.size());
            }
        }
    }
    ImGui::End();
}