#include "console_io.h"
#include <iostream>
#include <sstream>

namespace {
constexpr auto kLine = "==================================================";
constexpr auto kThinLine = "--------------------------------------------------";
}

bool ConsoleIO::readLine(std::string& line) {
    if (inputClosed_ || !std::getline(std::cin, line)) {
        inputClosed_ = true;
        line.clear();
        return false;
    }
    // Убираем пробелы и \r (файлы, набранные в Windows).
    const auto first = line.find_first_not_of(" \t\r");
    const auto last = line.find_last_not_of(" \t\r");
    line = first == std::string::npos ? "" : line.substr(first, last - first + 1);
    return true;
}

std::string ConsoleIO::readRequiredLine() {
    std::string line;
    if (!readLine(line)) throw EndOfInput{};
    return line;
}

int ConsoleIO::readInt(const std::string& prompt, int minValue, int maxValue, int defaultValue) {
    while (true) {
        std::cout << prompt << " [" << minValue << "…" << maxValue
                  << ", Enter = " << defaultValue << "]: ";
        const std::string line = readRequiredLine();
        if (line.empty()) return defaultValue;

        std::istringstream input(line);
        int value = 0;
        char extra = 0;
        if (input >> value && !(input >> extra) && value >= minValue && value <= maxValue) {
            return value;
        }
        std::cout << "  Ошибка: нужно целое число от " << minValue << " до " << maxValue << ".\n";
    }
}

void ConsoleIO::waitForEnter() {
    if (inputClosed_) {
        return;
    }
    std::cout << "\n" << kThinLine << "\nНажмите Enter, чтобы вернуться в меню...";
    std::string line;
    readLine(line);
}

void ConsoleIO::printScenarioTitle(const std::string& title) const {
    std::cout << "\033[2J\033[H";
    std::cout << kLine << "\n " << title << "\n" << kLine << "\n";
}
