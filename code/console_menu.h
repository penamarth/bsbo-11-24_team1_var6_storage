#pragma once
#include <string>
class ConsoleIO;
class WarehouseFacade;
class TransferFacade;
class FulfillmentFacade;
class ConsoleMenu {
public:
    ConsoleMenu(ConsoleIO& console, WarehouseFacade& system, WarehouseFacade& branch,
                FulfillmentFacade& fulfillment, TransferFacade& transfers)
        : console_(console), system_(system), branch_(branch), fulfillment_(fulfillment), transfers_(transfers) {}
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
    FulfillmentFacade& fulfillment_;
    TransferFacade& transfers_;
    std::string menuMessage_;
};
