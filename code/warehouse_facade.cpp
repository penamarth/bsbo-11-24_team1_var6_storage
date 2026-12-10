#include "warehouse_facade.h"

#include <algorithm>
#include <cstdio>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <utility>

namespace {

const char* const kThinLine = "--------------------------------------------------";

std::string formatNumber(const std::string& prefix, int number) {
    char buffer[32] = {};
    std::snprintf(buffer, sizeof(buffer), "%s%04d", prefix.c_str(), number);
    return buffer;
}

std::string formatVolume(double value) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(2) << value;
    return out.str();
}


} // namespace

WarehouseFacade::WarehouseFacade(ConsoleIO& console, const ProductCatalog& catalog, int id, std::string name, std::string address, bool seed) : catalog_(catalog), console_(console) {
    warehouse_ = std::make_unique<Warehouse>(id, std::move(name), std::move(address));

    // Начальные остатки, чтобы любой сценарий можно было показать сразу.
    if (!seed) return;
    auto milk = std::make_shared<GoodsBatch>(nextId_++, catalog_.at(0), 6);
    warehouse_->placeBatch(milk);
    auto sugar = std::make_shared<GoodsBatch>(nextId_++, catalog_.at(2), 4);
    warehouse_->placeBatch(sugar);
}

// ---------- Вывод на экран ----------

void WarehouseFacade::printStatusBar() const {
    double capacity = 0.0;
    double used = 0.0;
    double reserved = 0.0;
    int batchCount = 0;
    for (const auto& cell : warehouse_->cells()) {
        capacity += cell.capacity;
        used += cell.used;
        reserved += cell.reserved;
        batchCount += static_cast<int>(cell.batches.size());
    }

    std::cout << " Ячейки: занято " << formatVolume(used) << " из " << formatVolume(capacity)
              << " м³ (резерв " << formatVolume(reserved) << " м³), партий: " << batchCount << "\n";
    std::cout << " Зона приёмки: " << warehouse_->waiting().size()
              << " парт. | Зона отгрузки: " << warehouse_->stagedCount() << " парт.\n";
    std::cout << " Поставок ожидается: " << getExpectedNotes().size()
              << " | заказов: " << orders_.size()
              << " | новых уведомлений: " << countUnreadNotifications() << "\n";
}


void WarehouseFacade::printMethodsHeader() const {
    std::cout << "\n" << kThinLine << "\nРабота методов:\n";
}

void WarehouseFacade::printProducts() const {
    std::cout << "Товары:\n";
    for (std::size_t index = 0; index < catalog_.size(); ++index) {
        const Product& product = catalog_.at(index);
        std::cout << "  " << (index + 1) << ". " << product.getName() << " (" << product.getSku()
                  << "), " << product.getUnitVolume() << " м³/шт.\n";
    }
}

// ---------- Ввод с клавиатуры ----------



Product* WarehouseFacade::chooseProduct(int defaultNumber) {
    const int number = console_.readInt("  Номер товара", 1, static_cast<int>(catalog_.size()), defaultNumber);
    return &catalog_.at(static_cast<std::size_t>(number - 1));
}


// ---------- Служебное ----------

void WarehouseFacade::addNotification(std::unique_ptr<Notification> notification) {
    notification->send();
    notifications_.push_back(std::move(notification));
}

void WarehouseFacade::addNotification(const std::string& message, const std::string& type, const std::string& role) {
    addNotification(std::make_unique<Notification>(nextId_++, message, type, role));
}

std::vector<std::shared_ptr<DeliveryNote>> WarehouseFacade::getExpectedNotes() const {
    std::vector<std::shared_ptr<DeliveryNote>> result;
    for (const auto& note : deliveryNotes_) {
        const bool waiting = note->getStatus() == DeliveryNoteStatus::Expected ||
                             note->getStatus() == DeliveryNoteStatus::Created;
        if (note->getType() == "приходная" && waiting) result.push_back(note);
    }
    return result;
}

std::shared_ptr<DeliveryNote> WarehouseFacade::chooseExpectedNote() {
    const std::vector<std::shared_ptr<DeliveryNote>> expected = getExpectedNotes();
    if (expected.empty()) {
        std::cout << "Нет ожидаемых поставок. Сначала зарегистрируйте поставку.\n";
        return nullptr;
    }
    std::cout << "Ожидаемые поставки:\n";
    for (std::size_t index = 0; index < expected.size(); ++index) {
        std::cout << "  " << (index + 1) << ". " << expected[index]->getNumber()
                  << ", срок " << expected[index]->getDueDate() << ":";
        for (const auto& item : expected[index]->getItems()) {
            std::cout << " «" << item->getProduct()->getName() << "» " << item->getExpectedQuantity() << " шт.;";
        }
        if (expected[index]->getStatus() == DeliveryNoteStatus::Created) {
            std::cout << "  [места не подготовлены]";
        }
        std::cout << "\n";
    }
    return expected[static_cast<std::size_t>(
        console_.readInt("Номер в списке", 1, static_cast<int>(expected.size()), 1) - 1)];
}

int WarehouseFacade::countFreeUnits(double unitVolume) const {
    int units = 0;
    for (const auto& cell : warehouse_->cells()) {
        const double freeVolume = cell.capacity - cell.used - cell.reserved;
        if (freeVolume > 0.0) units += static_cast<int>((freeVolume + 0.0001) / unitVolume);
    }
    return units;
}

