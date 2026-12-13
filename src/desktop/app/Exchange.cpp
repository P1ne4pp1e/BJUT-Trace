#include "Frame.h"
#include "Sheet.h"
#include <afxdlgs.h>
#include <fstream>

using namespace std;
namespace trace {
void Frame::startApplication(int id, int linked) {
    auto target = lookup(id);
    require(target && target->state == PostState::Open, L"这条线索已结束或暂停公开");
    vector<int> choices{0};
    vector<wstring> labels{L"仅提交本次申请"};
    int activeChoice = 0;
    for (auto& p : records)
        if (p.owner == data.me.id && p.kind != target->kind && p.state == PostState::Open) {
            if (p.id == linked) activeChoice = int(choices.size());
            choices.push_back(p.id);
            labels.push_back(p.item + L"  ·  " + dateTime(p.at()) + L"  #" + to_wstring(p.id));
        }
    auto prompt = target->question.empty()
                      ? L"请写出只有失主或拾取人知道的细节，如外观标记、内部物品或发现位置。"
                      : target->question;
    Sheet box(this, target->kind == 1 ? L"申请认领" : L"我捡到了", 576, 552,
              L"核验说明只对双方可见。不要提供密码、完整证件号或支付信息。");
    box.label({30, 87, 516, 27}, target->item, 16, Deep, true);
    box.edit(411, {30, 122, 516, 72}, prompt, L"", 150, false, true, true);
    box.label({30, 205, 516, 24}, L"核验说明    ·    4–300 字", 14, Deep, true);
    box.edit(410, {30, 235, 516, 102}, L"", L"", 300, false, true);
    box.label({30, 350, 516, 24}, L"关联我的线索    ·    双方确认交接后将一同结束", 13.5, Body, true);
    box.combo(412, {30, 381, 516, 38}, labels, activeChoice);
    box.footer(L"提交申请");
    int result = 0;
    box.accept = [&] { result = send(Apply{id, choices.at(box.choice(412)), box.value(410)}); };
    if (form(box) == IDOK) {
        openHub(Hub::Claims, result);
        notice(L"申请已发送，等待对方核验");
    }
}
void Frame::sendChat() {
    auto c = claim(claimId);
    if (!c) return;
    Sheet box(this, L"给" + (c->owner == data.me.id ? c->requester : c->publisher) + L"留言", 520, 344,
              L"可在这里核对细节或约定交接时间。建议选择校内公共场所。");
    box.edit(410, {30, 98, 460, 127}, L"", L"", 300, false, true);
    box.footer(L"发送");
    auto id = claimId;
    box.accept = [&] { send(Say{id, box.value(410)}); };
    if (form(box) == IDOK) {
        notice(L"已发送");
    }
}
void Frame::reportPost(int id) {
    Sheet box(this, L"举报线索", 520, 348, L"说明违规或需要核对的情况。处理结果会发到你的通知中。");
    box.label({30, 90, 460, 23}, L"举报原因    ·    3–200 字", 14, Deep, true);
    box.edit(410, {30, 120, 460, 111}, L"", L"", 200, false, true);
    box.footer(L"提交举报", true);
    box.accept = [&] { send(Report{id, box.value(410)}); };
    if (form(box) == IDOK) notice(L"举报已提交给管理员");
}
void Frame::openNotice(int id) {
    auto it = ranges::find(data.notices, id, &Notice::id);
    if (it == data.notices.end()) return;
    auto item = *it;
    if (item.claim && claim(item.claim)) {
        openHub(Hub::Claims, item.claim);
        return;
    }
    if (auto p = lookup(item.post)) {
        if (p->owner == data.me.id && p->state == PostState::Open &&
            item.text.find(L"相似线索") != wstring::npos)
            openHub(Hub::Matches, p->id);
        else
            openPost(p->id);
        return;
    }
    showText(L"通知", dateTime(item.at) + L"\r\n\r\n" + item.text);
}

void Frame::moderate(int ticket, int post) {
    require(data.me.admin, L"仅管理员可处理举报");
    auto p = lookup(post);
    require(p != nullptr, L"线索不存在");
    bool restore = p->state == PostState::Hidden;
    bool mayHide = p->state == PostState::Open || p->state == PostState::Handoff;
    auto it = ranges::find(data.reports, ticket, &Ticket::id);
    if (ticket && it == data.reports.end()) return;
    if (ticket && it->resolved) {
        showText(L"举报记录", p->item + L"\r\n" + it->reason + L"\r\n\r\n处理意见\r\n" + it->conclusion);
        return;
    }
    auto header = ticket ? L"处理举报" : restore ? L"恢复线索" : L"下架线索";
    Sheet box(this, header, 568, 494, p->item + L"    #" + to_wstring(post) + L"  ·  " + stateName(p->state));
    box.edit(411, {30, 91, 508, 81}, ticket ? it->reason : summary(*p), L"", 2000, false, true, true);
    if (ticket && mayHide)
        box.combo(412, {30, 187, 508, 38}, {L"保留线索", L"下架线索并取消相关申请"}, 0);
    else
        box.label({30, 187, 508, 35},
                  ticket    ? L"线索已结束或已下架，填写处理意见后结案。"
                  : restore ? L"恢复后，线索将重新公开。"
                            : L"下架会取消相关申请和交接。",
                  14, Orange, true);
    box.label({30, 235, 508, 23}, L"处理意见   ·   2–200 字", 14, Deep, true);
    box.edit(410, {30, 267, 508, 101}, L"", L"", 200, false, true);
    box.footer(L"提交处理", !restore);
    box.accept = [&] {
        if (ticket)
            send(Moderate{ticket, mayHide && box.choice(412) == 1, box.value(410)});
        else
            send(SetVisibility{post, !restore, box.value(410)});
    };
    if (form(box) == IDOK) notice(L"已保存处理结果");
}

void Frame::exportStats() {
    auto csv = exportCsv(records);
    auto name = L"Trace-" + dateText(today()) + L".csv";
    CFileDialog save(FALSE, L"csv", name.c_str(), OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST,
                     L"CSV 统计表 (*.csv)|*.csv||", this);
    if (save.DoModal() != IDOK) return;
    ofstream file(filesystem::path(save.GetPathName().GetString()), ios::binary);
    file.write(csv.data(), streamsize(csv.size()));
    file.close();
    require(bool(file), L"导出失败，请检查目标文件是否被占用");
    notice(L"统计已导出，文件不含个人信息");
}
} // namespace trace
