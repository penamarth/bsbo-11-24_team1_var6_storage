#include "fulfillment_facade.h"
#include "console_io.h"
#include "shared/product_catalog.h"
#include <algorithm>
#include <iomanip>
#include <iostream>
#include <sstream>

FulfillmentFacade::FulfillmentFacade(ConsoleIO& console, const ProductCatalog& catalog, PickingStock& stock)
    : console_(console), catalog_(catalog), stock_(stock) {}

std::size_t FulfillmentFacade::orderCount(bool picking) const {
    return std::count_if(orders_.begin(), orders_.end(), [picking](const auto& order) {
        return order->getStatus() == (picking ? OrderStatus::Picking : OrderStatus::Completed);
    });
}

void FulfillmentFacade::printPicked() const {
    bool header = false;
    for (const auto& order : orders_) {
        if (order->getStatus() == OrderStatus::Shipped) continue;
        for (const auto& item : order->getItems()) {
            const int notInZone = item->getPickedQuantity() - stock_.stagedQuantity(item->collectedId());
            if (notInZone <= 0) continue;
            if (!header) {
                std::cout << "Отобрано по заказам, ждёт отгрузки:\n";
                header = true;
            }
            std::cout << "  Заказ #" << order->getId() << ": «" << item->name() << "» "
                      << notInZone << " шт.\n";
        }
    }
}

void FulfillmentFacade::printNotifications() {
    for (const auto& note : notifications_) {
        note->printInfo();
        note->markAsRead();
    }
}

int FulfillmentFacade::unreadCount() const {
    return std::count_if(notifications_.begin(), notifications_.end(), [](const auto& note) { return !note->isRead(); });
}

std::vector<int> FulfillmentFacade::collectedIds(const WarehouseOrder& order) {
    std::vector<int> result;
    for (const auto& item : order.getItems()) if (item->collectedId()) result.push_back(item->collectedId());
    return result;
}

void FulfillmentFacade::cancelOrder(WarehouseOrder* order) {
    const std::string name = "Заказ #" + std::to_string(order->getId());
    if (!stock_.returnCollected(collectedIds(*order))) {
        std::cout << "Отмена отложена: для возврата недостаточно места. Заказ сохранён.\n";
        return;
    }
    int returned = 0;
    for (const auto& item : order->getItems()) returned += item->getPickedQuantity();
    shipments_.erase(order->getId());
    orders_.erase(std::remove_if(orders_.begin(), orders_.end(),
        [order](const auto& entry) { return entry.get() == order; }), orders_.end());
    addNotification(name + " отменён, возвращено на склад " + std::to_string(returned) + " шт.", "Заказ", "Оператор");
    std::cout << "\nИтог: " << name << " отменён; товар (" << returned << " шт.) возвращён на склад.\n";
}

void FulfillmentFacade::printMethodsHeader() const {
    std::cout << "\n" << "--------------------------------------------------" << "\nРабота методов:\n";
}

void FulfillmentFacade::printProducts() const {
    std::cout << "Товары:\n";
    for (std::size_t index = 0; index < catalog_.size(); ++index) {
        const Product& product = catalog_.at(index);
        std::cout << "  " << (index + 1) << ". " << product.getName() << " (" << product.getSku()
                  << "), " << product.getUnitVolume() << " м³/шт.\n";
    }
}

// ---------- Ввод с клавиатуры ----------

Product* FulfillmentFacade::chooseProduct(int defaultNumber) {
    const int number = console_.readInt("  Номер товара", 1, static_cast<int>(catalog_.size()), defaultNumber);
    return &catalog_.at(static_cast<std::size_t>(number - 1));
}

void FulfillmentFacade::addNotification(std::unique_ptr<Notification> notification) {
    notification->send();
    notifications_.push_back(std::move(notification));
}

void FulfillmentFacade::addNotification(const std::string& message, const std::string& type, const std::string& role) {
    addNotification(std::make_unique<Notification>(nextId_++, message, type, role));
}

void FulfillmentFacade::createOrder() {
    std::cout << "FulfillmentFacade::createOrder: вызван.\n";

    std::cout << "Новый заказ (Enter — значение по умолчанию).\n";
    printProducts();
    const int positions = console_.readInt("Сколько позиций в заказе", 1, 3, 1);
    std::vector<std::pair<Product*, int>> lines;
    for (int index = 0; index < positions; ++index) {
        std::cout << "Позиция " << (index + 1) << ":\n";
        Product* product = chooseProduct(index + 1);
        const int quantity = console_.readInt("  Количество, шт.", 1, 1000, 4);
        lines.emplace_back(product, quantity);
    }

    printMethodsHeader();
    std::cout << "FulfillmentFacade::createOrder: создание заказа.\n";
    auto order = std::make_unique<WarehouseOrder>(++orderCounter_);
    for (const auto& line : lines) {
        order->addItem(std::make_unique<OrderItem>(nextId_++, line.first->getSku(), line.first->getName(), line.second));
    }
    WarehouseOrder* orderPointer = order.get();
    orders_.push_back(std::move(order));
    pickOrder(orderPointer);
}

