#pragma once
#include "console_io.h"
#include "shared/stock_port.h"
#include <map>

#include "warehouse_entities.h"

#include <memory>
#include <string>
#include <vector>

#include "shared/product_catalog.h"

class WarehouseFacade final : public PickingStock, public TransferStock {
public:
    WarehouseFacade(ConsoleIO& console, const ProductCatalog& catalog, int id, std::string name, std::string address, bool seed = false);
    void setBestFit(bool enabled);
    std::vector<PickOffer> offer(const std::string& sku) const override;
    int collect(const std::string& sku, int batchId, int quantity, int collectedId) override;
    int stagedQuantity(int collectedId) const override;
    DispatchRoute prepareOutbound(const std::vector<CargoLine>& lines) override;
    bool returnCollected(const std::vector<int>& ids) override;
    void dispatchCollected(const std::vector<int>& ids) override;
    StockResult withdraw(const std::string& sku, int quantity) override;
    StockResult checkCargo(const std::string& sku, int quantity) const override;
    StockResult receiveCargo(const std::string& sku, int quantity) override;

    std::string warehouseTitle() const { return warehouse_->getName() + ", " + warehouse_->getAddress(); }
    auto expectedCount() const { return getExpectedNotes().size(); }
    auto waitingCount() const { return warehouse_->waiting().size(); }
    // Методы из диаграммы классов.
    void registerDelivery();
    void receiveDelivery();
    void placeGoods();
    void startStocktake();
    void checkDeliveryDates();
    void cancelDelivery();

    void showWarehouseStructure() const;
    void printNotifications();
    bool hasNotifications() const { return !notifications_.empty(); }

    void printStatusBar() const;

    int countUnreadNotifications() const;

private:

    // Вывод на экран.
    void printMethodsHeader() const;
    void printProducts() const;

    // Ввод с клавиатуры: Enter без числа подставляет значение по умолчанию.
    Product* chooseProduct(int defaultNumber);

    void addNotification(std::unique_ptr<Notification> notification);
    void addNotification(const std::string& message, const std::string& type, const std::string& role);
    std::vector<std::shared_ptr<DeliveryNote>> getExpectedNotes() const;
    std::shared_ptr<DeliveryNote> chooseExpectedNote();
    bool prepareDelivery(DeliveryNote& note, std::string& prepared);
    bool prepareItem(DeliveryNoteItem& item);
    bool replanReservations(DeliveryNote& note);
    void scanProduct(const Product* product);
    int countFreeUnits(double unitVolume) const;

    struct Collected {
        Product* product;
        int quantity;
        std::shared_ptr<GoodsBatch> staged;
    };
    std::map<int, Collected> collected_;
    std::unique_ptr<Warehouse> warehouse_;
    const ProductCatalog& catalog_;
    std::vector<std::shared_ptr<DeliveryNote>> deliveryNotes_;
    std::vector<std::shared_ptr<Delivery>> deliveries_;
    std::vector<std::unique_ptr<StocktakeSession>> stocktakes_;
    std::vector<std::unique_ptr<Notification>> notifications_;

    ConsoleIO& console_;
    int nextId_ = 100;
    int deliveryCounter_ = 0;
    int stocktakeCounter_ = 0;
};
