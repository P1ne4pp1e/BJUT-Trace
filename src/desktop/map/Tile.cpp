#include "Frame.h"

using namespace std;
namespace trace {
namespace gd = Gdiplus;

// 相机移动时标签的投影位置会改变，文字与色块本身不变。仅缓存小块透明标注，
// 命中框仍在逻辑坐标中计算，拖动结束后恢复精确的亚像素位置。
void Frame::drawTile(Draw& out, Tile& tile, int state, Box region, const function<void(Draw&)>& render) {
    if (!reuseTiles) {
        render(out);
        return;
    }
    const int w = int(ceil(region.w * unit)), h = int(ceil(region.h * unit));
    if (!tile.image || state != tile.key || tile.w != w || tile.h != h) {
        tile.key = state;
        tile.w = w;
        tile.h = h;
        tile.image = make_unique<gd::Bitmap>(w, h, PixelFormat32bppPARGB);
        if (tile.image->GetLastStatus() != gd::Ok) {
            tile.image.reset();
            render(out);
            return;
        }
        gd::Graphics graphics(tile.image.get());
        graphics.Clear(gd::Color(0u));
        graphics.ScaleTransform(float(unit), float(unit));
        graphics.TranslateTransform(-float(region.x), -float(region.y));
        Draw local(graphics);
        size_t start = hits.size();
        render(local);
        tile.controls.assign(hits.begin() + start, hits.end());
        ++tileRenders;
    } else
        hits.insert(hits.end(), tile.controls.begin(), tile.controls.end());
    auto saved = out.g.Save();
    out.g.ResetTransform();
    out.g.SetInterpolationMode(gd::InterpolationModeNearestNeighbor);
    out.g.DrawImage(tile.image.get(), int(round(region.x * unit)), int(round(region.y * unit)), w, h);
    out.g.Restore(saved);
}
} // namespace trace
