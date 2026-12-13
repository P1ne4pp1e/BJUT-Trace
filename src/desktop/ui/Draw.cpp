#include "Draw.h"

using namespace std;
namespace trace {
namespace gd = Gdiplus;

static gd::PointF vec(Point p) {
    return {float(p.x), float(p.y)};
}
static gd::RectF area(Box b) {
    return {float(b.x), float(b.y), float(b.w), float(b.h)};
}

Draw::Draw(gd::Graphics& graphics) : g(graphics), family(L"Microsoft YaHei UI") {
    g.SetSmoothingMode(gd::SmoothingModeAntiAlias);
    g.SetTextRenderingHint(gd::TextRenderingHintAntiAliasGridFit);
    g.SetPixelOffsetMode(gd::PixelOffsetModeHalf);
}

void Draw::rect(Box b, Ink color, double radius, Ink edge, double stroke) {
    if (b.w <= 0 || b.h <= 0) return;
    gd::GraphicsPath p;
    auto rc = area(b);
    float d = float(min({radius * 2., b.w, b.h}));
    if (d > .01f) {
        p.AddArc(rc.X, rc.Y, d, d, 180.f, 90.f);
        p.AddArc(rc.GetRight() - d, rc.Y, d, d, 270.f, 90.f);
        p.AddArc(rc.GetRight() - d, rc.GetBottom() - d, d, d, 0.f, 90.f);
        p.AddArc(rc.X, rc.GetBottom() - d, d, d, 90.f, 90.f);
        p.CloseFigure();
    } else
        p.AddRectangle(rc);
    if (color) {
        gd::SolidBrush brush{gd::Color(color)};
        g.FillPath(&brush, &p);
    }
    if (edge) {
        gd::Pen pen{gd::Color(edge), float(stroke)};
        g.DrawPath(&pen, &p);
    }
}

void Draw::disk(Point pt, double r, Ink color, Ink edge, double stroke) {
    auto rc = area({pt.x - r, pt.y - r, r * 2, r * 2});
    if (color) {
        gd::SolidBrush brush{gd::Color(color)};
        g.FillEllipse(&brush, rc);
    }
    if (edge) {
        gd::Pen pen{gd::Color(edge), float(stroke)};
        g.DrawEllipse(&pen, rc);
    }
}

void Draw::path(const vector<Point>& points, Ink color, double width, bool dashed) {
    if (points.size() < 2) return;
    vector<gd::PointF> list;
    for (auto p : points)
        list.push_back(vec(p));
    gd::Pen pen{gd::Color(color), float(width)};
    pen.SetLineJoin(gd::LineJoinRound);
    pen.SetLineCap(gd::LineCapRound, gd::LineCapRound, gd::DashCapRound);
    if (dashed) pen.SetDashStyle(gd::DashStyleDash);
    g.DrawLines(&pen, list.data(), int(list.size()));
}

void Draw::fill(const vector<Point>& points, Ink color) {
    vector<gd::PointF> list;
    for (auto p : points)
        list.push_back(vec(p));
    gd::SolidBrush brush{gd::Color(color)};
    g.FillPolygon(&brush, list.data(), int(list.size()));
}

void Draw::text(const wstring& value, Box box, double size, Ink ink, bool bold, int align) {
    if (value.empty() || box.w <= 0 || box.h <= 0) return;
    gd::Font font(&family, float(size), bold ? gd::FontStyleBold : gd::FontStyleRegular, gd::UnitPixel);
    gd::StringFormat fmt(gd::StringFormat::GenericTypographic());
    fmt.SetAlignment(align == 1   ? gd::StringAlignmentCenter
                     : align == 2 ? gd::StringAlignmentFar
                                  : gd::StringAlignmentNear);
    fmt.SetLineAlignment(gd::StringAlignmentCenter);
    fmt.SetFormatFlags(gd::StringFormatFlagsNoWrap);
    fmt.SetTrimming(gd::StringTrimmingEllipsisCharacter);
    gd::SolidBrush brush{gd::Color(ink)};
    g.DrawString(value.c_str(), int(value.size()), &font, area(box), &fmt, &brush);
}

double Draw::measure(const wstring& value, double size, bool bold) {
    gd::Font font(&family, float(size), bold ? gd::FontStyleBold : gd::FontStyleRegular, gd::UnitPixel);
    gd::RectF bounds;
    g.MeasureString(value.c_str(), int(value.size()), &font, gd::PointF(0.f, 0.f),
                    gd::StringFormat::GenericTypographic(), &bounds);
    return ceil(bounds.Width);
}

void Draw::shadow(Box b, double r) {
    b.y += 2.5;
    for (int i = 5; i >= 1; --i)
        rect(b.pad(i * .9), 0x06112F34, r + i);
}

void Draw::logo(Point p) {
    rect({p.x - 18, p.y - 18, 36, 36}, Pine, 10);
    disk({p.x - 1, p.y - 2.6}, 10.6, 0xFFF6FCF5);
    fill({{p.x - 10, p.y + 3}, {p.x + 8, p.y + 3}, {p.x - 1, p.y + 13.5}}, 0xFFF6FCF5);
    disk({p.x - 1, p.y - 2.6}, 5.1, Pine);
    disk({p.x + 8.7, p.y + 6}, 3.8, 0xFFFFBA61, Pine, 1.7);
}

void Draw::icon(Icon type, Point center, Ink ink, double size) {
    auto saved = g.Save();
    g.TranslateTransform(float(center.x - size * .5), float(center.y - size * .5));
    g.ScaleTransform(float(size / 24), float(size / 24));
    auto line = [&](initializer_list<Point> pts) { path(pts, ink, 2); };
    switch (type) {
    case Icon::Account:
        disk({12, 7}, 4, 0, ink, 2);
        line({{4, 21}, {4, 18}, {6, 15}, {9, 14}, {15, 14}, {18, 15}, {20, 18}, {20, 21}});
        break;
    case Icon::Filter: line({{3, 4}, {21, 4}, {14, 12}, {14, 18}, {10, 21}, {10, 12}, {3, 4}}); break;
    case Icon::Star:
        line({{12, 2},
              {15, 8},
              {22, 9},
              {17, 14},
              {18, 21},
              {12, 17.5},
              {6, 21},
              {7, 14},
              {2, 9},
              {9, 8},
              {12, 2}});
        break;
    case Icon::Message:
        line({{3, 4}, {21, 4}, {21, 17}, {11, 17}, {6, 21}, {6, 17}, {3, 17}, {3, 4}});
        line({{7, 9}, {17, 9}});
        line({{7, 12}, {13, 12}});
        break;
    case Icon::Search:
        disk({10, 10}, 6.7, 0, ink, 2.1);
        line({{15, 15}, {21, 21}});
        break;
    case Icon::Plus: line({{12, 4}, {12, 20}}); [[fallthrough]];
    case Icon::Minus: line({{4, 12}, {20, 12}}); break;
    case Icon::Cross:
        line({{5, 5}, {19, 19}});
        line({{5, 19}, {19, 5}});
        break;
    case Icon::Arrow: line({{9, 5}, {16, 12}, {9, 19}}); break;
    case Icon::Back:
        line({{10, 5}, {3, 12}, {10, 19}});
        line({{3, 12}, {21, 12}});
        break;
    case Icon::Down: line({{5, 9}, {12, 16}, {19, 9}}); break;
    case Icon::Route:
        disk({5, 18}, 2.7, 0, ink, 2);
        disk({19, 6}, 2.7, 0, ink, 2);
        line({{8, 18}, {17, 18}, {20, 16}, {20, 14}, {17, 12}, {7, 12}, {4, 10}, {4, 8}, {7, 6}, {16, 6}});
        break;
    case Icon::Map:
        line({{3, 6}, {9, 3}, {15, 6}, {21, 3}, {21, 18}, {15, 21}, {9, 18}, {3, 21}, {3, 6}});
        line({{9, 3}, {9, 18}});
        line({{15, 6}, {15, 21}});
        break;
    case Icon::Bars:
        rect({3, 12, 4, 9}, ink, 1.1);
        rect({10, 3, 4, 18}, ink, 1.1);
        rect({17, 8, 4, 13}, ink, 1.1);
        break;
    case Icon::Layers:
        line({{2, 7}, {12, 2}, {22, 7}, {12, 12}, {2, 7}});
        line({{2, 12}, {12, 17}, {22, 12}});
        line({{2, 17}, {12, 22}, {22, 17}});
        break;
    case Icon::Fit:
        for (int sx : {-1, 1})
            for (int sy : {-1, 1})
                line(
                    {{12 + 4. * sx, 12 + 9. * sy}, {12 + 9. * sx, 12 + 9. * sy}, {12 + 9. * sx, 12 + 4. * sy}});
        disk({12, 12}, 2.7, ink);
        break;
    case Icon::Play: fill({{6, 3}, {21, 12}, {6, 21}}, ink); break;
    case Icon::Pause:
        rect({5, 4, 5, 16}, ink, 1.2);
        rect({14, 4, 5, 16}, ink, 1.2);
        break;
    case Icon::Undo:
        line({{8, 4}, {3, 9}, {8, 14}});
        line({{3, 9}, {16, 9}, {20, 12}, {20, 16}, {17, 19}, {12, 19}});
        break;
    case Icon::Eye:
        line({{2, 12}, {6, 7}, {12, 5}, {18, 7}, {22, 12}, {18, 17}, {12, 19}, {6, 17}, {2, 12}});
        disk({12, 12}, 3, ink);
        break;
    case Icon::Tag:
    case Icon::Found:
        line({{3, 4}, {12, 4}, {21, 13}, {13, 21}, {3, 11}, {3, 4}});
        disk({8, 9}, 1.7, ink);
        break;
    case Icon::Clock:
        disk({12, 12}, 9, 0, ink, 2);
        line({{12, 6}, {12, 12}, {16, 15}});
        break;
    case Icon::Building:
        line({{3, 21}, {21, 21}});
        line({{5, 21}, {5, 4}, {15, 4}, {15, 21}});
        line({{15, 10}, {20, 10}, {20, 21}});
        for (int i = 0; i < 3; ++i)
            line({{8, 8 + 4. * i}, {11, 8 + 4. * i}});
        break;
    case Icon::Book:
        line({{2, 5},
              {8, 5},
              {12, 8},
              {16, 5},
              {22, 5},
              {22, 18},
              {16, 18},
              {12, 20},
              {8, 18},
              {2, 18},
              {2, 5}});
        line({{12, 8}, {12, 20}});
        break;
    case Icon::Check: line({{3, 12}, {9, 18}, {21, 6}}); break;
    default:
        disk({12, 9.5}, 6.4, 0, ink, 2);
        disk({12, 9.5}, 2.2, ink);
        line({{6.5, 13}, {12, 21}, {17.5, 13}});
        break;
    }
    g.Restore(saved);
}
} // namespace trace
