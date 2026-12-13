#pragma once
#include "Commands.h"

namespace trace {
struct Statistics {
    int lost = 0, found = 0, open = 0, handoff = 0, returned = 0;
    std::vector<std::pair<std::wstring, int>> categories, locations;
};
Statistics statistics(const std::vector<Record>& records);
std::string exportStatistics(const Statistics& stats);
std::string exportCsv(const std::vector<Record>& records);
} // namespace trace
