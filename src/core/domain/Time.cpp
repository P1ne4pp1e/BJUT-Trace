#include "Commands.h"
#include <chrono>
#include <format>

using namespace std;
namespace trace {
int nowMinutes() {
    using namespace chrono;
    return int(duration_cast<minutes>(system_clock::now().time_since_epoch()).count()) + 8 * 60;
}
int today() {
    return nowMinutes() / 1440;
}
int parseDay(const wstring& date) {
    using namespace chrono;
    if (date.size() != 10 || date[4] != L'-' || date[7] != L'-') return -1;
    for (size_t i = 0; i < 10; ++i)
        if (i != 4 && i != 7 && (date[i] < L'0' || date[i] > L'9')) return -1;
    auto y = stoi(date.substr(0, 4)), m = stoi(date.substr(5, 2)), d = stoi(date.substr(8, 2));
    year_month_day value{year(y), month(m), day(d)};
    if (y < 1970 || y > 2099 || !value.ok()) return -1;
    return int(sys_days(value).time_since_epoch().count());
}
wstring dateText(int dayNumber) {
    using namespace chrono;
    year_month_day value{sys_days{days{dayNumber}}};
    return format(L"{:04}-{:02}-{:02}", int(value.year()), unsigned(value.month()), unsigned(value.day()));
}
wstring dateTime(int minute) {
    return dateText(minute / 1440) + L" " + clockText(minute % 1440);
}
wstring claimName(ClaimState state) {
    switch (state) {
    case ClaimState::Pending: return L"待核验";
    case ClaimState::Approved: return L"待交接";
    case ClaimState::Declined: return L"未通过";
    case ClaimState::Cancelled: return L"已取消";
    case ClaimState::Done: return L"已完成";
    }
    throw logic_error("unknown claim state");
}
wstring stateName(PostState state) {
    switch (state) {
    case PostState::Open: return L"进行中";
    case PostState::Handoff: return L"待交接";
    case PostState::Returned: return L"已找回";
    case PostState::Withdrawn: return L"已撤下";
    case PostState::Hidden: return L"已下架";
    }
    throw logic_error("unknown post state");
}
const vector<wstring>& categories() {
    static const vector<wstring> labels{L"电子数码", L"证件卡片", L"钥匙", L"书本文具", L"箱包",
                                        L"衣物配饰", L"水杯餐具", L"雨伞", L"运动用品", L"其他"};
    return labels;
}
} // namespace trace
