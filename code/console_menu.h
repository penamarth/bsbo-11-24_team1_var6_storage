#pragma once
#include <string>
class ConsoleIO;
class WarehouseFacade;
class TransferFacade;
class ConsoleMenu {
public:
    ConsoleMenu(ConsoleIO& console, WarehouseFacade& system, WarehouseFacade& branch, TransferFacade& transfers)
        : console_(console), system_(system), branch_(branch), transfers_(transfers) {}
    void runMenu();
private:
    void printMenu() const;
    int readMenuChoice();
    void deliveryMenu();
    void orderMenu();
    void placementMenu();
    void transferMenu();
    ConsoleIO& console_;
    WarehouseFacade& system_;
    WarehouseFacade& branch_;
    TransferFacade& transfers_;
    std::string menuMessage_;
};
