#include "Scene.h"
#include <algorithm>
#include <cmath>
#include <numbers>

using namespace std;
namespace trace {
namespace {
struct Point3 {
    float x, y, depth;
};

// 划分为左右两条边，逐行插值到像素中心。相邻三角形使用左闭右开的覆盖规则。
Point3 atY(Point3 a, Point3 b, float y) {
    float k = (y - a.y) / (b.y - a.y);
    return {a.x + (b.x - a.x) * k, y, a.depth + (b.depth - a.depth) * k};
}
int edge(float v, int limit) {
    return int(clamp(ceilf(v - .5f), 0.f, float(limit)));
}

void raster(Point3 a, Point3 b, Point3 c, DWORD color, int width, int height, DWORD* image, float* depth) {
    if (a.y > b.y) swap(a, b);
    if (b.y > c.y) swap(b, c);
    if (a.y > b.y) swap(a, b);
    int last = edge(c.y, height);
    for (int y = edge(a.y, height); y < last; ++y) {
        float py = y + .5f;
        auto left = atY(a, c, py);
        auto right = py < b.y ? atY(a, b, py) : atY(b, c, py);
        if (left.x > right.x) swap(left, right);
        int first = edge(left.x, width), end = edge(right.x, width);
        if (first >= end) continue;
        float step = (right.depth - left.depth) / (right.x - left.x);
        float z = left.depth + (first + .5f - left.x) * step;
        size_t i = size_t(y) * width + first;
        for (int x = first; x < end; ++x, ++i, z += step) {
            if (z > depth[i]) {
                image[i] = color;
                depth[i] = z;
            }
        }
    }
}
DWORD channel(float base, float overlay, float amount) {
    return DWORD(clamp(base + (overlay - base) * amount, 0.f, 1.f) * 255.f + .5f);
}
} // namespace

void Scene::renderSoftware(const SceneView& view) {
    // 无可用显卡驱动时仍绘制原始立体网格，保留楼层分离、热度与像素级拾取，省去投影阴影。
    ratio = 1;
    resolved.w = view.width;
    resolved.h = view.height;
    image.assign(size_t(view.width) * view.height, 0x00e8f0f1u);
    depth.assign(image.size(), -numeric_limits<float>::infinity());
    const auto& model = view.indoor ? library : campus;
    const auto& cam = view.camera;
    double a = cam.yaw * numbers::pi / 180, e = cam.pitch * numbers::pi / 180;
    float cx = float(cam.center.x), cy = float(cam.center.y), scale = float(cam.scale);
    float ca = float(cos(a)), sa = float(sin(a)), ce = float(cos(e)), se = float(sin(e));
    for (const auto& group : model.groups) {
        if (view.indoor && view.level && view.level != group.level) continue;
        float dz = float((view.level ? 0. : max(0, group.level - 1) * view.separation) - cam.z);
        auto project = [&](const Vertex& v) -> Point3 {
            float dx = v.x - cx, dy = v.y - cy, z = v.z + dz;
            float across = dx * ca - dy * sa, forward = dx * sa + dy * ca;
            return {view.width * .5f + across * scale, view.height * .5f + (forward * se - z * ce) * scale,
                    forward * ce + z * se};
        };
        auto t = tintFor(view, group.id);
        for (int i = group.first; i < group.first + group.count; i += 3) {
            const Vertex* triangle = model.vertices.data() + i;
            auto a0 = project(triangle[0]), a1 = project(triangle[1]), a2 = project(triangle[2]);
            if (max({a0.x, a1.x, a2.x}) <= 0 || min({a0.x, a1.x, a2.x}) >= view.width ||
                max({a0.y, a1.y, a2.y}) <= 0 || min({a0.y, a1.y, a2.y}) >= view.height)
                continue;
            DWORD ink = (DWORD(group.id) << 24) | (channel(triangle->r, t[0], t[3]) << 16) |
                        (channel(triangle->g, t[1], t[3]) << 8) | channel(triangle->b, t[2], t[3]);
            raster(a0, a1, a2, ink, view.width, view.height, image.data(), depth.data());
        }
    }
}
} // namespace trace
