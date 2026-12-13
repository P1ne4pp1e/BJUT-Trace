#include "Frame.h"
#include "Sheet.h"
#include <afxdlgs.h>

using namespace std;
namespace trace {
namespace {
constexpr int Kind = 301, Time = 302, Title = 303, LocationList = 304, Floor = 305, ZoneList = 306, Date = 307,
              Category = 308, Color = 309, Brand = 310, Description = 311, Question = 312, Route = 313,
              SelectFile = 314, RemoveFile = 315, Clear = 316;
constexpr array<int, 7> floors{-2, -1, 1, 2, 3, 4, 5};
int findOption(const vector<wstring>& list, const wstring& key) {
    auto it = ranges::find(list, key);
    return it == list.end() ? 0 : int(it - list.begin());
}
} // namespace
wstring Frame::summary(const Record& r) {
    wstring text =
        positionText(r) + L"    " + dateTime(r.at()) + L"\r\n发布者    " + r.author + L"   ·   " + r.category;
    if (!r.color.empty()) text += L"   ·   " + r.color;
    if (!r.brand.empty()) text += L"   ·   " + r.brand;
    text += L"\r\n\r\n" + (r.description.empty() ? L"没有填写更多说明" : r.description);
    if (!r.question.empty()) text += L"\r\n\r\n核验问题\r\n" + r.question;
    if (!r.route.empty()) {
        text += L"\r\n\r\n我的路线（仅自己可见）\r\n";
        for (size_t i = 0; i < r.route.size(); ++i)
            text += (i ? L" → " : L"") + places[r.route[i]].name;
    }
    return text;
}
void Frame::placeRecord(Location location) {
    if (!authorize()) return;
    Record draft;
    static_cast<Location&>(draft) = location;
    draft.kind = mode == Mode::Route ? 2 : 1;
    draft.day = nowMinutes() / 1440;
    draft.minutes = nowMinutes() % 1440;
    editPost(draft);
}
void Frame::editPost(Record draft) {
    const bool editing = draft.id != 0;
    const auto route = editing && !draft.route.empty() ? draft.route : stops;
    Sheet box(this, editing ? L"编辑线索" : L"发布线索", 818, 680,
              L"请填写物品和发生地点。公开描述中不要写姓名、证件号和联系方式。");
    auto label = [&](double x, double y, double width, const wstring& name) {
        box.label({x, y, width, 23}, name, 13.5, Deep, true);
    };
    vector<wstring> locations, floorLabels;
    for (auto& p : places)
        locations.push_back(p.name);
    for (int f : floors)
        floorLabels.push_back(levelName(f));
    vector<int> areaCodes;
    label(30, 90, 145, L"线索类型");
    label(198, 90, 355, L"物品名称");
    label(574, 90, 214, L"分类");
    box.combo(Kind, {30, 118, 154, 38}, {L"招领 · 我捡到", L"寻物 · 我丢失"}, draft.kind - 1);
    box.edit(Title, {198, 118, 362, 38}, draft.item, L"如 白色蓝牙耳机", 32);
    box.combo(Category, {574, 118, 214, 38}, categories(), findOption(categories(), draft.category));
    label(30, 166, 330, L"发生地点");
    label(372, 166, 151, L"楼层");
    label(535, 166, 253, L"馆内分区");
    box.combo(LocationList, {30, 194, 328, 38}, locations, draft.place);
    box.combo(Floor, {372, 194, 149, 38}, {}, 0);
    box.combo(ZoneList, {535, 194, 253, 38}, {}, 0);
    label(30, 242, 152, L"发生日期");
    label(205, 242, 116, L"北京时间");
    label(331, 242, 152, L"颜色");
    label(511, 242, 277, L"品牌或型号");
    box.edit(Date, {30, 270, 161, 38}, dateText(draft.day), L"YYYY-MM-DD", 10);
    box.edit(Time, {205, 270, 112, 38}, clockText(draft.minutes), L"HH:mm", 5);
    box.edit(Color, {331, 270, 166, 38}, draft.color, L"选填", 16);
    box.edit(Brand, {511, 270, 277, 38}, draft.brand, L"选填", 32);
    label(30, 320, 450, L"公开描述   ·   最多 400 字");
    box.edit(Description, {30, 348, 467, 86}, draft.description, L"", 400, false, true);
    label(30, 446, 465, L"核验问题   ·   留一个只有失主知道的细节");
    box.edit(Question, {30, 474, 467, 38}, draft.question, L"如 钥匙扣上有什么图案？", 96);
    box.check(Route, {30, 523, 452, 28}, L"附上经过的路线，仅用于本人匹配",
              !draft.route.empty() || (!editing && mode == Mode::Route && !demo && route.size() >= 2));
    wstring routeTip = route.size() < 2
                           ? L"先在「沿途寻物」选择 2–6 站，发布寻物时可附上路线。"
                           : ((demo && draft.route.empty()) ? L"示例路线  ·  " : L"") +
                                 places[route.front()].name + L"  →  " + places[route.back()].name +
                                 L"  ·  共 " + to_wstring(route.size()) + L" 站";
    box.label({30, 551, 495, 22}, routeTip, 12.2, Muted);
    label(511, 320, 277, L"物品照片   ·   可选");
    box.button(SelectFile, {511, 503, 155, 35}, L"选择照片", Mint, Pine);
    box.button(RemoveFile, {676, 503, 112, 35}, L"移除");
    box.label({511, 548, 277, 24}, L"JPG、PNG 或 BMP，最大 12 MB", 12.3, Muted);
    box.footer(editing ? L"保存修改" : L"发布线索");
    PhotoPixels image;
    if (editing && draft.hasPhoto && previewId == draft.id) image = preview;
    Bytes input;
    bool remove = false;
    box.custom = [&](Draw& d) {
        Box area{511, 348, 277, 143};
        d.rect(area, Mist, 10);
        if (image.pixels.empty()) {
            d.icon(Icon::Tag, {area.center().x, area.center().y - 14}, Muted, 28);
            d.text(draft.hasPhoto && !remove ? L"保留原图" : L"不要拍入证件号码等隐私",
                   {area.x, area.y + 80, area.w, 26}, 13, Muted, false, 1);
        } else
            drawPhoto(d, area, image);
    };
    auto adjustAreas = [&] {
        areaCodes = {-1};
        vector<wstring> labels{L"不指定区域"};
        int selectedArea = 0;
        if (box.choice(LocationList) == placeIndex("library")) {
            int f = floors.at(box.choice(Floor));
            for (int i = 0; i < int(zones.size()); ++i)
                if (zones[i].level == f) {
                    if (draft.zone == i) selectedArea = int(labels.size());
                    labels.push_back(zones[i].name);
                    areaCodes.push_back(i);
                }
        }
        box.replace(ZoneList, labels, selectedArea);
        box.enable(ZoneList, labels.size() > 1);
    };
    auto adjustLocation = [&] {
        bool lib = box.choice(LocationList) == placeIndex("library");
        box.enable(Floor, lib);
        if (lib) {
            auto it = ranges::find(floors, draft.level);
            box.replace(Floor, floorLabels, it == floors.end() ? 0 : int(it - floors.begin()));
        } else
            box.replace(Floor, {L"仅关联地点"}, 0);
        adjustAreas();
    };
    auto adjustKind = [&] {
        bool pathPossible = box.choice(Kind) == 1 && route.size() >= 2;
        box.enable(Route, pathPossible);
        if (!pathPossible) box.tick(Route, false);
    };
    box.init = [&] {
        box.enable(Kind, !editing);
        adjustLocation();
        adjustKind();
        box.enable(RemoveFile, draft.hasPhoto);
    };
    box.changed = [&](int id) {
        if (id == LocationList) adjustLocation();
        if (id == Floor) adjustAreas();
        if (id == Kind) adjustKind();
        if (id == SelectFile) {
            CFileDialog picker(TRUE, nullptr, nullptr, OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR,
                               L"照片 (*.jpg;*.jpeg;*.png;*.bmp)|*.jpg;*.jpeg;*.png;*.bmp||", &box);
            if (picker.DoModal() != IDOK) return;
            filesystem::path file(picker.GetPathName().GetString());
            auto result = runJob(&box, [&] {
                auto bytes = loadImageFile(file);
                auto thumbnail = decodeImage(bytes, 540);
                return make_pair(std::move(bytes), std::move(thumbnail));
            });
            input = std::move(result.first);
            image = std::move(result.second);
            box.enable(RemoveFile, true);
            remove = false;
        } else if (id == RemoveFile) {
            input.clear();
            image = {};
            box.enable(RemoveFile, false);
            remove = true;
        }
    };
    int saved = 0;
    box.accept = [&] {
        draft.kind = box.choice(Kind) + 1;
        draft.item = box.value(Title);
        draft.category = categories().at(box.choice(Category));
        draft.place = box.choice(LocationList);
        if (draft.place == placeIndex("library")) {
            draft.level = floors.at(box.choice(Floor));
            draft.zone = areaCodes.at(box.choice(ZoneList));
        } else {
            draft.level = 0;
            draft.zone = -1;
        }
        draft.day = parseDay(trim(box.value(Date)));
        draft.minutes = readTime(trim(box.value(Time)));
        require(draft.day >= 0 && draft.minutes >= 0, L"请按 YYYY-MM-DD 和 HH:mm 填写有效的日期与时间");
        draft.description = box.value(Description);
        draft.question = box.value(Question);
        draft.color = box.value(Color);
        draft.brand = box.value(Brand);
        draft.route = box.ticked(Route) ? route : vector<int>{};
        saved = send(SavePost{draft, input, remove});
    };
    if (form(box) != IDOK) return;
    resetHub();
    kind = period = 0;
    extra = {};
    adding = false;
    if (auto p = lookup(saved)) {
        pickLocation(*p, true);
        displayRecord(indexOf(saved));
    }
    notice(editing ? L"修改已保存" : L"已发布 · 可查看智能匹配");
}

void Frame::changePost(PostAction op) {
    if (detail < 0) return;
    auto r = records.at(detail);
    bool end = op == PostAction::Finish, restore = op == PostAction::Reopen;
    auto title = end ? L"确认已找回" : restore ? L"重新发布线索" : L"撤下线索";
    if (!confirm(title,
                 end       ? L"将结束待处理的申请。标记找回后，该线索不能重新打开。"
                 : restore ? L"线索将重新出现在公开地图和搜索中。"
                           : L"待处理申请将取消。之后可在「我的发布」重新发布。",
                 end       ? L"已找回"
                 : restore ? L"重新发布"
                           : L"撤下",
                 !restore))
        return;
    send(ChangePost{r.id, r.version, op});
    detail = -1;
    filter();
    if (previousHub != Hub::Campus) openHub(previousHub);
    notice(end ? L"已标记找回" : restore ? L"线索已重新公开" : L"已撤下，可从「我的发布」重新发布");
}
void Frame::photoDetails() {
    if (detail < 0) return;
    auto& r = records[detail];
    bool photo = !preview.pixels.empty() && previewId == r.id;
    double w = photo ? 844. : 600.;
    Sheet box(this, r.item, w, 576,
              (r.kind == 1 ? L"招领  ·  " : L"寻物  ·  ") + stateName(r.state) + L"   #" + to_wstring(r.id));
    double x = photo ? 426. : 30.;
    if (photo)
        box.custom = [&](Draw& d) {
            d.rect({30, 98, 376, 378}, Mist, 10);
            drawPhoto(d, {30, 98, 376, 378}, preview);
        };
    box.edit(410, {x, 98, w - x - 30, 378}, summary(r), L"", 3000, false, true, true);
    box.button(IDOK, {w - 142, 510, 112, 39}, L"关闭", Pine, Paper);
    form(box);
}

void Frame::filterDialog() {
    Sheet box(this, L"筛选线索", 512, 456, L"按发生日期和物品信息筛选，地图与列表会同时更新。");
    vector<wstring> labels{L"全部分类"};
    labels.insert(labels.end(), categories().begin(), categories().end());
    box.label({30, 91, 452, 22}, L"物品关键词");
    box.edit(Title, {30, 118, 452, 38}, extra.item, L"名称、颜色、品牌或描述", 48);
    box.label({30, 169, 452, 22}, L"物品分类");
    box.combo(Category, {30, 196, 452, 38}, labels, findOption(labels, extra.category));
    box.label({30, 250, 452, 22}, L"日期范围   ·   可留空");
    box.edit(307, {30, 277, 207, 38}, extra.fromDay ? dateText(extra.fromDay) : L"", L"起始 YYYY-MM-DD", 10);
    box.label({249, 277, 20, 38}, L"至");
    box.edit(328, {275, 277, 207, 38}, extra.toDay < 999999 ? dateText(extra.toDay) : L"", L"截止 YYYY-MM-DD",
             10);
    box.button(Clear, {30, 391, 100, 39}, L"清空筛选");
    box.footer(L"应用");
    box.changed = [&](int id) {
        if (id == Clear) {
            extra = {};
            period = kind = 0;
            box.finish(IDOK);
        }
    };
    box.accept = [&] {
        auto from = trim(box.value(307)), to = trim(box.value(328));
        Filter f;
        if (!from.empty()) f.fromDay = parseDay(from);
        if (!to.empty()) f.toDay = parseDay(to);
        require(f.fromDay >= 0 && f.toDay >= 0 && f.fromDay <= f.toDay,
                L"日期格式应为 YYYY-MM-DD，起始不能晚于截止");
        f.item = trim(box.value(Title));
        if (box.choice(Category) > 0) f.category = labels.at(box.choice(Category));
        extra = std::move(f);
    };
    if (form(box) == IDOK) filter();
}
} // namespace trace
