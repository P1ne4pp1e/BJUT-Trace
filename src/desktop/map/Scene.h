#pragma once
#include "Map.h"
#include <windows.h>
#include <gl/GL.h>
#include <cstdint>
#include <array>

namespace trace {
struct SceneView {
    Camera camera;
    int width = 0, height = 0;
    bool indoor = false;
    int level = 0;
    int target = -1;
    bool heat = false;
    std::vector<int> totals;
    double separation = 67;
};

class Scene {
public:
    void open(HWND window, bool forceSoftware = false);
    void close();
    void render(const SceneView& view, bool fast);
    int pick(int x, int y) const;
    int hoverId(int x, int y) const;
    const std::vector<DWORD>& pixels() const { return image; }
    bool ready() const { return context != nullptr || software(); }
    bool software() const { return !campus.vertices.empty(); }

private:
    struct Vertex {
        float x, y, z, r, g, b;
    };
    struct Group {
        int first, count, id, level;
    };
    struct Model {
        std::vector<Group> groups;
        std::vector<Vertex> vertices;
        void upload();
        GLuint buffer = 0, shadows = 0;
        void load(int resource, bool library);
    };
    struct Target {
        GLuint frame = 0, color = 0, depth = 0;
        int w = 0, h = 0;
        void resize(int width, int height);
        void clear();
    };
    void openGraphics();
    void closeGraphics();
    void renderHardware(const SceneView& view, bool fast);
    void renderSoftware(const SceneView& view);
    static std::array<float, 4> tintFor(const SceneView& view, int id);
    std::vector<float> depth;
    void makeShadowMap(Model& model, bool library);
    void draw(const SceneView& view, bool shadow, bool motion = false);
    std::vector<DWORD> image;
    Model campus, library;
    HWND handle = nullptr;
    HGLRC context = nullptr;
    HDC dc = nullptr;
    Target main, resolved;
    GLuint program = 0;
    int ratio = 1;
};
} // namespace trace
