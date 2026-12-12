#include "order.h"
#include "shared/catalog_types.h"
#include <algorithm>
#include <iostream>
#include <utility>

// OrderItem

OrderItem::OrderItem(int id, std::string sku, std::string name, int quantity)
    : id_(id), quantity_(quantity), sku_(std::move(sku)), name_(std::move(name)) {
    std::cout << "OrderItem::OrderItem: позиция «" << name_ << "» создана, нужно "
              << quantity_ << " шт.\n";
}

void OrderItem::pick(int quantity) {
    pickedQuantity_ += quantity;
    std::cout << "OrderItem::pick: отобрано " << quantity << " шт., всего "
              << pickedQuantity_ << " из " << quantity_ << " шт.\n";
}

void OrderItem::cancelPick(int quantity) {
    pickedQuantity_ = std::max(0, pickedQuantity_ - quantity);
    std::cout << "OrderItem::cancelPick: " << quantity << " шт. не дошли до отгрузки, отобрано "
              << pickedQuantity_ << " из " << quantity_ << " шт.\n";
}

bool OrderItem::isComplete() const {
    const bool result = pickedQuantity_ >= quantity_;
    std::cout << "OrderItem::isComplete: позиция «" << name_ << "» "
              << (result ? "собрана" : "собрана не полностью") << ".\n";
    return result;
}

void OrderItem::printInfo() const {
    std::cout << "OrderItem::printInfo: позиция #" << id_ << " «" << name_ << "», отобрано "
              << pickedQuantity_ << " из " << quantity_ << " шт.\n";
}

int OrderItem::getQuantity() const { return quantity_; }
int OrderItem::getPickedQuantity() const { return pickedQuantity_; }

// WarehouseOrder

WarehouseOrder::WarehouseOrder(int id) : id_(id), createdAt_(currentDate()) {
    std::cout << "WarehouseOrder::WarehouseOrder: заказ #" << id_ << " создан " << createdAt_ << ".\n";
}

OrderItem* WarehouseOrder::addItem(std::unique_ptr<OrderItem> item) {
    OrderItem* result = item.get();
    items_.push_back(std::move(item));
    std::cout << "WarehouseOrder::addItem: позиция добавлена в заказ #" << id_ << ".\n";
    return result;
}

void WarehouseOrder::startPicking() {
    status_ = OrderStatus::Picking;
    std::cout << "WarehouseOrder::startPicking: начата комплектация заказа #" << id_ << ".\n";
}

bool WarehouseOrder::checkCompleteness() const {
    bool result = !items_.empty();
    for (const auto& item : items_) {
        if (!item->isComplete()) result = false;
    }
    std::cout << "WarehouseOrder::checkCompleteness: заказ #" << id_
              << (result ? " укомплектован" : " укомплектован не полностью") << ".\n";
    return result;
}

void WarehouseOrder::complete() {
    if (status_ == OrderStatus::Shipped) {
        std::cout << "WarehouseOrder::complete: заказ #" << id_ << " уже отгружен.\n";
        return;
    }
    status_ = OrderStatus::Completed;
    std::cout << "WarehouseOrder::complete: заказ #" << id_ << " получил статус «"
              << statusText(status_) << "».\n";
}

void WarehouseOrder::ship() {
    if (status_ != OrderStatus::Completed) {
        std::cout << "WarehouseOrder::ship: заказ #" << id_ << " нельзя отгрузить, статус — "
                  << statusText(status_) << ".\n";
        return;
    }
    status_ = OrderStatus::Shipped;
    std::cout << "WarehouseOrder::ship: заказ #" << id_ << " получил статус «" << statusText(status_) << "».\n";
}

void WarehouseOrder::printInfo() const {
    std::cout << "WarehouseOrder::printInfo: заказ #" << id_ << " от " << createdAt_ << ", статус "
              << statusText(status_) << ".\n";
    for (const auto& item : items_) item->printInfo();
}

const char* WarehouseOrder::statusText(OrderStatus status) {
    switch (status) {
        case OrderStatus::Created: return "создан";
        case OrderStatus::Picking: return "комплектуется";
        case OrderStatus::Completed: return "укомплектован";
        case OrderStatus::Shipped: return "отгружен";
    }
    return "неизвестно";
}

const std::vector<std::unique_ptr<OrderItem>>& WarehouseOrder::getItems() const { return items_; }
int WarehouseOrder::getId() const { return id_; }
OrderStatus WarehouseOrder::getStatus() const { return status_; }
