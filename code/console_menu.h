#pragma once
#include <string>
class WarehouseSystem;
class ConsoleMenu {
public:
    explicit ConsoleMenu(WarehouseSystem& system) : system_(system) {}
    void runMenu();
private:
    void printMenu() const;
    int readMenuChoice();
    void deliveryMenu();
    void orderMenu();
    WarehouseSystem& system_;
    std::string menuMessage_;
};
