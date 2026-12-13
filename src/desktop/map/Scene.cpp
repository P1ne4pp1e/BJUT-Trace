#include "Scene.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <stdexcept>
#include <string>

using namespace std;

namespace {
constexpr GLenum ArrayBuffer = 0x8892, StaticDraw = 0x88E4;
constexpr GLenum Frame = 0x8D40, ReadFrame = 0x8CA8, WriteFrame = 0x8CA9;
constexpr GLenum Color0 = 0x8CE0, Depth = 0x8D00, Depth24 = 0x81A6;
constexpr GLenum FrameOK = 0x8CD5, BGRA = 0x80E1, ClampEdge = 0x812F;

// Windows SDK 的 GL.h 只声明 1.1，在当前窗口的上下文中加载实际使用的接口。
#define GL_ENTRY(name, ret, ...) static ret(APIENTRY* name)(__VA_ARGS__) = nullptr
GL_ENTRY(glGenBuffers, void, GLsizei, GLuint*);
GL_ENTRY(glBindBuffer, void, GLenum, GLuint);
GL_ENTRY(glBufferData, void, GLenum, ptrdiff_t, const void*, GLenum);
GL_ENTRY(glDeleteBuffers, void, GLsizei, const GLuint*);
GL_ENTRY(glGenFramebuffers, void, GLsizei, GLuint*);
GL_ENTRY(glDeleteFramebuffers, void, GLsizei, const GLuint*);
GL_ENTRY(glBindFramebuffer, void, GLenum, GLuint);
GL_ENTRY(glFramebufferTexture2D, void, GLenum, GLenum, GLenum, GLuint, GLint);
GL_ENTRY(glCheckFramebufferStatus, GLenum, GLenum);
GL_ENTRY(glBlitFramebuffer, void, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum);
GL_ENTRY(glCreateShader, GLuint, GLenum);
GL_ENTRY(glDeleteShader, void, GLuint);
GL_ENTRY(glShaderSource, void, GLuint, GLsizei, const char* const*, const GLint*);
GL_ENTRY(glCompileShader, void, GLuint);
GL_ENTRY(glGetShaderiv, void, GLuint, GLenum, GLint*);
GL_ENTRY(glGetShaderInfoLog, void, GLuint, GLsizei, GLsizei*, char*);
GL_ENTRY(glCreateProgram, GLuint);
GL_ENTRY(glDeleteProgram, void, GLuint);
GL_ENTRY(glAttachShader, void, GLuint, GLuint);
GL_ENTRY(glLinkProgram, void, GLuint);
GL_ENTRY(glUseProgram, void, GLuint);
GL_ENTRY(glGetProgramiv, void, GLuint, GLenum, GLint*);
GL_ENTRY(glGetProgramInfoLog, void, GLuint, GLsizei, GLsizei*, char*);
GL_ENTRY(glGetUniformLocation, GLint, GLuint, const char*);
GL_ENTRY(glUniform4f, void, GLint, GLfloat, GLfloat, GLfloat, GLfloat);
GL_ENTRY(glUniform1i, void, GLint, GLint);
GL_ENTRY(glUniform1f, void, GLint, GLfloat);
#undef GL_ENTRY

template <class T> void bindFunction(T& func, const char* name) {
    PROC address = wglGetProcAddress(name);
    if (!address || uintptr_t(address) < 4 || intptr_t(address) == -1)
        throw runtime_error(string("Missing OpenGL entry point: ") + name);
    static_assert(sizeof(func) == sizeof(address));
    memcpy(&func, &address, sizeof(func));
}

void loadFunctions() {
#define LOAD(fn) bindFunction(fn, #fn)
    LOAD(glGenBuffers);
    LOAD(glBindBuffer);
    LOAD(glBufferData);
    LOAD(glDeleteBuffers);
    LOAD(glGenFramebuffers);
    LOAD(glDeleteFramebuffers);
    LOAD(glBindFramebuffer);
    LOAD(glFramebufferTexture2D);
    LOAD(glCheckFramebufferStatus);
    LOAD(glBlitFramebuffer);
    LOAD(glCreateShader);
    LOAD(glShaderSource);
    LOAD(glCompileShader);
    LOAD(glGetShaderiv);
    LOAD(glGetShaderInfoLog);
    LOAD(glCreateProgram);
    LOAD(glAttachShader);
    LOAD(glLinkProgram);
    LOAD(glUseProgram);
    LOAD(glGetProgramiv);
    LOAD(glGetProgramInfoLog);
    LOAD(glGetUniformLocation);
    LOAD(glUniform4f);
    LOAD(glUniform1i);
    LOAD(glUniform1f);
    LOAD(glDeleteShader);
    LOAD(glDeleteProgram);
#undef LOAD
}

GLuint texture(int w, int h, bool depth) {
    GLuint id = 0;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, ClampEdge);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, ClampEdge);
    glTexImage2D(GL_TEXTURE_2D, 0, depth ? Depth24 : GL_RGBA8, w, h, 0, depth ? GL_DEPTH_COMPONENT : GL_RGBA,
                 depth ? GL_UNSIGNED_INT : GL_UNSIGNED_BYTE, nullptr);
    return id;
}

