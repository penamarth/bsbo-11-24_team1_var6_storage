#include "allocation.h"
#include <algorithm>
#include <set>

// Одинаковый объём единицы объединяем для поиска и затем распределяем результат по строкам.
std::optional<Allocation> planAllocation(const std::vector<double>& spaces,
                                         const std::vector<AllocationLine>& lines) {
    std::vector<int> remaining;
    std::vector<double> unit;
    std::vector<std::size_t> groups;
    for (const auto& line : lines) {
        const auto found = std::find(unit.begin(), unit.end(), line.unit);
        const auto group = static_cast<std::size_t>(found - unit.begin());
        groups.push_back(group);
        if (found == unit.end()) {
            unit.push_back(line.unit);
            remaining.push_back(0);
        }
        remaining[group] += line.quantity;
    }
    constexpr double epsilon = 0.0001;
    std::vector<std::vector<int>> plan(spaces.size(), std::vector<int>(unit.size()));
    std::vector<std::set<std::vector<int>>> impossible(spaces.size());
    // В каждой ячейке перебираем количества целых единиц по строкам.
    // Один и тот же остаток накладной для тех же ячеек проверяем только один раз.
    const auto search = [&](const auto& self, std::size_t cell, std::size_t row, double free) -> bool {
        if (cell == spaces.size()) {
            return std::all_of(remaining.begin(), remaining.end(), [](int n) { return n == 0; });
        }
        if (row == 0) {
            if (!impossible[cell].insert(remaining).second) return false;
            double volume = 0.0;
            double required = 0.0;
            for (std::size_t i = cell; i < spaces.size(); ++i) volume += spaces[i] + epsilon;
            for (std::size_t r = 0; r < unit.size(); ++r) {
                required += remaining[r] * unit[r];
                int fit = 0;
                for (std::size_t i = cell; i < spaces.size(); ++i) {
                    fit += static_cast<int>((spaces[i] + epsilon) / unit[r]);
                }
                if (fit < remaining[r]) return false;
            }
            if (required > volume) return false;
        }
        if (row == unit.size()) {
            return self(self, cell + 1, 0, cell + 1 < spaces.size() ? spaces[cell + 1] : 0.0);
        }
        const int fit = std::min(remaining[row], static_cast<int>((free + epsilon) / unit[row]));
        for (int n = fit; n >= 0; --n) {
            plan[cell][row] = n;
            remaining[row] -= n;
            if (self(self, cell, row + 1, free - n * unit[row])) return true;
            remaining[row] += n;
        }
        return false;
    };
    if (!search(search, 0, 0, spaces.empty() ? 0.0 : spaces.front())) return std::nullopt;

    Allocation result(spaces.size(), std::vector<int>(lines.size()));
    for (std::size_t row = 0; row < lines.size(); ++row) {
        int left = lines[row].quantity;
        for (std::size_t cell = 0; left > 0 && cell < spaces.size(); ++cell) {
            auto& available = plan[cell][groups[row]];
            const int used = std::min(left, available);
            result[cell][row] = used;
            available -= used;
            left -= used;
        }
    }
    return result;
}

std::vector<double> freeSpaces(const std::vector<CellView>& cells) {
    std::vector<double> spaces;
    for (const auto& cell : cells) spaces.push_back(cell.freeVolume());
    return spaces;
}