std::vector<WarehouseOrder*> WarehouseFacade::getOrdersWithStatus(OrderStatus status) const {
    std::vector<WarehouseOrder*> result;
    for (const auto& order : orders_) {
        if (order->getStatus() == status) result.push_back(order.get());
    }
    return result;
}

int WarehouseFacade::countUnreadNotifications() const {
    return static_cast<int>(std::count_if(notifications_.begin(), notifications_.end(),
        [](const std::unique_ptr<Notification>& notification) { return !notification->isRead(); }));
}

// ---------- Меню ----------

// ---------- 1. Структура склада ----------

void WarehouseFacade::showWarehouseStructure() const {
    console_.printScenarioTitle("1. Структура склада");
    std::cout << "WarehouseFacade::showWarehouseStructure: вызван.\n";
    warehouse_->inventory();

    // Отобранный по заказам товар уже не в ячейках, но ещё не в зоне отгрузки.
    bool header = false;
    for (const auto& order : orders_) {
        if (order->getStatus() == OrderStatus::Shipped) continue;
        for (const auto& item : order->getItems()) {
            const auto& batch = item->getPickedBatch();
            const int inZone = batch && warehouse_->isShipping(*batch) ? batch->quantity : 0;
            const int notInZone = item->getPickedQuantity() - inZone;
            if (notInZone <= 0) continue;
            if (!header) {
                std::cout << "Отобрано по заказам, ждёт отгрузки:\n";
                header = true;
            }
            std::cout << "  Заказ #" << order->getId() << ": «" << item->getProduct()->getName() << "» "
                      << notInZone << " шт.\n";
        }
    }
    std::cout << "\n";
    warehouse_->getAvailableVolume();
}

// ---------- 2. Подготовка и приёмка ----------

void WarehouseFacade::registerDelivery() {
    std::cout << "WarehouseFacade::registerDelivery: вызван.\n";

    const std::string number = formatNumber("ПН-", deliveryCounter_ + 1);
    std::cout << "Регистрация поставки " << number << " (Enter — значение по умолчанию).\n";
    printProducts();
    const int positions = console_.readInt("Сколько позиций в накладной", 1, 3, 1);
    std::vector<std::pair<Product*, int>> lines;
    for (int index = 0; index < positions; ++index) {
        std::cout << "Позиция " << (index + 1) << ":\n";
        Product* product = chooseProduct(index + 1);
        const int quantity = console_.readInt("  Ожидаемое количество, шт.", 1, 300, 10);
        lines.emplace_back(product, quantity);
    }
    const int days = console_.readInt("Срок поставки — через сколько дней", 0, 30, 3);

    printMethodsHeader();
    std::cout << "WarehouseFacade::registerDelivery: регистрация поставки " << number << ".\n";
    ++deliveryCounter_;
    auto note = std::make_shared<DeliveryNote>(nextId_++, number, "приходная", currentDate(days));

    std::string prepared;
    bool allPrepared = true;
    for (const auto& line : lines) {
        DeliveryNoteItem* item = note->addItem(std::make_unique<DeliveryNoteItem>(nextId_++, line.first, line.second));
        if (!prepareItem(*note, item, prepared)) allPrepared = false;
    }
    deliveryNotes_.push_back(note);
    if (allPrepared) {
        note->setStatus(DeliveryNoteStatus::Expected);
        addNotification(note->createNotification(nextId_++, "подготовлены ячейки " + prepared, "Оператор"));
    } else {
        // Поставка остаётся неподготовленной, пока не освободится место (альтернатива 1).
        addNotification(note->createNotification(
            nextId_++, "не подготовлена: не хватает места, подготовка повторится при приёмке", "Оператор"));
    }
    std::cout << "\nИтог: поставка " << number << " зарегистрирована, срок " << note->getDueDate() << "; "
              << (allPrepared ? "подготовлены ячейки: " + prepared
                              : std::string("места подготовлены не для всех позиций")) << ".\n";
}

bool WarehouseFacade::prepareItem(DeliveryNote& note, DeliveryNoteItem* item, std::string& prepared) {
    Product* product = item->getProduct();
    const int quantity = item->getExpectedQuantity();
    const double volume = product->getUnitVolume() * quantity;
    const auto addAddress = [&prepared](const std::string& address) {
        if (prepared.find(address) == std::string::npos) {
            prepared += (prepared.empty() ? "" : ", ") + address;
        }
    };

    auto cell = warehouse_->suggestCell(volume);
    if (cell && warehouse_->reserve(cell->address, volume)) {
        item->setStorageCell(cell->address, volume);
        addAddress(cell->address);
        return true;
    }

    // В одну ячейку не помещается — резервируем место в нескольких, если хватает в сумме.
    const double unit = product->getUnitVolume();
    if (countFreeUnits(unit) < quantity) {
        addNotification(note.createNotification(
            nextId_++, "нет места для «" + product->getName() + "» (" + formatVolume(volume) + " м³)", "Оператор"));
        return false;
    }
    std::cout << "WarehouseFacade::prepareItem: в одну ячейку не помещается, резервируем несколько.\n";
    int left = quantity;
    while (left > 0) {
        cell = warehouse_->suggestCell(unit);
        if (!cell) break;
        const int fit = std::min(left, static_cast<int>((cell->freeVolume() + 0.0001) / unit));
        if (fit <= 0 || !warehouse_->reserve(cell->address, fit * unit)) break;
        item->setStorageCell(cell->address, fit * unit);
        addAddress(cell->address);
        left -= fit;
    }
    return left == 0;
}