const char* vs = R"GLSL(
#version 120
uniform vec4 camera;
uniform vec4 angle;
uniform vec4 frame;
uniform vec4 group;
uniform vec4 tint;
uniform int lightPass;
varying vec3 shadePos;
varying vec3 color;

void main() {
    vec3 p = gl_Vertex.xyz;
    // 独立光照图平铺四块楼板，避免垂直展开距离影响阴影。
    vec2 uv = p.xy + vec2(0.68, -0.27) * p.z;
    uv = (uv + vec2(group.y * 144.0, 0.0) + frame.w) / frame.z;
    shadePos = vec3(uv, 0.5-p.z/256.0);
    if (lightPass == 1) {
        gl_Position = vec4(2.0*shadePos-1.0, 1.0);
    } else {
        p.z += group.x;
        vec3 d = p-camera.xyz;
        float across = d.x*angle.x - d.y*angle.y;
        float forward = d.x*angle.y + d.y*angle.x;
        float down = forward*angle.w - d.z*angle.z;
        float toward = forward*angle.z + d.z*angle.w;
        gl_Position = vec4(vec2(across,-down)*frame.xy*camera.w, -toward/3500.0, 1.0);
    }
    color = mix(gl_Color.rgb, tint.rgb, tint.a);
}
)GLSL";

const char* fs = R"GLSL(
#version 120
uniform sampler2DShadow sun;
uniform vec4 group;
uniform int lightPass;
uniform float sampleStep;
varying vec3 shadePos;
varying vec3 color;
void main() {
    if (lightPass == 1) {
        gl_FragColor = vec4(1.0);
        return;
    }
    // 陡立面的采样深度变化远高于地面，随斜率增加偏移以避免墙上的横纹。
    float slope = (abs(dFdx(shadePos.z)) + abs(dFdy(shadePos.z))) * sampleStep;
    float spread = max(length(dFdx(shadePos.xy)), length(dFdy(shadePos.xy)));
    float bias = 0.0015 + min(0.006, slope / max(spread, 0.00001));
    vec3 p = shadePos - vec3(0.0, 0.0, bias);
    vec2 a = vec2(sampleStep*0.72, sampleStep*0.22);
    vec2 b = vec2(-a.y, a.x);
    float lit = lightPass==2 ? shadow2D(sun,p).r : 0.25 * (shadow2D(sun, p+vec3(a,0)).r + shadow2D(sun, p-vec3(a,0)).r
                      + shadow2D(sun, p+vec3(b,0)).r + shadow2D(sun, p-vec3(b,0)).r);
    vec3 ink = color*mix(vec3(0.78,0.815,0.84), vec3(1.0), lit);
    // 不透明场景借用 alpha 通道存储图元编号。拾取与屏幕共享同一深度测试。
    gl_FragColor = vec4(ink,group.z);
}
)GLSL";

void compile(GLuint program, GLenum type, const char* code) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &code, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, 0x8B81, &ok);
    if (!ok) {
        char info[2048] = {};
        glGetShaderInfoLog(shader, sizeof(info), nullptr, info);
        glDeleteShader(shader);
        throw runtime_error(string("OpenGL shader: ") + info);
    }
    glAttachShader(program, shader);
    glDeleteShader(shader);
}

