#include "Geometry.hpp"
#include <cmath>

namespace {
void pushTri(std::vector<CrystalVertex>& out, Vec3 a, Vec3 b, Vec3 c) {
    Vec3 n = normalize(cross(b - a, c - a));
    for (const Vec3& p : {a, b, c})
        out.push_back({p.x, p.y, p.z, n.x, n.y, n.z});
}
}

namespace Geometry {

std::vector<CrystalVertex> crystal() {
    std::vector<CrystalVertex> verts;
    verts.reserve(24 * 3);

    Vec3 upper[6], lower[6];
    for (int i = 0; i < 6; ++i) {
        float a = float(i) * 3.14159265f / 3.0f;
        upper[i] = {std::cos(a) * 0.85f, 0.42f, std::sin(a) * 0.85f};
        lower[i] = {upper[i].x, -0.42f, upper[i].z};
    }
    const Vec3 topApex{0, 1.5f, 0}, bottomApex{0, -1.5f, 0};

    for (int i = 0; i < 6; ++i) {
        int j = (i + 1) % 6;
        pushTri(verts, topApex, upper[i], upper[j]);
        pushTri(verts, upper[i], upper[j], lower[j]);
        pushTri(verts, upper[i], lower[j], lower[i]);
        pushTri(verts, bottomApex, lower[j], lower[i]);
    }
    return verts;
}

} // namespace Geometry
