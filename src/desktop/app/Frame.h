#pragma once
#include "Draw.h"
#include "Scene.h"
#include <memory>

namespace trace {
enum class Mode { Browse, Route, Heat };
enum class Action {
    None,
    Browse,
    Route,
    Heat,
    Add,
    ClearSearch,
    Result,
    Record,
    RemoveRecord,
    Place,
    Floor,
    Zone,
    Home,
    View2,
    View3,
    Compass,
    ZoomIn,
    ZoomOut,
    Labels,
    FilterKind,
    FilterTime,
    RemoveStop,
    ClearStops,
    DemoStops,
    Radius,
    Play,
    Seek,
    Prev,
    Next,
    Library,
    Back,
    Locate,
    AddStop,
    PinCancel,
    DetailBack,
    Unselect,
    AreaList,
    Hint
};
struct Hit {
    Action action = Action::None;
    int arg = 0;
    Box box{};
};

class Frame final : public CFrameWnd {
public:
    bool createWindow();
    bool verify(const std::wstring& folder);
    void benchmark(const std::wstring& folder);

protected:
    BOOL PreTranslateMessage(MSG* msg) override;
    afx_msg int OnCreate(LPCREATESTRUCT create);
    afx_msg void OnDestroy();
    afx_msg void OnSize(UINT type, int cx, int cy);
    afx_msg void OnGetMinMaxInfo(MINMAXINFO* info);
    afx_msg void OnPaint();
    afx_msg BOOL OnEraseBkgnd(CDC*) { return TRUE; }
    afx_msg void OnLButtonDown(UINT, CPoint p);
    afx_msg void OnLButtonUp(UINT, CPoint p);
    afx_msg void OnRButtonDown(UINT, CPoint p);
    afx_msg void OnRButtonUp(UINT, CPoint p);
    afx_msg void OnMouseMove(UINT, CPoint p);
    afx_msg BOOL OnMouseWheel(UINT, short delta, CPoint screen);
    afx_msg void OnCaptureChanged(CWnd* wnd);
    afx_msg void OnTimer(UINT_PTR id);
    afx_msg void OnText();
    afx_msg HBRUSH OnCtlColor(CDC* dc, CWnd* wnd, UINT type);
    DECLARE_MESSAGE_MAP()

private:
    Scene scene;
    CWnd renderHost;
    CEdit searchBox;
    CFont editFont;
    CBrush whiteBrush;
    double width = 1440, height = 900, unit = 1, panel = 335;
    int deviceW = 1440, deviceH = 900;
    static constexpr double top = 70;
    double mapW() const { return width - panel; }
    double mapH() const { return height - top; }
    Point center() const { return {mapW() * .5, top + mapH() * .5}; }
    Point project(Point p, double z) const { return center() + camera.screen(p, z); }
    Point logical(CPoint p) const { return {p.x / unit, p.y / unit}; }
    bool inView(Point p) const { return Box{0, top, mapW(), mapH()}.has(p); }

    Network network;
    std::vector<Record> records = sampleRecords();
    size_t originalCount = records.size();
    std::vector<int> shown, totals;
    std::vector<Result> matches;
    std::vector<Hit> hits;
    Mode mode = Mode::Browse;
    Location selected;
    Camera camera, savedOutside;
    bool dirty = true, flat = false, oldFlat = false, indoor = false, showLabels = true;
    bool adding = false, help = false, areaList = false, snapshot = false;
    bool savedCampus = false;
    int kind = 0, period = 0, detail = -1, page = 0, pages = 1;
    std::wstring query, message;
    std::vector<int> stops;
    std::vector<std::vector<Point>> legs;
    int radius = 1;
    int routeRadius() const { return std::array<int, 3>{0, 65, 125}[radius]; }
    bool demo = false, initializedRoute = false, playing = false;
    double play = 0;
    ULONGLONG playTime = 0;
    bool dragging = false, moved = false, rightDrag = false;
    Point mouse{-1, -1}, anchor;
    Camera atDown;
    Hit press;
    int hover = 0;

    void layout(int w, int h, double zoom);
    void resetView();
    void zoom(double amount, Point fixed);
    void filter();
    void changeMode(Mode which);
    void pickLocation(Location v, bool focus);
    void pickFloor(int floor);
    void openLibrary(int floor = 0, int zone = -1);
    void backToMap();
    void locate(int index);
    void displayRecord(int index);
    void refreshPath();
    void demoPath();
    void addStop(int p);
    void placeRecord(Location loc);
    void insertRecord(const Record& record);
    bool verifyMarker();
    bool verifySheets();
    void clearSearch();
    void notice(const std::wstring& text);
    void redraw(bool updateScene = true);
    void action(Action which, int arg = 0);
    void clickedMap(Point p);
    int objectAt(Point p) const;
    Hit hitAt(Point p) const;
    void startDrag(CPoint p, bool right);
    void endDrag(CPoint p, bool right);

    void paint(Gdiplus::Bitmap& buffer);
    void present(HDC dc);
    void header(Draw& d);
    void sidebar(Draw& d);
    void mapTools(Draw& d);
    void labels(Draw& d);
    void indoorLabels(Draw& d);
    void drawPath(Draw& d);
    void routePanel(Draw& d, double& y);
    void listPanel(Draw& d, double y, double end);
    void detailPanel(Draw& d, double y);
    void hot(Box b, Action a, int arg = 0);
    void button(Draw& d, Box b, Action a, int arg, const std::wstring& title, Ink bg = Mist, Ink fg = Deep,
                double font = 14, bool bold = false, Icon icon = Icon::Home);
    void segments(Draw& d, Box b, Action a, int current, const std::vector<std::wstring>& titles);
    void legend(Draw& d);
};
} // namespace trace