void WarehouseFacade::scanProduct(const Product* product) {
    while (true) {
        std::cout << "  Отсканируйте «" << product->getName() << "» — артикул [Enter = " << product->getSku() << "]: ";
        const auto line = console_.readRequiredLine();
        if (line.empty() || line == product->getSku()) return;
        std::cout << "  Ошибка: артикул " << line << " не совпадает с позицией накладной, отсканируйте ещё раз.\n";
    }
}

void WarehouseFacade::receiveDelivery() {
    std::cout << "WarehouseFacade::receiveDelivery: вызван.\n";

    const std::shared_ptr<DeliveryNote> note = chooseExpectedNote();
    if (!note) {
        return;
    }

    // Поставка не была подготовлена — пробуем зарезервировать место сейчас.
    if (note->getStatus() == DeliveryNoteStatus::Created) {
        std::cout << "\nПодготовка мест для поставки " << note->getNumber() << ":\n";
        std::string prepared;
        bool allPrepared = true;
        for (const auto& item : note->getItems()) {
            if (item->getReservations().empty() && !prepareItem(*note, item.get(), prepared)) allPrepared = false;
        }
        if (!allPrepared) {
            std::cout << "\nИтог: места по-прежнему не хватает, поставка " << note->getNumber()
                      << " остаётся неподготовленной. Освободите место или отмените поставку.\n";
            return;
        }
        note->setStatus(DeliveryNoteStatus::Expected);
        std::cout << "Места подготовлены.\n\n";
    }

    // Кладовщик сканирует товар и вводит фактическое количество; при расхождении оператор решает, что делать.
    std::cout << "Сканирование и пересчёт (Enter — совпадает с накладной):\n";
    struct Decision {
        int actual;
        bool accept;
    };
    std::vector<Decision> decisions;
    for (const auto& item : note->getItems()) {
        scanProduct(item->getProduct());
        const int actual = console_.readInt("  «" + item->getProduct()->getName() + "», по накладной " +
                                   std::to_string(item->getExpectedQuantity()) + " шт. — привезли",
                                   0, 1000, item->getExpectedQuantity());
        bool accept = true;
        if (actual != item->getExpectedQuantity()) {
            accept = console_.readInt("    Расхождение! 1 — принять с расхождением, 2 — отклонить позицию", 1, 2, 1) == 1;
        }
        decisions.push_back({actual, accept});
    }

    printMethodsHeader();
    std::cout << "WarehouseFacade::receiveDelivery: приёмка по накладной " << note->getNumber() << ".\n";
    auto delivery = std::make_shared<Delivery>(nextId_++, note);
    deliveries_.push_back(delivery);
    delivery->arrive();
    note->setStatus(DeliveryNoteStatus::Received);

    int batchesWaiting = 0;
    for (std::size_t index = 0; index < note->getItems().size(); ++index) {
        DeliveryNoteItem* item = note->getItems()[index].get();
        const Decision& decision = decisions[index];
        Product* product = item->getProduct();

        item->setActualQuantity(decision.actual);
        const int difference = item->calculateDifference();
        for (const auto& reservation : item->getReservations()) {
            warehouse_->release(reservation.address, reservation.volume);   // резерв снимается после приёмки
        }

        if (!decision.accept) {
            item->reject();
            addNotification(note->createNotification(
                nextId_++, "позиция «" + product->getName() + "» отклонена", "Оператор"));
            continue;
        }
        if (difference != 0) {
            addNotification(note->createNotification(
                nextId_++, "расхождение по «" + product->getName() + "»: ожидалось " +
                    std::to_string(item->getExpectedQuantity()) + ", получено " +
                    std::to_string(decision.actual) + " шт.", "Кладовщик"));
        }
        if (decision.actual == 0) {
            continue;
        }

        // Партия создаётся по фактическому количеству и ждёт размещения в зоне приёмки.
        auto batch = std::make_shared<GoodsBatch>(nextId_++, *product, decision.actual);
        batch->receive();
        if (warehouse_->receive(batch)) {
            ++batchesWaiting;
        } else if (!warehouse_->placeBatch(batch)) {
            item->reject();
            addNotification(note->createNotification(
                nextId_++, "нет места для «" + product->getName() + "», позиция не принята", "Оператор"));
        }
    }

    const bool quantityOk = note->checkQuantity();
    note->setStatus(quantityOk ? DeliveryNoteStatus::Completed : DeliveryNoteStatus::Discrepancy);
    if (quantityOk) {
        delivery->accept();
        addNotification(note->createNotification(nextId_++, "принята", "Оператор"));
    } else {
        delivery->acceptWithDiscrepancy();
        addNotification(note->createNotification(nextId_++, "принята с расхождением", "Оператор"));
    }
    if (batchesWaiting > 0) {
        addNotification("Партий в зоне приёмки ждут размещения: " + std::to_string(batchesWaiting),
                        "Размещение", "Кладовщик");
    }

    note->printInfo();
    delivery->printInfo();

    std::cout << "\nИтог: поставка " << note->getNumber() << " — "
              << (quantityOk ? "принята" : "принята с расхождением")
              << "; партий ждут размещения (пункт 3): " << batchesWaiting << ".\n";
}