class MeshReader {
public:
    explicit MeshReader(int id) {
        HMODULE mod = GetModuleHandleW(nullptr);
        auto r = FindResourceW(mod, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(10));
        if (!r) throw runtime_error("Missing embedded model");
        data = static_cast<const uint8_t*>(LockResource(LoadResource(mod, r)));
        left = SizeofResource(mod, r);
        if (!data || bytes(4) != "TRC1") throw runtime_error("Invalid embedded model");
    }
    string bytes(size_t size) {
        check(size);
        string result(reinterpret_cast<const char*>(data), size);
        data += size;
        left -= size;
        return result;
    }
    template <typename T> T read() {
        check(sizeof(T));
        T v;
        memcpy(&v, data, sizeof(T));
        data += sizeof(T);
        left -= sizeof(T);
        return v;
    }

private:
    void check(size_t n) const {
        if (n > left) throw runtime_error("Truncated mesh data");
    }
    const uint8_t* data;
    size_t left;
};
} // namespace

namespace trace {
void Scene::Model::load(int resource, bool indoor) {
    MeshReader reader(resource);
    groups.clear();
    vertices.clear();
    const uint32_t count = reader.read<uint32_t>();
    if (count > 500) throw runtime_error("Invalid group count");
    for (uint32_t i = 0; i < count; ++i) {
        auto len = reader.read<uint8_t>();
        int level = reader.read<uint8_t>();
        int n = reader.read<int32_t>();
        if (n < 0 || n > 500000) throw runtime_error("Invalid triangle count");
        string key = reader.bytes(len);
        int code = indoor ? 240 + level : 0;
        if (!key.empty()) code = 1 + (indoor ? zoneIndex(key) : placeIndex(key));
        groups.push_back({int(vertices.size()), n * 3, code, level});
        for (int j = 0; j < n; ++j) {
            float red = reader.read<uint8_t>() / 255.f;
            float green = reader.read<uint8_t>() / 255.f;
            float blue = reader.read<uint8_t>() / 255.f;
            array<Vertex, 3> tri = {};
            for (Vertex& v : tri) {
                v.x = reader.read<uint16_t>() / 32.f - 8;
                v.y = reader.read<uint16_t>() / 32.f - 8;
                v.z = reader.read<int16_t>() / 256.f;
            }
            const auto& [o, a, b] = tri;
            float ax = a.x - o.x, ay = o.y - a.y, az = a.z - o.z;
            float bx = b.x - o.x, by = o.y - b.y, bz = b.z - o.z;
            float nx = ay * bz - az * by, ny = az * bx - ax * bz, nz = ax * by - ay * bx;
            float lenNormal = max(.00001f, sqrtf(nx * nx + ny * ny + nz * nz));
            float light = (-.68f * nx - .27f * ny + nz) / lenNormal;
            float brightness = clamp(.87f + .143f * light, .75f, 1.03f);
            for (auto& v : tri) {
                v.r = red * brightness;
                v.g = green * brightness;
                v.b = blue * (.96f * brightness + .043f);
                vertices.push_back(v);
            }
        }
    }
}

void Scene::Model::upload() {
    // 场景几何只读。一次上传后就能释放内存中的顶点。
    glGenBuffers(1, &buffer);
    glBindBuffer(ArrayBuffer, buffer);
    glBufferData(ArrayBuffer, ptrdiff_t(sizeof(Vertex) * vertices.size()), vertices.data(), StaticDraw);
    glBindBuffer(ArrayBuffer, 0);
    if (glGetError() != GL_NO_ERROR) throw runtime_error("cannot upload campus geometry");
}

void Scene::Target::clear() {
    if (!frame) return;
    glDeleteFramebuffers(1, &frame);
    glDeleteTextures(1, &color);
    glDeleteTextures(1, &depth);
    frame = color = depth = 0;
}

void Scene::Target::resize(int width, int height) {
    if (frame && w == width && h == height) return;
    clear();
    w = width;
    h = height;
    glGenFramebuffers(1, &frame);
    glBindFramebuffer(Frame, frame);
    color = texture(w, h, false);
    depth = texture(w, h, true);
    glFramebufferTexture2D(Frame, Color0, GL_TEXTURE_2D, color, 0);
    glFramebufferTexture2D(Frame, Depth, GL_TEXTURE_2D, depth, 0);
    glDrawBuffer(Color0);
    glReadBuffer(Color0);
    if (glCheckFramebufferStatus(Frame) != FrameOK) throw runtime_error("Cannot allocate the map buffer");
}

void Scene::open(HWND window, bool forceSoftware) {
    close();
    handle = window;
    // 资源损坏要直接报错，仅针对驱动或显存问题使用软件绘制。
    campus.load(101, false);
    library.load(102, true);
    if (forceSoftware) return;
    try {
        openGraphics();
        vector<Vertex>().swap(campus.vertices);
        vector<Vertex>().swap(library.vertices);
    } catch (const runtime_error& e) {
        OutputDebugStringA(("BJUT-Trace: switching to CPU renderer. "s + e.what() + "\n").c_str());
        closeGraphics();
    }
}

void Scene::openGraphics() {
    dc = GetDC(handle);
    PIXELFORMATDESCRIPTOR pfd{};
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_SUPPORT_OPENGL | PFD_DRAW_TO_WINDOW | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cDepthBits = 24;
    int pixel = ChoosePixelFormat(dc, &pfd);
    if (!pixel || !SetPixelFormat(dc, pixel, &pfd)) throw runtime_error("OpenGL pixel format unavailable");
    context = wglCreateContext(dc);
    if (!context || !wglMakeCurrent(dc, context)) throw runtime_error("Cannot initialize OpenGL");
    loadFunctions();
    program = glCreateProgram();
    compile(program, 0x8B31, vs);
    compile(program, 0x8B30, fs);
    glLinkProgram(program);
    GLint ok = 0;
    glGetProgramiv(program, 0x8B82, &ok);
    if (!ok) {
        char info[2048] = {};
        glGetProgramInfoLog(program, sizeof(info), nullptr, info);
        throw runtime_error(string("OpenGL link: ") + info);
    }
    glUseProgram(program);
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_DITHER);
    glDisable(GL_BLEND);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    campus.upload();
    library.upload();
    makeShadowMap(campus, false);
    makeShadowMap(library, true);
}

