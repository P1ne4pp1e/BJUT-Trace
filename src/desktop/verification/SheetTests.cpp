#include "Frame.h"
#include "Sheet.h"

using namespace std;
namespace trace {
bool Frame::verifySheets() {
    auto sample = decodeImage(exampleImage(), 960);
    if (sample.width != 960 || sample.height != 640) return false;
    Sheet form(this, L"表单检查", 480, 380);
    form.edit(301, {30, 100, 420, 38}, L"旧内容", L"", 32);
    form.combo(302, {30, 148, 420, 38}, {L"甲", L"乙"}, 0);
    form.check(303, {30, 204, 420, 30}, L"选择", false);
    form.footer(L"提交");
    int changes = 0;
    form.changed = [&](int id) {
        if (id == 302) ++changes;
    };
    form.accept = [&] {
        require(form.value(301) == L"新内容", L"需要修改");
        require(form.choice(302) == 1 && form.ticked(303), L"未选择");
    };
    form.probe = [&](Sheet& d) {
        d.press(IDOK);
        require(d.error == L"需要修改" && d.value(301) == L"旧内容", L"表单没有保留输入");
        d.set(301, L"新内容");
        d.choose(302, 1);
        d.press(303);
        d.press(IDOK);
    };
    if (form.show() != IDOK || changes != 1) return false;
    Sheet cancelled(this, L"取消", 400, 220);
    cancelled.footer(L"确定");
    cancelled.accept = []() { throw logic_error("cancel must not submit"); };
    cancelled.probe = [](Sheet& d) { d.press(IDCANCEL); };
    return cancelled.show() == IDCANCEL;
}
} // namespace trace
