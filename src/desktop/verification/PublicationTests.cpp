#include "Frame.h"
#include "Sheet.h"
using namespace std;
namespace trace {
bool Frame::verifyMarker() {
    auto before = records.size();
    const int opened = nowMinutes();
    script = [opened](Sheet& d) {
        int stamp = parseDay(d.value(307)) * 1440 + readTime(d.value(302));
        require(stamp >= opened && stamp <= nowMinutes(), L"表单预填日期和时间不一致");
        d.press(IDCANCEL);
    };
    action(Action::Place, placeIndex("t1"));
    if (records.size() != before || !adding) return false;
    script = [&](Sheet& d) {
        d.choose(301, 1);
        d.choose(304, placeIndex("library"));
        d.choose(305, 3);
        auto position = int(d.SendDlgItemMessage(306, CB_FINDSTRINGEXACT, WPARAM(-1), LPARAM(L"中文社科四区")));
        require(position >= 1, L"楼层未更新可选分区");
        d.choose(306, position);
        d.set(302, L"09:45");
        d.set(303, L"  测试物品  ");
        d.set(307, dateText(today() - 1));
        d.set(309, L"白色");
        d.set(311, L"下课时忘在窗边。");
        d.capture((reviewDirectory / L"publication.png").wstring());
        d.press(IDOK);
    };
    action(Action::Place, placeIndex("t1"));
    if (detail < 0 || records.size() != before + 1) return false;
    auto r = records.at(detail);
    return r.kind == 2 && r.item == L"测试物品" && r.minutes == 585 && r.level == 2 &&
           r.place == placeIndex("library") && r.zone == zoneIndex("social4") && selected.zone == r.zone &&
           r.color == L"白色" && shown.size() == 2;
}
} // namespace trace
