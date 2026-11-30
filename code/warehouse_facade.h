#pragma once
#include "console_io.h"

#include "warehouse_entities.h"

#include <memory>
#include <string>
#include <vector>

#include "product_catalog.h"

struct OrderChoice { int id; bool picking; std::string description; };

class WarehouseFacade {
public:
    WarehouseFacade(ConsoleIO& console, const ProductCatalog& catalog, int id, std::string name, std::string address, bool seed = false);
    bool acceptTransfer(const std::string& sku, int quantity);
    bool sendTo(WarehouseFacade& target, const std::string& sku, int quantity);

    std::string warehouseTitle() const { return warehouse_->getName() + ", " + warehouse_->getAddress(); }
    auto expectedCount() const { return getExpectedNotes().size(); }
    auto waitingCount() const { return warehouse_->waiting().size(); }
    auto orderCount(bool picking) const {
        return getOrdersWithStatus(picking ? OrderStatus::Picking : OrderStatus::Completed).size();
    }
    std::vector<OrderChoice> openOrders() const;
    void continueOrder(int id, bool cancel);
    // Методы из диаграммы классов.
    void registerDelivery();
    void receiveDelivery();
    void placeGoods();
    void createOrder();
    void startStocktake();
    void createShipment();
    void checkDeliveryDates();
    void cancelDelivery();

    void showWarehouseStructure() const;
    void showNotifications();

    void printStatusBar() const;

    int countUnreadNotifications() const;

private:
    void pickOrder(WarehouseOrder* order);

    // Пункты меню, в которых несколько действий.
    void cancelOrder(WarehouseOrder* order);

    // Вывод на экран.
    void printMethodsHeader() const;
    void printProducts() const;

    // Ввод с клавиатуры: Enter без числа подставляет значение по умолчанию.
    Product* chooseProduct(int defaultNumber);

    void addNotification(std::unique_ptr<Notification> notification);
    void addNotification(const std::string& message, const std::string& type, const std::string& role);
    std::vector<std::shared_ptr<DeliveryNote>> getExpectedNotes() const;
    std::shared_ptr<DeliveryNote> chooseExpectedNote();
    bool prepareItem(DeliveryNote& note, DeliveryNoteItem* item, std::string& prepared);
    void scanProduct(const Product* product);
    int countFreeUnits(double unitVolume) const;
    std::vector<WarehouseOrder*> getOrdersWithStatus(OrderStatus status) const;

    std::unique_ptr<Warehouse> warehouse_;
    const ProductCatalog& catalog_;
    std::vector<std::shared_ptr<DeliveryNote>> deliveryNotes_;
    std::vector<std::shared_ptr<Delivery>> deliveries_;
    std::vector<std::unique_ptr<WarehouseOrder>> orders_;
    std::vector<std::unique_ptr<StocktakeSession>> stocktakes_;
    std::vector<std::unique_ptr<Shipment>> shipments_;
    std::vector<std::unique_ptr<Notification>> notifications_;

    ConsoleIO& console_;
    int nextId_ = 100;
    int deliveryCounter_ = 0;
    int orderCounter_ = 0;
    int shipmentCounter_ = 0;
    int outgoingCounter_ = 0;
    int stocktakeCounter_ = 0;
};

class TransferFacade {
public:
    bool transfer(WarehouseFacade& from, WarehouseFacade& to, const std::string& sku, int quantity);
};
