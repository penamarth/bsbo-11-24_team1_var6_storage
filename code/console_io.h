#pragma once
#include <string>

class ConsoleIO {
public:
    bool readLine(std::string& line);
    int readInt(const std::string& prompt, int minValue, int maxValue, int defaultValue);
    bool inputClosed() const { return inputClosed_; }
    void waitForEnter();
    void printScenarioTitle(const std::string& title) const;
private:
    bool inputClosed_ = false;
};