void Scene::close() {
    closeGraphics();
    campus = {};
    library = {};
    image.clear();
    depth.clear();
    handle = nullptr;
}

void Scene::closeGraphics() {
    if (context) {
        main.clear();
        resolved.clear();
        if (campus.buffer) glDeleteBuffers(1, &campus.buffer);
        if (library.buffer) glDeleteBuffers(1, &library.buffer);
        if (program) glDeleteProgram(program);
        if (campus.shadows) glDeleteTextures(1, &campus.shadows);
        if (library.shadows) glDeleteTextures(1, &library.shadows);
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(context);
        context = nullptr;
    }
    program = 0;
    campus.buffer = library.buffer = campus.shadows = library.shadows = 0;
    main = resolved = {};
    if (dc) ReleaseDC(handle, dc);
    dc = nullptr;
}

void Scene::makeShadowMap(Model& model, bool indoor) {
    const int side = indoor ? 2048 : 4096;
    GLuint fbo = 0;
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(Frame, fbo);
    model.shadows = texture(side, side, true);
    glTexParameteri(GL_TEXTURE_2D, 0x884C, 0x884E);
    glTexParameteri(GL_TEXTURE_2D, 0x884D, GL_LEQUAL);
    glFramebufferTexture2D(Frame, Depth, GL_TEXTURE_2D, model.shadows, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    if (glCheckFramebufferStatus(Frame) != FrameOK) throw runtime_error("Invalid shadow buffer");
    glViewport(0, 0, side, side);
    glClear(GL_DEPTH_BUFFER_BIT);
    SceneView view{};
    view.width = view.height = side;
    view.indoor = indoor;
    draw(view, true);
    glBindFramebuffer(Frame, 0);
    glDeleteFramebuffers(1, &fbo);
}

array<float, 4> Scene::tintFor(const SceneView& view, int id) {
    if (id && id == view.target + 1) {
        // 拉近后逐渐让出建筑原色，选中状态仍由深色地名标识。
        float amount =
            view.indoor ? .48f : clamp(float(.61 - 190 * view.camera.scale / view.width), .045f, .48f);
        return {.05f, .63f, .65f, amount};
    }
    if (view.heat && id && id <= int(view.totals.size()) && view.totals[id - 1] > 0) {
        float power = min(1.f, view.totals[id - 1] * .25f);
        return {1.f, .76f - .44f * power, .20f, .55f + .34f * power};
    }
    return {};
}

void Scene::draw(const SceneView& view, bool shadow, bool motion) {
    const auto& model = view.indoor ? library : campus;
    auto id = [&](const char* name) { return glGetUniformLocation(program, name); };
    auto& cam = view.camera;
    double a = cam.yaw * numbers::pi / 180, e = cam.pitch * numbers::pi / 180;
    glUniform1i(id("lightPass"), shadow ? 1 : motion ? 2 : 0);
    glUniform1i(id("sun"), 0);
    glUniform1f(id("sampleStep"), 1.f / (view.indoor ? 2048 : 4096));
    glUniform4f(id("frame"), 2.f / float(view.width), (motion ? -2.f : 2.f) / float(view.height),
                view.indoor ? 640.f : 2000.f, view.indoor ? 20.f : 64.f);
    glUniform4f(id("camera"), float(cam.center.x), float(cam.center.y), float(cam.z), float(cam.scale));
    glUniform4f(id("angle"), float(cos(a)), float(sin(a)), float(cos(e)), float(sin(e)));
    glBindTexture(GL_TEXTURE_2D, shadow ? 0 : model.shadows);
    glBindBuffer(ArrayBuffer, model.buffer);
    glVertexPointer(3, GL_FLOAT, sizeof(Vertex), nullptr);
    glColorPointer(3, GL_FLOAT, sizeof(Vertex), reinterpret_cast<const void*>(offsetof(Vertex, r)));
    auto group = id("group"), tint = id("tint");
    for (auto& g : model.groups) {
        if (view.indoor && view.level && view.level != g.level) continue;
        float layer = float(max(0, g.level - 1));
        glUniform4f(group, view.level ? 0.f : layer * float(view.separation), layer, g.id / 255.f, 0);
        auto c = tintFor(view, g.id);
        glUniform4f(tint, c[0], c[1], c[2], c[3]);
        glDrawArrays(GL_TRIANGLES, g.first, g.count);
    }
}

void Scene::render(const SceneView& view, bool fast) {
    if (!ready() || view.width <= 0 || view.height <= 0) throw runtime_error("Invalid map viewport");
    if (context) {
        try {
            renderHardware(view, fast);
            return;
        } catch (const runtime_error& e) {
            // 某些旧驱动只有到分配大窗口帧缓冲时才会失败，保持相机和选中状态。
            OutputDebugStringA(("BJUT-Trace: drawing on CPU. "s + e.what() + "\n").c_str());
            open(handle, true);
        }
    }
    renderSoftware(view);
}

void Scene::renderHardware(const SceneView& view, bool fast) {
    ratio = fast || int64_t(view.width) * view.height > 3300000 ? 1 : 2;
    if (!fast) main.resize(view.width * ratio, view.height * ratio);
    resolved.resize(view.width, view.height);
    // 交互帧直接按屏幕行序绘制到读回缓冲，省去中间一次整屏翻转。
    auto& target = fast ? resolved : main;
    glBindFramebuffer(Frame, target.frame);
    glViewport(0, 0, target.w, target.h);
    glClearColor(.908f, .94f, .946f, 0.f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    draw(view, false, fast);
    if (!fast) {
        glBindFramebuffer(WriteFrame, resolved.frame);
        glBlitFramebuffer(0, 0, main.w, main.h, 0, resolved.h, resolved.w, 0, GL_COLOR_BUFFER_BIT, GL_LINEAR);
        glBindFramebuffer(ReadFrame, resolved.frame);
    }
    image.resize(size_t(resolved.w) * resolved.h);
    glReadPixels(0, 0, resolved.w, resolved.h, BGRA, GL_UNSIGNED_BYTE, image.data());
    glBindFramebuffer(Frame, 0);
    auto error = glGetError();
    if (error != GL_NO_ERROR) throw runtime_error("OpenGL draw error " + to_string(error));
}

int Scene::hoverId(int x, int y) const {
    if (x < 0 || y < 0 || x >= resolved.w || y >= resolved.h || image.empty()) return 0;
    return int(image[size_t(y) * resolved.w + x] >> 24);
}
int Scene::pick(int x, int y) const {
    if (ratio == 1) return hoverId(x, y);
    if (!main.frame || x < 0 || y < 0 || x >= resolved.w || y >= resolved.h) return 0;
    BYTE rgba[4] = {};
    glBindFramebuffer(ReadFrame, main.frame);
    glReadPixels(x * ratio, main.h - 1 - y * ratio, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    glBindFramebuffer(ReadFrame, 0);
    return rgba[3];
}
} // namespace trace