void FulfillmentFacade::pickOrder(WarehouseOrder* order) {
    std::cout << "FulfillmentFacade::pickOrder: комплектация заказа #" << order->getId() << ".\n";
    order->startPicking();

    int pickedNow = 0;
    for (const auto& item : order->getItems()) {
        int need = item->getQuantity() - item->getPickedQuantity();
        if (need <= 0) continue;

        // Определяем, где лежит товар, и отбираем его из партий по очереди.
        for (const auto& batch : stock_.offer(item->sku())) {
            if (need == 0) break;
            const int take = std::min(need, batch.available);
            if (take <= 0) continue;

            std::cout << "FulfillmentFacade::pickOrder: задание кладовщику — взять " << take << " шт., место: "
                      << batch.address << ".\n";
            const int picked = console_.readInt("Кладовщик: сколько отобрано (меньше — нехватка или брак)", 0, take, take);
            if (picked < take) {
                addNotification("Заказ #" + std::to_string(order->getId()) + ": отобрано " + std::to_string(picked) +
                                " из " + std::to_string(take) + " шт. «" + item->name() + "» (" +
                                batch.address + ")", "Заказ", "Оператор");
            }
            if (picked == 0) continue;
            const int id = stock_.collect(item->sku(), batch.batchId, picked, item->collectedId());
            if (!id) continue;
            item->setCollectedId(id);
            item->pick(picked);
            need -= picked;
            pickedNow += picked;
        }
        if (need > 0) {
            addNotification("Заказ #" + std::to_string(order->getId()) + ": не хватает " +
                            std::to_string(need) + " шт. «" + item->name() + "»", "Заказ", "Оператор");
        }
    }

    const std::string orderName = "Заказ #" + std::to_string(order->getId());
    if (order->checkCompleteness()) {
        order->complete();
        addNotification(orderName + " укомплектован", "Заказ", "Оператор");
    } else {
        addNotification(orderName + " не укомплектован", "Заказ", "Оператор");
    }
    order->printInfo();

    std::cout << "\nИтог: " << orderName << " — " << WarehouseOrder::statusText(order->getStatus())
              << ", сейчас отобрано " << pickedNow << " шт.\n";
}

std::vector<OrderChoice> FulfillmentFacade::openOrders() const {
    std::vector<OrderChoice> result;
    for (const auto& order : orders_) {
        if (order->getStatus() == OrderStatus::Shipped) continue;
        std::ostringstream label;
        label << "Заказ #" << order->getId() << " (" << WarehouseOrder::statusText(order->getStatus()) << ")";
        for (const auto& item : order->getItems())
            label << " «" << item->name() << "» " << item->getPickedQuantity()
                  << " из " << item->getQuantity() << " шт.";
        result.push_back({order->getId(), order->getStatus() == OrderStatus::Picking, label.str()});
    }
    return result;
}

void FulfillmentFacade::continueOrder(int id, bool cancel) {
    for (const auto& order : orders_) {
        if (order->getId() != id || order->getStatus() == OrderStatus::Shipped) continue;
        if (cancel) cancelOrder(order.get());
        else if (order->getStatus() == OrderStatus::Picking) pickOrder(order.get());
        return;
    }
}

