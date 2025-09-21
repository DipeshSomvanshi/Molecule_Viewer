#include "MoleculeViewer.h"
#include "CropSystem.h"
#include "FileIO.h"

#include <Magnum/Math/Math.h>
#include <cstdio>

using namespace Magnum;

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
            
            if (_draggedFace >= CropFace::Corner000 && _draggedFace <= CropFace::Corner111) {
                _scaleCenter = Vector3{(_crop.u0 + _crop.u1) * 0.5f, 
                                      (_crop.v0 + _crop.v1) * 0.5f, 
                                      (_crop.w0 + _crop.w1) * 0.5f};
                _initialCropSize = Vector3{_crop.u1 - _crop.u0, 
                                          _crop.v1 - _crop.v0, 
                                          _crop.w1 - _crop.w0};
            } else {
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
        CropSystem::updateFromDrag(*this, currentPos);
        redraw();
        e.setAccepted();
    } else if (_cropMode) {
        const Matrix4 P = _ortho ? 
            Matrix4::orthographicProjection({2.5f*Vector2{windowSize()}.aspectRatio(), 2.5f}, 0.01f, 100.0f) :
            Matrix4::perspectiveProjection(Deg{35.0f}, Vector2{windowSize()}.aspectRatio(), 0.01f, 100.0f);
        const Matrix4 V = Matrix4::translation(Vector3::zAxis(-_dist)) *
                         Matrix4::rotationY(Deg{_yawDeg}) * Matrix4::rotationX(Deg{_pitchDeg});
        
        _hoveredFace = CropSystem::pickFace(*this, currentPos, P * V);
        redraw();
        e.setAccepted();
    } else if (_dragging) {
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

    if(e.key()==KeyEvent::Key::F &&
       !(e.modifiers() & (KeyEvent::Modifier::Ctrl|KeyEvent::Modifier::Alt|KeyEvent::Modifier::Shift))){
        _showFrame = !_showFrame; redraw(); e.setAccepted(); return;
    }

    if(e.key()==KeyEvent::Key::C &&
       !(e.modifiers() & (KeyEvent::Modifier::Ctrl|KeyEvent::Modifier::Alt|KeyEvent::Modifier::Shift))){
        _cropMode = !_cropMode; 
        std::puts(_cropMode ? "[Crop] Crop mode enabled" : "[Crop] Crop mode disabled");
        redraw(); e.setAccepted(); return;
    }

#ifdef _WIN32
    if(e.key()==KeyEvent::Key::O && (e.modifiers() & KeyEvent::Modifier::Ctrl)){
        if(auto p = FileIO::openFileDialog(); !p.empty()) {
            FileIO::loadXYZ(p, _pos, _elem, _cell, _pivot, _scale, _frameVbo, _frameIbo, _frame);
        }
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