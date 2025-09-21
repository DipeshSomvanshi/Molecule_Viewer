#include "FileIO.h"
#include <chemfiles.hpp>
#include <Magnum/Shaders/FlatGL.h>
#include <Magnum/Math/Constants.h>
#include <Corrade/Containers/ArrayView.h>
#include <Corrade/Utility/Debug.h>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <commdlg.h>
#endif

using namespace Magnum;

bool FileIO::loadXYZ(const std::string& path, 
                     std::vector<Vector3>& pos, 
                     std::vector<std::string>& elem,
                     Cell& cell,
                     Vector3& pivot,
                     float& scale,
                     GL::Buffer& frameVbo,
                     GL::Buffer& frameIbo,
                     GL::Mesh& frame) {
    try {
        chemfiles::Trajectory t(path);
        chemfiles::Frame f = t.read();
        auto& p = f.positions();
        auto& top = f.topology();

        pos.clear(); 
        elem.clear();
        pos.reserve(p.size()); 
        elem.reserve(p.size());
        
        for(size_t i = 0; i < p.size(); ++i) {
            pos.emplace_back(float(p[i][0]), float(p[i][1]), float(p[i][2]));
            elem.emplace_back(top[i].type());
        }

        bool haveCell = false;
        Vector3 aVec{}, bVec{}, cVec{};
        {
            const auto cellData = f.cell();
            if(cellData.volume() > 0.0) {
                const auto M = cellData.matrix();
                aVec = Vector3{float(M[0][0]), float(M[0][1]), float(M[0][2])};
                bVec = Vector3{float(M[1][0]), float(M[1][1]), float(M[1][2])};
                cVec = Vector3{float(M[2][0]), float(M[2][1]), float(M[2][2])};
                haveCell = true;
            }
        }

        // Pick pivot: cell center if available, else centroid
        if(haveCell) {
            pivot = 0.5f * (aVec + bVec + cVec);
        } else {
            pivot = Vector3{0.0f};
            for(const auto& v : pos) pivot += v;
            if(!pos.empty()) pivot /= Float(pos.size());
        }

        // Scale so content fits ~1.6 units radius
        Float maxr = 1.0f;
        for(const auto& v : pos) {
            maxr = Math::max(maxr, (v - pivot).length());
        }
        if(haveCell) {
            maxr = Math::max(maxr, (aVec - pivot).length());
            maxr = Math::max(maxr, (bVec - pivot).length());
            maxr = Math::max(maxr, (cVec - pivot).length());
            maxr = Math::max(maxr, (aVec + bVec + cVec - pivot).length());
        }
        const Float s = 1.6f / Math::max(1.0f, maxr);
        scale = s;

        // Apply normalization to atoms
        for(auto& v : pos) v = (v - pivot) * s;

        // Define cell consistent with scaled atoms
        if(haveCell) {
            const Vector3 O = (Vector3{0.0f} - pivot) * scale;
            cell.O = O;
            cell.A = aVec * scale;
            cell.B = bVec * scale;
            cell.C = cVec * scale;
            cell.M = Matrix3{cell.A, cell.B, cell.C};
            cell.invM = cell.M.inverted();
            cell.valid = true;
            
            // Build frame from cell
            const Vector3 framePoints[8] = {
                O, O + cell.A, O + cell.B, O + cell.A + cell.B,
                O + cell.C, O + cell.A + cell.C, O + cell.B + cell.C, O + cell.A + cell.B + cell.C
            };
            const UnsignedShort frameIndices[] = {
                0,1, 0,2, 1,3, 2,3,      // bottom
                0,4, 1,5, 2,6, 3,7,      // verticals
                4,5, 4,6, 5,7, 6,7       // top
            };
            
            if(!frameVbo.id()) {
                frameVbo = GL::Buffer{};
                frameIbo = GL::Buffer{};
            }
            frameVbo.setData(Containers::arrayView(framePoints), GL::BufferUsage::StaticDraw);
            frameIbo.setData(Containers::arrayView(frameIndices), GL::BufferUsage::StaticDraw);
            frame = GL::Mesh{GL::MeshPrimitive::Lines};
            frame.setCount(Containers::arraySize(frameIndices))
                 .addVertexBuffer(frameVbo, 0, Shaders::FlatGL3D::Position{})
                 .setIndexBuffer(frameIbo, 0, GL::MeshIndexType::UnsignedShort);
        } else {
            // AABB case
            Vector3 minP{Constants::inf()}, maxP{-Constants::inf()};
            for(const auto& v : pos) {
                minP = Math::min(minP, v);
                maxP = Math::max(maxP, v);
            }
            const Vector3 A = {maxP.x() - minP.x(), 0, 0};
            const Vector3 B = {0, maxP.y() - minP.y(), 0};
            const Vector3 C = {0, 0, maxP.z() - minP.z()};
            
            cell.O = minP;
            cell.A = A;
            cell.B = B;
            cell.C = C;
            cell.M = Matrix3{A, B, C};
            cell.invM = cell.M.inverted();
            cell.valid = true;
            
            // Build frame from AABB
            const Vector3 framePoints[8] = {
                minP, minP + A, minP + B, minP + A + B,
                minP + C, minP + A + C, minP + B + C, minP + A + B + C
            };
            const UnsignedShort frameIndices[] = {
                0,1, 0,2, 1,3, 2,3,      // bottom
                0,4, 1,5, 2,6, 3,7,      // verticals
                4,5, 4,6, 5,7, 6,7       // top
            };
            
            if(!frameVbo.id()) {
                frameVbo = GL::Buffer{};
                frameIbo = GL::Buffer{};
            }
            frameVbo.setData(Containers::arrayView(framePoints), GL::BufferUsage::StaticDraw);
            frameIbo.setData(Containers::arrayView(frameIndices), GL::BufferUsage::StaticDraw);
            frame = GL::Mesh{GL::MeshPrimitive::Lines};
            frame.setCount(Containers::arraySize(frameIndices))
                 .addVertexBuffer(frameVbo, 0, Shaders::FlatGL3D::Position{})
                 .setIndexBuffer(frameIbo, 0, GL::MeshIndexType::UnsignedShort);
        }

        return true;
    } catch(const std::exception& e) {
        Error{} << "XYZ load failed:" << e.what();
        return false;
    }
}

#ifdef _WIN32
std::string FileIO::openFileDialog() {
    wchar_t file[MAX_PATH] = L"";
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFilter = L"XYZ files (*.xyz)\0*.xyz\0All files (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;
    if(GetOpenFileNameW(&ofn)) {
        int len = WideCharToMultiByte(CP_UTF8,0,file,-1,nullptr,0,nullptr,nullptr);
        std::string out(len-1,'\0');
        WideCharToMultiByte(CP_UTF8,0,file,-1,out.data(),len,nullptr,nullptr);
        return out;
    }
    return {};
}
#endif