void WarehouseFacade::cancelDelivery() {
    std::cout << "WarehouseFacade::cancelDelivery: вызван.\n";
    const std::shared_ptr<DeliveryNote> note = chooseExpectedNote();
    if (!note) {
        return;
    }

    printMethodsHeader();
    std::cout << "WarehouseFacade::cancelDelivery: отмена поставки " << note->getNumber() << ".\n";
    for (const auto& item : note->getItems()) {
        for (const auto& reservation : item->getReservations()) {
            warehouse_->release(reservation.address, reservation.volume);
        }
    }
    addNotification(note->createNotification(nextId_++, "отменена, резерв ячеек снят", "Оператор"));
    deliveryNotes_.erase(std::remove(deliveryNotes_.begin(), deliveryNotes_.end(), note), deliveryNotes_.end());

    std::cout << "\nИтог: поставка " << note->getNumber() << " отменена.\n";
}

void WarehouseFacade::checkDeliveryDates() {
    std::cout << "WarehouseFacade::checkDeliveryDates: вызван.\n";
    std::cout << "WarehouseFacade::checkDeliveryDates: проверка сроков ожидаемых поставок.\n";

    const std::vector<std::shared_ptr<DeliveryNote>> expected = getExpectedNotes();
    if (expected.empty()) {
        std::cout << "\nИтог: ожидаемых поставок нет.\n";
        return;
    }

    const int today = dateKey(currentDate());
    int overdue = 0;
    for (const auto& note : expected) {
        note->printInfo();
        const int due = dateKey(note->getDueDate());
        if (due < today) {
            ++overdue;
            addNotification(note->createNotification(nextId_++, "срок поставки " + note->getDueDate() +
                                                     " истёк", "Менеджер"));
        } else if (due == today) {
            addNotification(note->createNotification(nextId_++, "ожидается сегодня", "Оператор"));
        } else {
            std::cout << "WarehouseFacade::checkDeliveryDates: " << note->getNumber() << " — срок не истёк.\n";
        }
    }
    std::cout << "\nИтог: ожидается поставок " << expected.size() << ", просрочено " << overdue << ".\n";
}

// ---------- 3. Размещение ----------

void WarehouseFacade::placeGoods() {
    console_.printScenarioTitle("3. Размещение товара");
    std::cout << "WarehouseFacade::placeGoods: вызван.\n";

    // Копия списка: при размещении партии удаляются из зоны приёмки.
    const auto waiting = warehouse_->waiting();
    if (waiting.empty()) {
        std::cout << "Нет партий, ожидающих размещения. Сначала примите поставку (пункт 2).\n";
        return;
    }

    std::cout << "Партии в зоне приёмки:\n";
    for (std::size_t index = 0; index < waiting.size(); ++index) {
        std::cout << "  " << (index + 1) << ". Партия #" << waiting[index].id << " «"
                  << waiting[index].product->getName() << "», " << waiting[index].quantity << " шт., "
                  << formatVolume(waiting[index].getVolume()) << " м³\n";
    }
    std::cout << "  0. Разместить все\n";
    const int choice = console_.readInt("Какую партию размещаем", 0, static_cast<int>(waiting.size()), 0);

    printMethodsHeader();
    int placed = 0;
    int total = 0;
    for (std::size_t index = 0; index < waiting.size(); ++index) {
        if (choice != 0 && static_cast<std::size_t>(choice - 1) != index) continue;
        const auto& batch = waiting[index];
        ++total;

        std::cout << "WarehouseFacade::placeGoods: размещение партии #" << batch.id << ".\n";
        auto cell = warehouse_->suggestCell(batch.getVolume());
        if (cell) {

            const bool confirmed = console_.readInt("Кладовщик: товар положен в ячейку " + cell->address +
                                           "? 1 — да, 2 — нет", 1, 2, 1) == 1;
            if (!confirmed) {
                std::cout << "WarehouseFacade::placeGoods: размещение не подтверждено, задание остаётся открытым.\n";
            } else if (warehouse_->putAway(batch.id, cell->address, batch.quantity, nextId_++)) {
                ++placed;
                std::cout << "WarehouseFacade::placeGoods: кладовщик подтвердил размещение в ячейке "
                          << cell->address << ".\n";
            }
            continue;
        }

        // Целиком партия не помещается ни в одну ячейку — раскладываем её по частям.
        std::cout << "WarehouseFacade::placeGoods: партия целиком не помещается, раскладываем по частям.\n";
        int left = batch.quantity;
        const double unit = batch.product->getUnitVolume();
        while (left > 0) {
            cell = warehouse_->suggestCell(unit);
            if (!cell) break;
            const int fit = std::min(left, static_cast<int>((cell->freeVolume() + 0.0001) / unit));
            if (!warehouse_->putAway(batch.id, cell->address, fit, nextId_++)) break;
            left -= fit;
        }
        if (left == 0) {
            ++placed;
            std::cout << "WarehouseFacade::placeGoods: партия #" << batch.id << " размещена по частям.\n";
        } else {
            addNotification("Нет места для " + std::to_string(left) + " шт. «" + batch.product->getName() +
                            "» (партия #" + std::to_string(batch.id) + "), они остаются в зоне приёмки",
                            "Размещение", "Кладовщик");
        }
    }
    std::cout << "\nИтог: размещено партий " << placed << " из " << total << ".\n";
}

