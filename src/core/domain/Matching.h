#pragma once
#include "Map.h"

namespace trace {
struct Match {
    int id = 0, score = 0;
    std::vector<std::wstring> reasons;
};
bool textMatches(const Record& post, const std::wstring& query);
std::vector<Match> rankMatches(const Record& source, const std::vector<Record>& records, const Network& network,
                               size_t limit = 12);
} // namespace trace
