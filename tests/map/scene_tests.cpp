#include "Scene.h"
#include <iostream>
#include <fstream>
#include <chrono>
#include <array>

using namespace std;
using namespace trace;

void save(const char* filename, const SceneView& v, const Scene& scene) {
    BITMAPFILEHEADER file{};
    BITMAPINFOHEADER info{};
    file.bfType = 0x4d42;
    file.bfOffBits = sizeof(file) + sizeof(info);
    info.biSize = sizeof(info);
    info.biWidth = v.width;
    info.biHeight = -v.height;
    info.biPlanes = 1;
    info.biBitCount = 32;
    info.biSizeImage = DWORD(v.width * v.height * 4);
    file.bfSize = file.bfOffBits + info.biSizeImage;
    ofstream out(filename, ios::binary);
    out.write(reinterpret_cast<const char*>(&file), sizeof(file));
    out.write(reinterpret_cast<const char*>(&info), sizeof(info));
    out.write(reinterpret_cast<const char*>(scene.pixels().data()), info.biSizeImage);
}

int sceneTests(bool forceCpu) try {
    WNDCLASSW wc{};
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"TraceRenderCheck";
    RegisterClassW(&wc);
    auto h = CreateWindowW(wc.lpszClassName, L"", WS_POPUP, 0, 0, 1440, 960, nullptr, nullptr, wc.hInstance,
                           nullptr);
    Scene scene;
    scene.open(h, forceCpu);
    if (!scene.ready() || (forceCpu && !scene.software()))
        throw runtime_error("map unavailable in software mode");
    if (scene.software())
        cout << "CPU rasterization" << endl;
    else
        cout << glGetString(GL_RENDERER) << " / " << glGetString(GL_VERSION) << endl;
    SceneView v{};
    v.width = 1440;
    v.height = 864;
    v.camera = {{785, 747}, 3, -27, 47, .726};
    scene.render(v, false);
    save(forceCpu ? "software-campus.bmp" : "campus.bmp", v, scene);
    auto start = chrono::steady_clock::now();
    for (int i = 0; i < 20; ++i) {
        v.camera.yaw += 2;
        scene.render(v, true);
    }
    cout << chrono::duration<double, milli>(chrono::steady_clock::now() - start).count() / 20
         << " ms/frame (20 redraws, no UI)" << endl;
    v.camera = {{932, 714}, 0, 0, 90, .62};
    scene.render(v, false);
    for (string key : {"library", "field_n", "gym", "science", "t1", "moon", "art"}) {
        int index = placeIndex(key);
        auto p = v.camera.screen(places[index].center, 0);
        int id = scene.pick(int(p.x + 720), int(p.y + 432));
        if (id != index + 1) throw runtime_error("Pick failed " + key + " got " + to_string(id));
        cout << "PASS  " << key << endl;
    }
    v.camera = {{627, 778}, 0, 0, 90, 3.5};
    int lib = placeIndex("library") + 1;
    auto at = [&](Point p, double z) {
        Point projected = v.camera.screen(p, z);
        return scene.pick(int(projected.x + 720), int(projected.y + 432));
    };
    scene.render(v, false);
    if (at({589, 874}, 37.5) != lib || at({627, 778}, 36) != lib)
        throw runtime_error("opening in roof over recessed wall");
    // 两座教学楼的标注锚点在庭院内，拾取落在真实的屋面几何上。
    if (at({472, 766}, 0) != placeIndex("info") + 1 || at({817, 715}, 0) != placeIndex("t3") + 1)
        throw runtime_error("neighboring buildings must stay on the same map");
    cout << "PASS  full roof over entrance, adjacent landmarks selectable" << endl;
    for (bool moving : {false, true}) {
        scene.render(v, moving);
        if (scene.hoverId(720, 432) != lib || scene.pick(720, 432) != lib || scene.hoverId(-1, 3) != 0 ||
            scene.hoverId(v.width, 0) != 0 || scene.pick(0, v.height) != 0)
            throw runtime_error("cached hover and precision pick must agree on the roof");
    }
    cout << "PASS  cached mouse hover and click bounds" << endl;
    v.camera = {{932, 714}, 0, 0, 90, .62};
    scene.render(v, true);
    auto landmark = places[placeIndex("field_n")];
    auto position = v.camera.screen(landmark.center, 0);
    if (scene.hoverId(int(position.x + 720), int(position.y + 432)) != placeIndex("field_n") + 1)
        throw runtime_error("motion image flipped");
    cout << "PASS  motion buffer orientation" << endl;
    v.indoor = true;
    v.camera = {{50, 85}, 100, -33, 26, 2.85};
    scene.render(v, false);
    save(forceCpu ? "software-layers.bmp" : "layers.bmp", v, scene);
    for (int level : {1, 2, 3, 4}) {
        v.level = level;
        v.camera = {{50, 85}, 0, 0, 90, 4.5};
        scene.render(v, false);
        for (int i = 0; i < int(zones.size()); i++) {
            if (zones[i].level != level) continue;
            Point p = v.camera.screen(zones[i].anchor, 0);
            int id = scene.pick(int(p.x + 720), int(p.y + 432));
            if (id != i + 1)
                throw runtime_error("Indoor pick failed " + zones[i].key + " got " + to_string(id));
        }
        cout << "PASS  floor " << level << endl;
    }
    scene.close();
    if (scene.ready() || !scene.pixels().empty() || scene.pick(1, 1))
        throw runtime_error("scene still active after close");
    DestroyWindow(h);
    return 0;
} catch (const exception& e) {
    cerr << e.what() << endl;
    return 1;
}