// ---------- 4. Заказ ----------

void WarehouseFacade::cancelOrder(WarehouseOrder* order) {
    std::cout << "WarehouseFacade::cancelOrder: вызван.\n";
    printMethodsHeader();
    const std::string orderName = "Заказ #" + std::to_string(order->getId());
    std::cout << "WarehouseFacade::cancelOrder: отмена, " << orderName << ".\n";

    // Сначала планируем возврат всех единиц. При нехватке места склад и заказ не меняются.
    struct ReturnPart { std::string address; int quantity; };
    struct ReturnLine { OrderItem* item; std::vector<ReturnPart> parts; };
    double zoneFree = warehouse_->receivingFree();
    auto cells = warehouse_->cells();
    std::vector<ReturnLine> plan;
    for (const auto& item : order->getItems()) plan.push_back({item.get(), {}});
    // Сначала крупные единицы: мелкие легче поместить в оставшиеся зазоры.
    std::stable_sort(plan.begin(), plan.end(), [](const ReturnLine& a, const ReturnLine& b) {
        return a.item->getProduct()->getUnitVolume() > b.item->getProduct()->getUnitVolume();
    });
    for (auto& line : plan) {
        const double unit = line.item->getProduct()->getUnitVolume();
        int left = line.item->getPickedQuantity();
        const auto allocate = [&](const std::string& address, double free) {
            const int fit = std::min(left, static_cast<int>((std::max(0.0, free) + 0.0001) / unit));
            if (fit > 0) line.parts.push_back({address, fit});
            left -= fit;
            return fit * unit;
        };
        zoneFree -= allocate("", zoneFree);
        for (auto& cell : cells) {
            if (left == 0) break;
            cell.used += allocate(cell.address, cell.freeVolume());
        }
        if (left > 0) {
            std::cout << "Отмена отложена: для возврата недостаточно места. Заказ сохранён.\n";
            return;
        }
    }

    int returned = 0;
    for (const auto& line : plan) {
        const auto& pickedBatch = line.item->getPickedBatch();
        if (pickedBatch && pickedBatch->quantity > 0) {
            warehouse_->removeBatch(pickedBatch.get());
            pickedBatch->decreaseQuantity(pickedBatch->quantity, true);
        }
        for (const auto& part : line.parts) {
            auto batch = std::make_shared<GoodsBatch>(nextId_++, *line.item->getProduct(), part.quantity);
            if (part.address.empty()) warehouse_->receive(batch);
            else warehouse_->placeAt(part.address, batch);
            returned += part.quantity;
        }
    }

    shipments_.erase(std::remove_if(shipments_.begin(), shipments_.end(),
        [&](const std::unique_ptr<Shipment>& shipment) {
            if (shipment->getOrder() != order) return false;
            const auto& note = shipment->getDeliveryNote();
            deliveryNotes_.erase(std::remove(deliveryNotes_.begin(), deliveryNotes_.end(), note), deliveryNotes_.end());
            return true;
        }), shipments_.end());
    orders_.erase(std::remove_if(orders_.begin(), orders_.end(),
        [order](const std::unique_ptr<WarehouseOrder>& item) { return item.get() == order; }), orders_.end());
    addNotification(orderName + " отменён, возвращено на склад " + std::to_string(returned) + " шт.",
                    "Заказ", "Оператор");
    std::cout << "\nИтог: " << orderName << " отменён; товар (" << returned
              << " шт.) возвращён на склад.\n";
}

void WarehouseFacade::createOrder() {
    std::cout << "WarehouseFacade::createOrder: вызван.\n";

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
    std::cout << "WarehouseFacade::createOrder: создание заказа.\n";
    auto order = std::make_unique<WarehouseOrder>(++orderCounter_);
    for (const auto& line : lines) {
        order->addItem(std::make_unique<OrderItem>(nextId_++, line.first, line.second));
    }
    WarehouseOrder* orderPointer = order.get();
    orders_.push_back(std::move(order));
    pickOrder(orderPointer);
}

