#pragma once
#include "Draw.h"
#include "Surface.h"
#include "Scene.h"
#include "service/Workspace.h"
#include "domain/Matching.h"
#include "domain/Photo.h"
#include "domain/Report.h"
#include <functional>
#include <future>
#include <chrono>
#include <memory>

namespace trace {
class Sheet;
enum class Hub {
    Campus = -1,
    Posts,
    Favorites,
    Matches,
    Claims,
    Inbox,
    Statistics,
    Reports,
    AllPosts,
    Accounts
};
enum class Mode { Browse, Route, Heat };
enum class Action {
    None,
    Browse,
    Route,
    Heat,
    Add,
    ClearSearch,
    Result,
    ShowZone,
    Record,
    PostStatus,
    Account,
    Logout,
    Profile,
    Connect,
    Practice,
    SwitchUser,
    Leave,
    PublishForm,
    Filters,
    Edit,
    Favorite,
    Info,
    Apply,
    Report,
    Photo,
    Hub,
    OpenPost,
    Source,
    Suggest,
    Follow,
    Score,
    ViewRoute,
    ClaimFilter,
    OpenClaim,
    SendChat,
    Conversation,
    Decide,
    ReadAll,
    SeeNotice,
    Moderate,
    Visibility,
    Suspend,
    Export,
    Ranking,
    Refresh,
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
    bool createWindow(bool testing, bool software, bool demonstration);
    void verifyStartup(const std::filesystem::path& folder);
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
    bool forceSoftware = false;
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
    std::unique_ptr<ScratchFile> scratch;
    std::unique_ptr<Workspace> workspace;
    Snapshot data;
    std::vector<Record>& records = data.records;
    std::future<Snapshot> pending;
    uint64_t generation = 0, requested = 0;
    bool modal = false, closing = false;
    Filter extra;
    PhotoPixels preview;
    int previewId = 0, unread = 0;
    std::filesystem::path reviewDirectory, nextFile;
    std::filesystem::path chooseFile(CWnd* owner, bool saving, bool summaryOnly = false);
    std::function<void(Sheet&)> script;
    Hub hub = Hub::Campus, previousHub = Hub::Campus;
    int hubPage = 0, hubPages = 1, sourceId = 0, linkedId = 0, claimId = 0, claimFilter = 0;
    std::vector<Match> suggestions;
    std::vector<int> rows;
    int savedPage = 0, claimsPerPage = 1;
    Statistics stats;
    bool filtersSet() const;
    void initWorkspace(bool testing, bool demonstration);
    void install(Snapshot view, bool reset = false);
    void clearContext();
    int send(const Command& cmd);
    void synchronize(bool refresh);
    void offline(const std::exception& e);
    int indexOf(int id) const;
    const Record* lookup(int id) const;
    const Claim* claim(int id) const;
    int form(Sheet& sheet);
    bool confirm(const std::wstring& heading, const std::wstring& note, const std::wstring& action,
                 bool danger = true);
    bool authorize();
    void accountDialog();
    void profileDialog();
    void connectionDialog();
    void enterPractice();
    void switchUser(int user);
    void leaveWorkspace();
    void signOut();
    void filterDialog();
    void editPost(Record draft);
    void changePost(PostAction op);
    static std::wstring summary(const Record& r);
    void photoDetails();
    void showText(const std::wstring& title, const std::wstring& text);
    void refreshPhoto();
    void showScore(int id);
    void startApplication(int id, int linked);
    void reportPost(int id);
    void openPost(int id, int source = 0);
    void openHub(Hub target, int arg = 0);
    void resetHub();
    void updateHub();
    void renderHub(Draw& d);
    void hubCommand(Action what, int arg);
    void hubList(Draw& d, Box box);
    void hubMatches(Draw& d, Box box);
    void hubClaims(Draw& d, Box box);
    void hubStats(Draw& d, Box box);
    void hubPageBar(Draw& d, Box box, int count, int perPage);
    void hubEmpty(Draw& d, Box box, const std::wstring& title, const std::wstring& subtitle);
    void sendChat();
    void openNotice(int id);
    void moderate(int ticket, int post);
    void exportStats(bool summaryOnly);
    void dispatch(Action what, int arg);
    void measurePlayback(const std::wstring& folder, HDC output);
    void verifyBusiness(const std::wstring& folder);
    void verifyWorkspace(std::ostream& log);
    std::vector<int> shown, totals, signs, zoneTotals;
    std::array<int, 5> floorTotals{};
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
    void displayRecord(int index, Hub origin = Hub::Campus, int source = 0);
    void refreshPath();
    void demoPath();
    void addStop(int p);
    void placeRecord(Location loc);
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

    // 仅基准测试拆分记录各段耗时，普通交互不采样。
    using Tick = std::chrono::steady_clock::time_point;
    std::array<Tick, 5> stamp{};
    bool measuring = false;
    void markTime(int pos) {
        if (measuring) stamp[pos] = std::chrono::steady_clock::now();
    }
    struct Tile {
        std::unique_ptr<Gdiplus::Bitmap> image;
        std::vector<Hit> controls;
        int key = -1, w = 0, h = 0;
    };
    struct Pin {
        Tile tile;
        double normalWidth = 0, activeWidth = 0;
    };
    std::vector<Pin> pinCache;
    std::array<Tile, 3> toolCache;
    int tileRenders = 0;
    bool reuseTiles = false;
    void drawTile(Draw& out, Tile& tile, int state, Box region, const std::function<void(Draw&)>& render);
    Surface surface;
    bool wheelMotion = false;
    int pixelStep = 1;
    std::vector<Hit> panelHits;
    bool panelDirty = true, contentDirty = true;
    int sceneFrames = 0, panelFrames = 0;
    Gdiplus::Bitmap& paint();
    void redrawMap(bool updateScene);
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
