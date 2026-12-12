#pragma once
#include <optional>
#include <vector>
#include "storage.h"

struct AllocationLine { int quantity; double unit; };
using Allocation = std::vector<std::vector<int>>; // [место][строка]
std::optional<Allocation> planAllocation(const std::vector<double>& spaces, const std::vector<AllocationLine>& lines);
std::vector<double> freeSpaces(const std::vector<CellView>& cells);
