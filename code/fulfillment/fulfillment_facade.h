#pragma once
#include "order.h"
#include "shared/catalog_types.h"
#include "shared/stock_port.h"
#include <map>

class ConsoleIO;
class ProductCatalog;
struct OrderChoice { int id; bool picking; std::string description; };

class FulfillmentFacade {
public:
    FulfillmentFacade(ConsoleIO& console, const ProductCatalog& catalog, PickingStock& stock);
    void createOrder();
    void continueOrder(int id, bool cancel);
    void createShipment();
    std::vector<OrderChoice> openOrders() const;
    std::size_t orderCount(bool picking) const;
    void printPicked() const;
    void printNotifications();
    int unreadCount() const;
    bool hasNotifications() const { return !notifications_.empty(); }

private:
    struct Shipment {
        enum class Status { Preparing, Discrepancy, Ready, Shipped };
        int number;
        std::string date;
        Status status;
        std::vector<int> actual;
    };
    static std::vector<int> collectedIds(const WarehouseOrder& order);
    void pickOrder(WarehouseOrder* order);
    void cancelOrder(WarehouseOrder* order);
    void printMethodsHeader() const;
    void printProducts() const;
    Product* chooseProduct(int defaultNumber);
    void addNotification(std::unique_ptr<Notification> notification);
    void addNotification(const std::string& message, const std::string& type, const std::string& role);

    ConsoleIO& console_;
    const ProductCatalog& catalog_;
    PickingStock& stock_;
    std::vector<std::unique_ptr<WarehouseOrder>> orders_;
    std::map<int, Shipment> shipments_;
    std::vector<std::unique_ptr<Notification>> notifications_;
    int orderCounter_ = 0;
    int shipmentCounter_ = 0;
    int nextId_ = 100;
};
