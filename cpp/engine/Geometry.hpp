#pragma once
#include <vector>
#include "Mat4.hpp"

// Вершина кристалла: позиция + нормаль грани (плоское освещение в шейдере).
struct CrystalVertex { float px, py, pz, nx, ny, nz; };

namespace Geometry {
    // Шестигранная бипирамида — тот же силуэт, что был в SwiftUI-версии,
    // но теперь настоящая 3D-сетка, а не ручная проекция на Canvas.
    std::vector<CrystalVertex> crystal();
}