void FulfillmentFacade::createShipment() {
    console_.printScenarioTitle("6. Отгрузка товара");
    std::cout << "FulfillmentFacade::createShipment: вызван.\n";

    std::vector<WarehouseOrder*> candidates;
    int defaultNumber = 0;
    for (const auto& order : orders_) {
        if (order->getStatus() == OrderStatus::Shipped) continue;
        candidates.push_back(order.get());
        if (defaultNumber == 0 && order->getStatus() == OrderStatus::Completed) {
            defaultNumber = static_cast<int>(candidates.size());
        }
    }
    if (candidates.empty()) {
        std::cout << "Нет заказов для отгрузки. Сначала создайте заказ (пункт 4).\n";
        return;
    }

    std::cout << "Заказы, которые ещё не отгружены:\n";
    for (std::size_t index = 0; index < candidates.size(); ++index) {
        const WarehouseOrder* order = candidates[index];
        std::cout << "  " << (index + 1) << ". Заказ #" << order->getId() << " — "
                  << WarehouseOrder::statusText(order->getStatus()) << ":";
        for (const auto& item : order->getItems()) {
            std::cout << " «" << item->name() << "» " << item->getPickedQuantity()
                      << " из " << item->getQuantity() << " шт.;";
        }
        std::cout << "\n";
    }
    WarehouseOrder* order = candidates[static_cast<std::size_t>(
        console_.readInt("Номер в списке", 1, static_cast<int>(candidates.size()), std::max(defaultNumber, 1)) - 1)];

    printMethodsHeader();
    const std::string orderName = "Заказ #" + std::to_string(order->getId());
    std::cout << "FulfillmentFacade::createShipment: оформление отгрузки, " << orderName << ".\n";

    if (!order->checkCompleteness()) {
        addNotification(orderName + " нельзя отгрузить: заказ не укомплектован", "Отгрузка", "Менеджер");
        std::cout << "\nИтог: " << orderName << " не отгружен — сначала дособерите его (пункт 4).\n";
        return;
    }

    std::vector<CargoLine> cargo;
    for (const auto& item : order->getItems()) {
        const int picked = item->getPickedQuantity();
        const int actual = console_.readInt("Кладовщик: подготовлено к отправке «" + item->name() +
                                           "», шт. (меньше — брак)", 0, picked, picked);
        cargo.push_back({item->collectedId(), actual});
    }

    auto [entry, created] = shipments_.try_emplace(order->getId(), Shipment{shipmentCounter_ + 1, currentDate(), Shipment::Status::Preparing, {}});
    auto& shipment = entry->second;
    shipment.actual.clear();
    for (const auto& line : cargo) shipment.actual.push_back(line.quantity);
    shipment.status = Shipment::Status::Preparing;
    if (created) {
        ++shipmentCounter_;
        std::cout << "Shipment::Shipment: отгрузка #" << shipment.number << " создана.\n";
    } else {
        std::cout << "FulfillmentFacade::createShipment: продолжаем ранее оформленную отгрузку.\n";
    }
    std::ostringstream number;
    number << "РН-" << std::setfill('0') << std::setw(4) << shipment.number;
    const auto route = stock_.prepareOutbound(cargo);
    bool damaged = false;
    for (std::size_t i = 0; i < cargo.size(); ++i) {
        auto& item = *order->getItems()[i];
        const int missing = item.getPickedQuantity() - cargo[i].quantity;
        if (!missing) continue;
        damaged = true;
        item.cancelPick(missing);
        addNotification(orderName + ": при отгрузке «" + item.name() +
                        "» обнаружено " + std::to_string(missing) + " шт. брака, нужно дособрать", "Отгрузка", "Оператор");
    }

    bool shipped = false;
    const bool direct = route == DispatchRoute::Direct;
    if (damaged) {
        shipment.status = Shipment::Status::Discrepancy;
        order->startPicking();
        std::cout << "FulfillmentFacade::createShipment: заказ возвращён на комплектацию (пункт 4), годный товар остаётся на складе.\n";
    } else if (route == DispatchRoute::Blocked || route == DispatchRoute::DirectBlocked) {
        const std::string reason = route == DispatchRoute::DirectBlocked
            ? "прямая загрузка недоступна: зона занята другим заказом" : "в зоне отгрузки нет места для всего заказа";
        std::cout << "Отгрузка отложена: " << reason << ".\n";
        addNotification(orderName + ": " + reason, "Отгрузка", "Оператор");
    } else {
        shipment.status = Shipment::Status::Ready;
        if (direct) std::cout << "Заказ больше зоны отгрузки. После подтверждения товар загрузят прямо в транспорт.\n";
        if (console_.readInt("Оператор: товар и документы проверены, подтвердить отгрузку? 1 — да, 2 — нет", 1, 2, 1) == 1) {
            stock_.dispatchCollected(collectedIds(*order));
            order->ship();
            shipment.status = Shipment::Status::Shipped;
            shipped = true;
            std::cout << "Shipment::dispatch: отгрузка #" << shipment.number << " выполнена.\n";
            addNotification(orderName + " отгружен по накладной " + number.str(), "Отгрузка", "Менеджер");
        } else {
            std::cout << "Отгрузка: отгрузка не подтверждена, "
                      << (direct ? "товар остаётся на складе.\n" : "товар остаётся в зоне отгрузки.\n");
        }
    }
    const char* noteStatus = "создана";
    const char* shipmentStatus = "готовится";
    switch (shipment.status) {
        case Shipment::Status::Preparing: break;
        case Shipment::Status::Discrepancy: noteStatus = "расхождение"; break;
        case Shipment::Status::Ready: noteStatus = "готова к отправке"; shipmentStatus = "готова"; break;
        case Shipment::Status::Shipped: noteStatus = "завершена"; shipmentStatus = "отгружена"; break;
    }
    std::cout << "Расходная накладная " << number.str() << " от " << shipment.date << ", статус " << noteStatus << ".\n";
    for (std::size_t i = 0; i < cargo.size(); ++i) {
        const auto& item = *order->getItems()[i];
        std::cout << "  «" << item.name() << "»: ожидалось " << item.getQuantity()
                  << ", фактически " << shipment.actual[i] << " шт.\n";
    }
    std::cout << "Отгрузка #" << shipment.number << ", статус " << shipmentStatus << ".\n";
    std::cout << "\nИтог: " << orderName << (shipped ? " отгружен." : " не отгружен.") << "\n";
}
