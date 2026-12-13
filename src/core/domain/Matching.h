#pragma once
#include "Map.h"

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

struct Match {
    int id = 0, score = 0;
    std::vector<std::wstring> reasons;
};
bool textMatches(const Record& post, const std::wstring& query);
std::vector<Match> rankMatches(const Record& source, const std::vector<Record>& records, const Network& network,
                               size_t limit = 12);
} // namespace trace
