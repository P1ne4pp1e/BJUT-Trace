#pragma once
#include <afxwin.h>
#include <afxcmn.h>
#include <algorithm>
#include <array>
#include <gdiplus.h>
#include <string>
#include <vector>
#include "Map.h"

namespace trace {
using Ink = unsigned int;
constexpr Ink Pine = 0xFF084F50, Teal = 0xFF07837B, Deep = 0xFF132F34;
constexpr Ink Body = 0xFF425F63, Muted = 0xFF637F82, Border = 0xFFDEEAEB;
constexpr Ink Paper = 0xFFFFFFFF, Mist = 0xFFF2F7F7, Mint = 0xFFDCF4EF;
constexpr Ink Orange = 0xFFC55D24, Peach = 0xFFFFEDE1, Blue = 0xFF375ECA;
constexpr Ink BlueIce = 0xFFEBF1FF, Fog = 0xFFE8F0F1;

struct Box {
    double x, y, w, h;
    Point center() const { return {x + w * .5, y + h * .5}; }
    bool has(Point p) const { return x <= p.x && p.x < x + w && y <= p.y && p.y < y + h; }
    bool overlaps(Box a) const { return x < a.x + a.w && y < a.y + a.h && x + w > a.x && y + h > a.y; }
    Box pad(double size) const { return {x - size, y - size, w + 2 * size, h + 2 * size}; }
};

enum class Icon {
    Search,
    Pin,
    Plus,
    Minus,
    Cross,
    Arrow,
    Back,
    Route,
    Map,
    Bars,
    Layers,
    Fit,
    Play,
    Pause,
    Undo,
    Down,
    Home,
    Eye,
    Tag,
    Clock,
    Building,
    Found,
    Lost,
    Book,
    Account,
    Filter,
    Star,
    Message,
    Check
};

class Draw {
public:
    explicit Draw(Gdiplus::Graphics& graphics);
    Gdiplus::Graphics& g;
    void rect(Box box, Ink color, double radius = 0, Ink edge = 0, double stroke = 1);
    void disk(Point p, double radius, Ink color, Ink border = 0, double stroke = 1);
    void path(const std::vector<Point>& points, Ink color, double width = 1.6, bool dashed = false);
    void fill(const std::vector<Point>& points, Ink color);
    void text(const std::wstring& text, Box box, double size, Ink color = Deep, bool bold = false,
              int align = 0);
    double measure(const std::wstring& text, double size, bool bold = false);
    void icon(Icon type, Point center, Ink color, double size = 19);
    void shadow(Box box, double radius);
    void logo(Point center);

private:
    Gdiplus::FontFamily family;
};
} // namespace trace