void WarehouseFacade::pickOrder(WarehouseOrder* order) {
    std::cout << "WarehouseFacade::pickOrder: комплектация заказа #" << order->getId() << ".\n";
    order->startPicking();

    int pickedNow = 0;
    for (const auto& item : order->getItems()) {
        Product* product = item->getProduct();
        int need = item->getQuantity() - item->getPickedQuantity();
        if (need <= 0) continue;

        // Определяем, где лежит товар, и отбираем его из партий по очереди.
        for (const auto& batch : warehouse_->findBatches(*product)) {
            if (need == 0) break;
            const int take = std::min(need, batch.available);
            if (take <= 0) continue;

            std::cout << "WarehouseFacade::pickOrder: задание кладовщику — взять " << take << " шт., место: "
                      << batch.place << ".\n";
            const int picked = console_.readInt("Кладовщик: сколько отобрано (меньше — нехватка или брак)", 0, take, take);
            if (picked < take) {
                addNotification("Заказ #" + std::to_string(order->getId()) + ": отобрано " + std::to_string(picked) +
                                " из " + std::to_string(take) + " шт. «" + product->getName() + "» (" +
                                batch.place + ")", "Заказ", "Оператор");
            }
            if (picked == 0 || !warehouse_->pick(batch.id, picked)) continue;

            item->addBatch(batch.id);
            item->pick(picked);
            need -= picked;
            pickedNow += picked;
        }
        if (need > 0) {
            addNotification("Заказ #" + std::to_string(order->getId()) + ": не хватает " +
                            std::to_string(need) + " шт. «" + product->getName() + "»", "Заказ", "Оператор");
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

// ---------- 5. Инвентаризация ----------

void WarehouseFacade::startStocktake() {
    console_.printScenarioTitle("5. Инвентаризация");
    std::cout << "WarehouseFacade::startStocktake: вызван.\n";

    struct CheckLine {
        std::string address;
        BatchView batch;
        int actual;
        StocktakeItem* item = nullptr;
    };
    StocktakeSession* session = !stocktakes_.empty() && stocktakes_.back()->inProgress()
        ? stocktakes_.back().get() : nullptr;
    std::vector<CheckLine> snapshot;
    for (const auto& cell : warehouse_->cells()) {
        for (const auto& batch : cell.batches) snapshot.push_back({cell.address, batch, batch.quantity});
    }
    std::vector<CheckLine> lines;
    std::vector<StocktakeItem*> missing;
    if (session) {
        std::cout << "Продолжаем инвентаризацию #" << session->getId() << ".\n";
        for (const auto& item : session->getItems()) {
            if (item->isChecked()) continue;
            const auto line = std::find_if(snapshot.begin(), snapshot.end(), [&item](const CheckLine& entry) {
                return entry.batch.id == item->getBatchId();
            });
            if (line == snapshot.end()) missing.push_back(item.get());
            else {
                lines.push_back(*line);
                lines.back().item = item.get();
            }
        }
    } else {
        lines = std::move(snapshot);
        if (lines.empty()) {
            std::cout << "В ячейках нет товара — проверять нечего.\n";
            return;
        }
    }

    std::cout << "Пересчитайте товар. Enter — совпадает с учётом, -1 — ячейку проверить не удалось.\n"
              << "Недостача списывается, излишек оприходуется.\n";
    bool saved = lines.empty();
    while (!saved) {
        for (auto& line : lines) {
            line.actual = console_.readInt("  " + line.address + ", «" + line.batch.product->getName() +
                                  "», по учёту " + std::to_string(line.batch.quantity) + " шт.",
                                  -1, 10000, line.batch.quantity);
        }
        saved = console_.readInt("Сохранить результаты? 1 — да, 2 — ввести заново", 1, 2, 1) == 1;
    }

    printMethodsHeader();
    if (!session) {
        auto newSession = std::make_unique<StocktakeSession>(++stocktakeCounter_);
        session = newSession.get();
        session->start();
        stocktakes_.push_back(std::move(newSession));
    }
    for (auto* item : missing) item->excludeMissingBatch();

    struct Correction { const CheckLine* line; StocktakeItem* item; };
    std::vector<Correction> corrections;
    for (const auto& line : lines) {
        StocktakeItem* item = line.item;
        if (!item) {
            item = session->addItem(std::make_unique<StocktakeItem>(
                nextId_++, line.batch.product, line.address, line.batch.quantity, line.batch.id));
        } else {
            item->updateSnapshot(line.address, line.batch.quantity);
        }
        line.batch.product->printInfo();
        if (line.actual < 0) {
            item->markForRecheck();
            continue;
        }
        item->setActualQuantity(line.actual);
        if (item->calculateDifference() != 0) corrections.push_back({&line, item});
    }

    const auto apply = [&](const Correction& correction, bool fits) {
        const auto& line = *correction.line;
        auto* item = correction.item;
        if (!fits || !warehouse_->reconcile(line.address, line.batch.id, line.actual)) {
            addNotification(item->createNotification(nextId_++));
            item->markForRecheck();
            std::cout << "Излишек превышает вместимость: нужен повторный пересчёт.\n";
            return;
        }
        addNotification(item->createNotification(nextId_++));
        std::cout << "WarehouseFacade::startStocktake: " << line.address << " — "
                  << (item->getDifference() < 0 ? "недостача списана" : "излишек оприходован") << ".\n";
    };

    // Недостачи освобождают место. Затем весь излишек по адресу проверяется одной суммой,
    // чтобы порядок строк не решал, какой партии достанется свободный объём.
    std::map<std::string, double> excessByCell;
    for (const auto& correction : corrections) {
        const auto& line = *correction.line;
        const int difference = correction.item->getDifference();
        if (difference < 0) apply(correction, true);
        else excessByCell[line.address] += difference * line.batch.product->getUnitVolume();
    }
    std::map<std::string, bool> fitsByCell;
    for (const auto& cell : warehouse_->cells()) {
        const auto excess = excessByCell.find(cell.address);
        if (excess != excessByCell.end()) fitsByCell[cell.address] = excess->second <= cell.freeVolume() + 0.0001;
    }
    for (const auto& correction : corrections) {
        if (correction.item->getDifference() > 0) apply(correction, fitsByCell[correction.line->address]);
    }

    const auto& items = session->getItems();
    const auto skipped = std::count_if(items.begin(), items.end(), [](const auto& item) { return !item->isChecked(); });
    const auto differences = std::count_if(items.begin(), items.end(), [](const auto& item) { return item->getDifference() != 0; });
    const bool complete = session->isComplete();
    if (complete) {
        session->finish();
        addNotification("Инвентаризация #" + std::to_string(session->getId()) + " завершена, расхождений: " +
                        std::to_string(differences), "Инвентаризация", "Оператор");
    } else {
        addNotification("Инвентаризация #" + std::to_string(session->getId()) +
                        " не завершена: есть непроверенные ячейки", "Инвентаризация", "Оператор");
    }
    session->printInfo();

    std::cout << "\nИтог: позиций " << items.size() << ", проверено " << items.size() - skipped
              << ", расхождений " << differences
              << (complete ? ", инвентаризация завершена.\n" : ", инвентаризация НЕ завершена.\n");
}

// ---------- 6. Отгрузка ----------

void WarehouseFacade::createShipment() {
    console_.printScenarioTitle("6. Отгрузка товара");
    std::cout << "WarehouseFacade::createShipment: вызван.\n";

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
            std::cout << " «" << item->getProduct()->getName() << "» " << item->getPickedQuantity()
                      << " из " << item->getQuantity() << " шт.;";
        }
        std::cout << "\n";
    }
    WarehouseOrder* order = candidates[static_cast<std::size_t>(
        console_.readInt("Номер в списке", 1, static_cast<int>(candidates.size()), std::max(defaultNumber, 1)) - 1)];

    printMethodsHeader();
    const std::string orderName = "Заказ #" + std::to_string(order->getId());
    std::cout << "WarehouseFacade::createShipment: оформление отгрузки, " << orderName << ".\n";

    if (!order->checkCompleteness()) {
        addNotification(orderName + " нельзя отгрузить: заказ не укомплектован", "Отгрузка", "Менеджер");
        std::cout << "\nИтог: " << orderName << " не отгружен — сначала дособерите его (пункт 4).\n";
        return;
    }

    // Сначала считываем факты всех позиций. Обрыв ввода не меняет партии и накладную.
    std::vector<int> actuals;
    double actualVolume = 0.0;
    double alreadyStaged = 0.0;
    bool hasDiscrepancy = false;
    for (const auto& item : order->getItems()) {
        const int picked = item->getPickedQuantity();
        const auto* product = item->getProduct();
        const int actual = console_.readInt("Кладовщик: подготовлено к отправке «" + product->getName() +
                                          "», шт. (меньше — брак)", 0, picked, picked);
        actuals.push_back(actual);
        actualVolume += actual * product->getUnitVolume();
        hasDiscrepancy = hasDiscrepancy || actual < picked;
        const auto& batch = item->getPickedBatch();
        if (batch && warehouse_->isShipping(*batch)) alreadyStaged += batch->getVolume();
    }

    // У заказа одна отгрузка: если её уже оформляли, но не подтвердили — продолжаем её.
    Shipment* shipment = nullptr;
    for (const auto& existing : shipments_) {
        if (existing->getOrder() == order) shipment = existing.get();
    }
    if (shipment == nullptr) {
        shipments_.push_back(std::make_unique<Shipment>(++shipmentCounter_, order));
        shipment = shipments_.back().get();

        // Исходящая накладная: товары и ожидаемое количество, связана с заказом через отгрузку.
        auto note = std::make_shared<DeliveryNote>(nextId_++, formatNumber("РН-", ++outgoingCounter_),
                                                   "расходная", currentDate());
        for (const auto& orderItem : order->getItems()) {
            note->addItem(std::make_unique<DeliveryNoteItem>(nextId_++, orderItem->getProduct(),
                                                             orderItem->getQuantity()));
            shipment->addItem(std::make_unique<ShipmentItem>(nextId_++, orderItem->getProduct(), orderItem.get(),
                                                             orderItem->getQuantity(), 0));
        }
        deliveryNotes_.push_back(note);
        shipment->setDeliveryNote(note);
    } else {
        std::cout << "WarehouseFacade::createShipment: продолжаем ранее оформленную отгрузку.\n";
    }
    const std::shared_ptr<DeliveryNote>& note = shipment->getDeliveryNote();

    const bool direct = warehouse_->needsDirectLoading(actualVolume);
    bool allPrepared = warehouse_->canStageShipment(actualVolume, alreadyStaged);
    // Сначала применяем уменьшения уже размещённых партий, чтобы освободить объём.
    for (std::size_t index = 0; index < actuals.size(); ++index) {
        auto* item = order->getItems()[index].get();
        const int brought = actuals[index];
        const int missing = item->getPickedQuantity() - brought;
        if (missing > 0) {
            item->cancelPick(missing);
            addNotification(orderName + ": при отгрузке «" + item->getProduct()->getName() +
                            "» обнаружено " + std::to_string(missing) + " шт. брака, нужно дособрать",
                            "Отгрузка", "Оператор");
        }
        const auto& batch = item->getPickedBatch();
        if (batch && brought < batch->quantity) warehouse_->stage(batch, brought);
        shipment->getItems()[index]->setActualQuantity(brought);
        note->getItems()[index]->setActualQuantity(brought);
    }

    // При нехватке места не занимаем буфер частью нового заказа. Прямая загрузка
    // не меняет местоположение товара до подтверждения оператора.
    if (allPrepared && !direct) {
        for (std::size_t index = 0; index < actuals.size(); ++index) {
            const int brought = actuals[index];
            if (brought == 0) continue;
            auto* item = order->getItems()[index].get();
            auto batch = item->getPickedBatch();
            if (!batch) {
                batch = std::make_shared<GoodsBatch>(nextId_++, *item->getProduct(), brought);
                batch->reserveQuantity(brought);
            }
            if (warehouse_->stage(batch, brought)) {
                if (!item->getPickedBatch()) item->setPickedBatch(batch);
            } else {
                allPrepared = false;
            }
        }
    }

    bool shipped = false;
    const bool ready = shipment->checkReadiness(allPrepared);
    if (hasDiscrepancy) {
        // Расхождение: запись о нём и дополнительная проверка — заказ возвращается на комплектацию.
        note->setStatus(DeliveryNoteStatus::Discrepancy);
        for (const auto& item : shipment->getItems()) {
            if (!item->isCorrect()) addNotification(item->createNotification(nextId_++));
        }
        order->startPicking();
        std::cout << "WarehouseFacade::createShipment: заказ возвращён на комплектацию (пункт 4), "
                     "годный товар остаётся на складе.\n";
    } else if (!allPrepared) {
        const std::string reason = direct ? "прямая загрузка недоступна: зона занята другим заказом"
                                          : "в зоне отгрузки нет места для всего заказа";
        std::cout << "Отгрузка отложена: " << reason << ".\n";
        addNotification(orderName + ": " + reason, "Отгрузка", "Оператор");
    } else if (ready) {
        if (direct) std::cout << "Заказ больше зоны отгрузки. После подтверждения товар загрузят прямо в транспорт.\n";
        const bool confirmed =
            console_.readInt("Оператор: товар и документы проверены, подтвердить отгрузку? 1 — да, 2 — нет", 1, 2, 1) == 1;
        if (confirmed) {
            shipped = shipment->dispatch(*warehouse_);
            if (shipped) {
                addNotification(orderName + " отгружен по накладной " + note->getNumber(), "Отгрузка", "Менеджер");
            }
        } else {
            std::cout << "WarehouseFacade::createShipment: отгрузка не подтверждена, "
                      << (direct ? "товар остаётся на складе.\n" : "товар остаётся в зоне отгрузки.\n");
        }
    }
    note->printInfo();
    shipment->printInfo();

    std::cout << "\nИтог: " << orderName << (shipped ? " отгружен." : " не отгружен.") << "\n";
}

// ---------- 7. Уведомления ----------

void WarehouseFacade::showNotifications() {
    console_.printScenarioTitle("7. Уведомления");
    std::cout << "WarehouseFacade::showNotifications: вызван.\n";
    if (notifications_.empty()) {
        std::cout << "Уведомлений пока нет.\n";
        return;
    }
    std::cout << "* — новое уведомление\n\n";
    for (const auto& notification : notifications_) {
        notification->printInfo();
        notification->markAsRead();
    }
}

std::vector<OrderChoice> WarehouseFacade::openOrders() const {
    std::vector<OrderChoice> result;
    for (const auto& order : orders_) {
        if (order->getStatus() == OrderStatus::Shipped) continue;
        std::ostringstream label;
        label << "Заказ #" << order->getId() << " (" << WarehouseOrder::statusText(order->getStatus()) << ")";
        for (const auto& item : order->getItems())
            label << " «" << item->getProduct()->getName() << "» " << item->getPickedQuantity()
                  << " из " << item->getQuantity() << " шт.";
        result.push_back({order->getId(), order->getStatus() == OrderStatus::Picking, label.str()});
    }
    return result;
}

void WarehouseFacade::continueOrder(int id, bool cancel) {
    for (const auto& order : orders_) {
        if (order->getId() != id || order->getStatus() == OrderStatus::Shipped) continue;
        if (cancel) cancelOrder(order.get());
        else if (order->getStatus() == OrderStatus::Picking) pickOrder(order.get());
        return;
    }
}

bool WarehouseFacade::acceptTransfer(const std::string& sku, int quantity) {
    if (quantity <= 0) return false;
    auto* product = catalog_.findBySku(sku);
    return product && warehouse_->receive(std::make_shared<GoodsBatch>(nextId_++, *product, quantity));
}

bool WarehouseFacade::sendTo(WarehouseFacade& target, const std::string& sku, int quantity) {
    if (&target == this || quantity <= 0) return false;
    auto* product = catalog_.findBySku(sku);
    if (!product) return false;
    const auto batches = warehouse_->findBatches(*product);
    int available = 0;
    for (const auto& batch : batches) available += batch.available;
    if (available < quantity) return false;

    // В однопользовательской модели проверенные остатки не меняются между шагами.
    if (!target.acceptTransfer(sku, quantity)) return false;
    int left = quantity;
    for (const auto& batch : batches) {
        const int take = std::min(left, batch.available);
        if (take > 0) warehouse_->pick(batch.id, take);
        left -= take;
        if (!left) break;
    }
    return true;
}

bool TransferFacade::transfer(WarehouseFacade& from, WarehouseFacade& to, const std::string& sku, int quantity) {
    return from.sendTo(to, sku, quantity);
}
