#pragma once
#include <string>
#include <memory>
#include <vector>

enum class OrderStatus { Created, Picking, Completed, Shipped };

class OrderItem {
public:
    OrderItem(int id, std::string sku, std::string name, int quantity);

    void pick(int quantity);
    void cancelPick(int quantity);
    bool isComplete() const;
    int collectedId() const { return collectedId_; }
    void setCollectedId(int id) { collectedId_ = id; }
    void printInfo() const;

    const std::string& sku() const { return sku_; }
    const std::string& name() const { return name_; }
    int getQuantity() const;
    int getPickedQuantity() const;

private:
    int id_;
    int quantity_;
    int pickedQuantity_ = 0;
    std::string sku_;
    std::string name_;
    int collectedId_ = 0;
};

class WarehouseOrder {
public:
    explicit WarehouseOrder(int id);

    OrderItem* addItem(std::unique_ptr<OrderItem> item);
    void startPicking();
    bool checkCompleteness() const;
    void complete();
    void ship();
    void printInfo() const;

    static const char* statusText(OrderStatus status);

    const std::vector<std::unique_ptr<OrderItem>>& getItems() const;
    int getId() const;
    OrderStatus getStatus() const;

private:
    int id_;
    OrderStatus status_ = OrderStatus::Created;
    std::string createdAt_;
    std::vector<std::unique_ptr<OrderItem>> items_;
};
