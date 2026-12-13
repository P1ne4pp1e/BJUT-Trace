#pragma once
#include "Map.h"
#include <array>

namespace trace {
// 同一轮检索只解析一次查询，列表与地图共用匹配口径。
class ItemQuery {
public:
    explicit ItemQuery(const std::wstring& text);
    bool matches(const Record& post) const;

private:
    std::wstring needle, color;
    int object = -1, brand = -1;
};

// 按分类、名称、颜色、品牌、地点和时间排列，正负分均由匹配时的实际依据产生。
inline constexpr std::array<int, 6> matchWeights{18, 25, 10, 9, 23, 15};
struct Match {
    int id = 0, score = 0;
    std::vector<std::wstring> reasons;
    std::array<int, 6> points{};
};
bool textMatches(const Record& post, const std::wstring& query);
std::vector<Match> rankMatches(const Record& source, const std::vector<Record>& records, const Network& network,
                               size_t limit = 12);
} // namespace trace
