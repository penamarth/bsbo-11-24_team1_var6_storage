#include "warehouse_system.h"

#include <algorithm>
#include <cstdio>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <utility>

namespace {

const char* const kLine = "==================================================";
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

void clearScreen() {
    std::cout << "\033[2J\033[H";
}

} // namespace

WarehouseSystem::WarehouseSystem() {
    warehouse_ = std::make_unique<Warehouse>(1, "Центральный склад", "г. Москва, ул. Складская, 1");

    products_.push_back(std::make_unique<Product>(10, "Молоко 3,2%", "MLK-001", 0.02));
    products_.push_back(std::make_unique<Product>(11, "Мука пшеничная 2 кг", "FLR-002", 0.05));
    products_.push_back(std::make_unique<Product>(12, "Сахар 1 кг", "SGR-001", 0.03));

    // Начальные остатки, чтобы любой сценарий можно было показать сразу.
    auto milk = std::make_shared<GoodsBatch>(nextId_++, *products_[0], 6);
    warehouse_->placeBatch(milk);
    auto sugar = std::make_shared<GoodsBatch>(nextId_++, *products_[2], 4);
    warehouse_->placeBatch(sugar);
}

// ---------- Вывод на экран ----------

void WarehouseSystem::printStatusBar() const {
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

void WarehouseSystem::printScenarioTitle(const std::string& title) const {
    clearScreen();
    std::cout << kLine << "\n " << title << "\n" << kLine << "\n";
}

void WarehouseSystem::printClassChain(const std::vector<std::string>& chain) const {
    std::cout << "Цепочка вызовов:\n";
    for (std::size_t index = 0; index < chain.size(); ++index) {
        std::cout << (index == 0 ? "" : " -> ") << chain[index] << "\n";
    }
    std::cout << kThinLine << "\n";
}

void WarehouseSystem::printMethodsHeader() const {
    std::cout << "\n" << kThinLine << "\nРабота методов:\n";
}

void WarehouseSystem::printProducts() const {
    std::cout << "Товары:\n";
    for (std::size_t index = 0; index < products_.size(); ++index) {
        const Product& product = *products_[index];
        std::cout << "  " << (index + 1) << ". " << product.getName() << " (" << product.getSku()
                  << "), " << product.getUnitVolume() << " м³/шт.\n";
    }
}

// ---------- Ввод с клавиатуры ----------

bool WarehouseSystem::readLine(std::string& line) {
    if (inputClosed_ || !std::getline(std::cin, line)) {
        inputClosed_ = true;
        line.clear();
        return false;
    }
    // Убираем пробелы и \r (файлы, набранные в Windows).
    const auto first = line.find_first_not_of(" \t\r");
    const auto last = line.find_last_not_of(" \t\r");
    line = first == std::string::npos ? "" : line.substr(first, last - first + 1);
    return true;
}

int WarehouseSystem::readInt(const std::string& prompt, int minValue, int maxValue, int defaultValue) {
    while (true) {
        std::cout << prompt << " [" << minValue << "…" << maxValue
                  << ", Enter = " << defaultValue << "]: ";
        std::string line;
        if (!readLine(line) || line.empty()) {
            if (inputClosed_) std::cout << "\n";
            return defaultValue;
        }

        std::istringstream input(line);
        int value = 0;
        char extra = 0;
        if (input >> value && !(input >> extra) && value >= minValue && value <= maxValue) {
            return value;
        }
        std::cout << "  Ошибка: нужно целое число от " << minValue << " до " << maxValue << ".\n";
    }
}

Product* WarehouseSystem::chooseProduct(int defaultNumber) {
    const int number = readInt("  Номер товара", 1, static_cast<int>(products_.size()), defaultNumber);
    return products_[static_cast<std::size_t>(number - 1)].get();
}

void WarehouseSystem::waitForEnter() {
    if (inputClosed_) {
        return;
    }
    std::cout << "\n" << kThinLine << "\nНажмите Enter, чтобы вернуться в меню...";
    std::string line;
    readLine(line);
}

// ---------- Служебное ----------

void WarehouseSystem::addNotification(std::unique_ptr<Notification> notification) {
    notification->send();
    notifications_.push_back(std::move(notification));
}

void WarehouseSystem::addNotification(const std::string& message, const std::string& type, const std::string& role) {
    addNotification(std::make_unique<Notification>(nextId_++, message, type, role));
}

std::vector<std::shared_ptr<DeliveryNote>> WarehouseSystem::getExpectedNotes() const {
    std::vector<std::shared_ptr<DeliveryNote>> result;
    for (const auto& note : deliveryNotes_) {
        const bool waiting = note->getStatus() == DeliveryNoteStatus::Expected ||
                             note->getStatus() == DeliveryNoteStatus::Created;
        if (note->getType() == "приходная" && waiting) result.push_back(note);
    }
    return result;
}

std::shared_ptr<DeliveryNote> WarehouseSystem::chooseExpectedNote() {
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
        readInt("Номер в списке", 1, static_cast<int>(expected.size()), 1) - 1)];
}

int WarehouseSystem::countFreeUnits(double unitVolume) const {
    int units = 0;
    for (const auto& cell : warehouse_->cells()) {
        const double freeVolume = cell.capacity - cell.used - cell.reserved;
        if (freeVolume > 0.0) units += static_cast<int>((freeVolume + 0.0001) / unitVolume);
    }
    return units;
}

std::vector<WarehouseOrder*> WarehouseSystem::getOrdersWithStatus(OrderStatus status) const {
    std::vector<WarehouseOrder*> result;
    for (const auto& order : orders_) {
        if (order->getStatus() == status) result.push_back(order.get());
    }
    return result;
}

int WarehouseSystem::countUnreadNotifications() const {
    return static_cast<int>(std::count_if(notifications_.begin(), notifications_.end(),
        [](const std::unique_ptr<Notification>& notification) { return !notification->isRead(); }));
}

// ---------- Меню ----------

// ---------- 1. Структура склада ----------

void WarehouseSystem::showWarehouseStructure() const {
    printScenarioTitle("1. Структура склада");
    printClassChain({"WarehouseSystem", "Warehouse", "StorageCabinet", "Shelf", "StorageCell", "GoodsBatch"});
    std::cout << "WarehouseSystem::showWarehouseStructure: вызывается инвентаризация склада.\n\n";
    warehouse_->inventory();

    // Отобранный по заказам товар уже не в ячейках, но ещё не в зоне отгрузки.
    bool header = false;
    for (const auto& order : orders_) {
        if (order->getStatus() == OrderStatus::Shipped) continue;
        for (const auto& item : order->getItems()) {
            const int inZone = item->getPickedBatch() ? item->getPickedBatch()->quantity : 0;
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

void WarehouseSystem::registerDelivery() {
    printClassChain({"WarehouseSystem", "DeliveryNote", "DeliveryNoteItem", "Warehouse", "StorageCell"});

    const std::string number = formatNumber("ПН-", deliveryCounter_ + 1);
    std::cout << "Регистрация поставки " << number << " (Enter — значение по умолчанию).\n";
    printProducts();
    const int positions = readInt("Сколько позиций в накладной", 1, 3, 1);
    std::vector<std::pair<Product*, int>> lines;
    for (int index = 0; index < positions; ++index) {
        std::cout << "Позиция " << (index + 1) << ":\n";
        Product* product = chooseProduct(index + 1);
        const int quantity = readInt("  Ожидаемое количество, шт.", 1, 300, 10);
        lines.emplace_back(product, quantity);
    }
    const int days = readInt("Срок поставки — через сколько дней", 0, 30, 3);

    printMethodsHeader();
    std::cout << "WarehouseSystem::registerDelivery: регистрация поставки " << number << ".\n";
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

bool WarehouseSystem::prepareItem(DeliveryNote& note, DeliveryNoteItem* item, std::string& prepared) {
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
    std::cout << "WarehouseSystem::prepareItem: в одну ячейку не помещается, резервируем несколько.\n";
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

void WarehouseSystem::scanProduct(const Product* product) {
    while (true) {
        std::cout << "  Отсканируйте «" << product->getName() << "» — артикул [Enter = " << product->getSku() << "]: ";
        std::string line;
        if (!readLine(line) || line.empty() || line == product->getSku()) {
            if (inputClosed_) std::cout << "\n";
            return;
        }
        std::cout << "  Ошибка: артикул " << line << " не совпадает с позицией накладной, отсканируйте ещё раз.\n";
    }
}

void WarehouseSystem::receiveDelivery() {
    printClassChain({"WarehouseSystem", "DeliveryNote", "DeliveryNoteItem", "Delivery", "GoodsBatch", "StorageCell"});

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
        const int actual = readInt("  «" + item->getProduct()->getName() + "», по накладной " +
                                   std::to_string(item->getExpectedQuantity()) + " шт. — привезли",
                                   0, 1000, item->getExpectedQuantity());
        bool accept = true;
        if (actual != item->getExpectedQuantity()) {
            accept = readInt("    Расхождение! 1 — принять с расхождением, 2 — отклонить позицию", 1, 2, 1) == 1;
        }
        decisions.push_back({actual, accept});
    }

    printMethodsHeader();
    std::cout << "WarehouseSystem::receiveDelivery: приёмка по накладной " << note->getNumber() << ".\n";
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
            note->setStatus(DeliveryNoteStatus::Discrepancy);   // запись о расхождении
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

    // Все позиции обработаны — накладная завершена.
    const bool quantityOk = note->checkQuantity();
    note->setStatus(DeliveryNoteStatus::Completed);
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

void WarehouseSystem::cancelDelivery() {
    printClassChain({"WarehouseSystem", "DeliveryNote", "DeliveryNoteItem", "StorageCell"});
    const std::shared_ptr<DeliveryNote> note = chooseExpectedNote();
    if (!note) {
        return;
    }

    printMethodsHeader();
    std::cout << "WarehouseSystem::cancelDelivery: отмена поставки " << note->getNumber() << ".\n";
    for (const auto& item : note->getItems()) {
        for (const auto& reservation : item->getReservations()) {
            warehouse_->release(reservation.address, reservation.volume);
        }
    }
    addNotification(note->createNotification(nextId_++, "отменена, резерв ячеек снят", "Оператор"));
    deliveryNotes_.erase(std::remove(deliveryNotes_.begin(), deliveryNotes_.end(), note), deliveryNotes_.end());

    std::cout << "\nИтог: поставка " << note->getNumber() << " отменена.\n";
}

void WarehouseSystem::checkDeliveryDates() {
    printClassChain({"WarehouseSystem", "DeliveryNote", "Notification"});
    std::cout << "WarehouseSystem::checkDeliveryDates: проверка сроков ожидаемых поставок.\n";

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
            std::cout << "WarehouseSystem::checkDeliveryDates: " << note->getNumber() << " — срок не истёк.\n";
        }
    }
    std::cout << "\nИтог: ожидается поставок " << expected.size() << ", просрочено " << overdue << ".\n";
}

// ---------- 3. Размещение ----------

void WarehouseSystem::placeGoods() {
    printScenarioTitle("3. Размещение товара");
    printClassChain({"WarehouseSystem", "Warehouse", "StorageCabinet", "Shelf", "StorageCell", "GoodsBatch"});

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
    const int choice = readInt("Какую партию размещаем", 0, static_cast<int>(waiting.size()), 0);

    printMethodsHeader();
    int placed = 0;
    int total = 0;
    for (std::size_t index = 0; index < waiting.size(); ++index) {
        if (choice != 0 && static_cast<std::size_t>(choice - 1) != index) continue;
        const auto& batch = waiting[index];
        ++total;

        std::cout << "WarehouseSystem::placeGoods: размещение партии #" << batch.id << ".\n";
        auto cell = warehouse_->suggestCell(batch.getVolume());
        if (cell) {

            const bool confirmed = readInt("Кладовщик: товар положен в ячейку " + cell->address +
                                           "? 1 — да, 2 — нет", 1, 2, 1) == 1;
            if (!confirmed) {
                std::cout << "WarehouseSystem::placeGoods: размещение не подтверждено, задание остаётся открытым.\n";
            } else if (warehouse_->putAway(batch.id, cell->address, batch.quantity, nextId_++)) {
                ++placed;
                std::cout << "WarehouseSystem::placeGoods: кладовщик подтвердил размещение в ячейке "
                          << cell->address << ".\n";
            }
            continue;
        }

        // Целиком партия не помещается ни в одну ячейку — раскладываем её по частям.
        std::cout << "WarehouseSystem::placeGoods: партия целиком не помещается, раскладываем по частям.\n";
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
            std::cout << "WarehouseSystem::placeGoods: партия #" << batch.id << " размещена по частям.\n";
        } else {
            addNotification("Нет места для " + std::to_string(left) + " шт. «" + batch.product->getName() +
                            "» (партия #" + std::to_string(batch.id) + "), они остаются в зоне приёмки",
                            "Размещение", "Кладовщик");
        }
    }
    std::cout << "\nИтог: размещено партий " << placed << " из " << total << ".\n";
}

// ---------- 4. Заказ ----------

void WarehouseSystem::cancelOrder(WarehouseOrder* order) {
    printClassChain({"WarehouseSystem", "WarehouseOrder", "OrderItem", "GoodsBatch", "BufferZone"});
    printMethodsHeader();
    const std::string orderName = "Заказ #" + std::to_string(order->getId());
    std::cout << "WarehouseSystem::cancelOrder: отмена, " << orderName << ".\n";

    // Уже отобранный товар возвращается на склад через зону приёмки.
    // Сначала планируем все позиции. При нехватке места заказ сохраняется целиком.
    double zoneFree = warehouse_->receivingFree();
    auto cells = warehouse_->cells();
    std::vector<std::string> destinations;
    for (const auto& item : order->getItems()) {
        const double volume = item->getPickedQuantity() * item->getProduct()->getUnitVolume();
        std::string address;
        if (zoneFree + 0.0001 >= volume) {
            zoneFree -= volume;
        } else {
            auto cell = std::find_if(cells.begin(), cells.end(), [volume](const CellView& place) {
                return place.freeVolume() + 0.0001 >= volume;
            });
            if (cell == cells.end()) {
                std::cout << "Отмена отложена: для возврата недостаточно места. Заказ сохранён.\n";
                return;
            }
            cell->used += volume;
            address = cell->address;
        }
        destinations.push_back(address);
    }
    std::size_t index = 0;
    int returned = 0;
    for (const auto& item : order->getItems()) {
        const auto& address = destinations[index++];
        const int picked = item->getPickedQuantity();
        if (picked == 0) continue;
        Product* product = item->getProduct();

        // Если товар уже перенесли в зону отгрузки, забираем его оттуда.
        const std::shared_ptr<GoodsBatch>& pickedBatch = item->getPickedBatch();
        if (pickedBatch && pickedBatch->quantity > 0) {
            warehouse_->removeBatch(pickedBatch.get());
            pickedBatch->decreaseQuantity(pickedBatch->quantity, true);
        }
        auto batch = std::make_shared<GoodsBatch>(nextId_++, *product, picked);
        if (address.empty()) warehouse_->receive(batch);
        else warehouse_->placeAt(address, batch);
        returned += picked;
    }

    shipments_.erase(std::remove_if(shipments_.begin(), shipments_.end(),
        [order](const std::unique_ptr<Shipment>& shipment) { return shipment->getOrder() == order; }),
        shipments_.end());
    orders_.erase(std::remove_if(orders_.begin(), orders_.end(),
        [order](const std::unique_ptr<WarehouseOrder>& item) { return item.get() == order; }), orders_.end());
    addNotification(orderName + " отменён, возвращено на склад " + std::to_string(returned) + " шт.",
                    "Заказ", "Оператор");
    std::cout << "\nИтог: " << orderName << " отменён; товар (" << returned
              << " шт.) возвращён на склад.\n";
}

void WarehouseSystem::createOrder() {
    printClassChain({"WarehouseSystem", "WarehouseOrder", "OrderItem", "GoodsBatch", "StorageCell"});

    std::cout << "Новый заказ (Enter — значение по умолчанию).\n";
    printProducts();
    const int positions = readInt("Сколько позиций в заказе", 1, 3, 1);
    std::vector<std::pair<Product*, int>> lines;
    for (int index = 0; index < positions; ++index) {
        std::cout << "Позиция " << (index + 1) << ":\n";
        Product* product = chooseProduct(index + 1);
        const int quantity = readInt("  Количество, шт.", 1, 1000, 4);
        lines.emplace_back(product, quantity);
    }

    printMethodsHeader();
    std::cout << "WarehouseSystem::createOrder: создание заказа.\n";
    auto order = std::make_unique<WarehouseOrder>(++orderCounter_);
    for (const auto& line : lines) {
        order->addItem(std::make_unique<OrderItem>(nextId_++, line.first, line.second));
    }
    WarehouseOrder* orderPointer = order.get();
    orders_.push_back(std::move(order));
    pickOrder(orderPointer);
}

void WarehouseSystem::pickOrder(WarehouseOrder* order) {
    std::cout << "WarehouseSystem::pickOrder: комплектация заказа #" << order->getId() << ".\n";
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

            std::cout << "WarehouseSystem::pickOrder: задание кладовщику — взять " << take << " шт., место: "
                      << batch.place << ".\n";
            const int picked = readInt("Кладовщик: сколько отобрано (меньше — нехватка или брак)", 0, take, take);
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

void WarehouseSystem::startStocktake() {
    printScenarioTitle("5. Инвентаризация");
    printClassChain({"WarehouseSystem", "StocktakeSession", "StocktakeItem", "StorageCell", "Product"});

    // Что лежит в ячейках по данным учёта.
    struct CheckLine {
        std::string address;
        BatchView batch;
        int actual;
    };
    std::vector<CheckLine> lines;
    for (const auto& cell : warehouse_->cells()) {
        for (const auto& batch : cell.batches) lines.push_back({cell.address, batch, batch.quantity});
    }
    if (lines.empty()) {
        std::cout << "В ячейках нет товара — проверять нечего.\n";
        return;
    }

    std::cout << "Пересчитайте товар. Enter — совпадает с учётом, -1 — ячейку проверить не удалось.\n"
              << "Недостача списывается, излишек оприходуется.\n";
    bool saved = false;
    while (!saved) {
        for (auto& line : lines) {
            line.actual = readInt("  " + line.address + ", «" + line.batch.product->getName() +
                                  "», по учёту " + std::to_string(line.batch.quantity) + " шт.",
                                  -1, 10000, line.batch.quantity);
        }
        saved = readInt("Сохранить результаты? 1 — да, 2 — ввести заново", 1, 2, 1) == 1;
    }

    printMethodsHeader();
    std::cout << "WarehouseSystem::startStocktake: запуск инвентаризации.\n";
    auto session = std::make_unique<StocktakeSession>(++stocktakeCounter_);
    session->start();

    int differences = 0;
    int skipped = 0;
    for (const auto& line : lines) {
        StocktakeItem* item = session->addItem(std::make_unique<StocktakeItem>(
            nextId_++, line.batch.product, line.address, line.batch.quantity));
        line.batch.product->printInfo();
        if (line.actual < 0) {
            item->markForRecheck();
            ++skipped;
            continue;
        }
        item->setActualQuantity(line.actual);
        if (item->calculateDifference() == 0) continue;

        if (!warehouse_->reconcile(line.address, line.batch.id, line.actual)) {
            addNotification(item->createNotification(nextId_++));
            item->markForRecheck();
            ++differences;
            ++skipped;
            std::cout << "Излишек превышает вместимость: нужен повторный пересчёт.\n";
            continue;
        }
        ++differences;
        addNotification(item->createNotification(nextId_++));
        std::cout << "WarehouseSystem::startStocktake: " << line.address << " — "
                  << (item->getDifference() < 0 ? "недостача списана" : "излишек оприходован") << ".\n";
    }

    const bool complete = session->isComplete();
    if (complete) {
        session->finish();
        addNotification("Инвентаризация #" + std::to_string(stocktakeCounter_) + " завершена, расхождений: " +
                        std::to_string(differences), "Инвентаризация", "Оператор");
    } else {
        addNotification("Инвентаризация #" + std::to_string(stocktakeCounter_) +
                        " не завершена: есть непроверенные ячейки", "Инвентаризация", "Оператор");
    }
    session->printInfo();
    stocktakes_.push_back(std::move(session));

    std::cout << "\nИтог: позиций " << lines.size() << ", проверено " << lines.size() - skipped
              << ", расхождений " << differences
              << (complete ? ", инвентаризация завершена.\n" : ", инвентаризация НЕ завершена.\n");
}

// ---------- 6. Отгрузка ----------

void WarehouseSystem::createShipment() {
    printScenarioTitle("6. Отгрузка товара");
    printClassChain({"WarehouseSystem", "WarehouseOrder", "Shipment", "DeliveryNote", "ShipmentItem", "GoodsBatch", "BufferZone"});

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
        readInt("Номер в списке", 1, static_cast<int>(candidates.size()), std::max(defaultNumber, 1)) - 1)];

    printMethodsHeader();
    const std::string orderName = "Заказ #" + std::to_string(order->getId());
    std::cout << "WarehouseSystem::createShipment: оформление отгрузки, " << orderName << ".\n";

    if (!order->checkCompleteness()) {
        addNotification(orderName + " нельзя отгрузить: заказ не укомплектован", "Отгрузка", "Менеджер");
        std::cout << "\nИтог: " << orderName << " не отгружен — сначала дособерите его (пункт 4).\n";
        return;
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
        std::cout << "WarehouseSystem::createShipment: продолжаем ранее оформленную отгрузку.\n";
    }
    const std::shared_ptr<DeliveryNote>& note = shipment->getDeliveryNote();

    bool allInZone = true;
    for (std::size_t index = 0; index < order->getItems().size(); ++index) {
        OrderItem* orderItem = order->getItems()[index].get();
        Product* product = orderItem->getProduct();
        const int picked = orderItem->getPickedQuantity();

        // Собранный товар оформляется партией (или дополняется, если заказ дособирали).
        std::shared_ptr<GoodsBatch> batch = orderItem->getPickedBatch();
        if (!batch) {
            batch = std::make_shared<GoodsBatch>(nextId_++, *product, picked);
            batch->reserveQuantity(picked);
            orderItem->setPickedBatch(batch);
        } else if (batch->quantity < picked) {
            const int added = picked - batch->quantity;
            batch->changeQuantity(picked);
            batch->reserveQuantity(added);
        }

        // Кладовщик переносит товар в зону отгрузки и вводит фактическое количество.
        const int brought = readInt("Кладовщик: перенесено в зону отгрузки «" + product->getName() +
                                    "», шт. (меньше — брак)", 0, picked, picked);
        if (brought < picked) {
            const int missing = picked - brought;
            batch->decreaseQuantity(missing, true);   // повреждённый товар списывается
            orderItem->cancelPick(missing);
            addNotification("Заказ #" + std::to_string(order->getId()) + ": при отгрузке «" + product->getName() +
                            "» обнаружено " + std::to_string(missing) + " шт. брака, нужно дособрать",
                            "Отгрузка", "Оператор");
        }

        if (batch->quantity == 0) {
            warehouse_->removeBatch(batch.get());
        } else if (!warehouse_->isShipping(*batch) && batch->getVolume() > warehouse_->shippingCapacity()) {
            // Крупный заказ больше всей зоны — его грузят в транспорт сразу.
            std::cout << "WarehouseSystem::createShipment: «" << product->getName()
                      << "» больше зоны отгрузки, грузится сразу в транспорт.\n";
        } else if (!warehouse_->isShipping(*batch) && !warehouse_->stage(batch)) {
            allInZone = false;
            addNotification("В зоне отгрузки нет места для «" + product->getName() + "»", "Отгрузка", "Оператор");
        }

        shipment->getItems()[index]->setActualQuantity(brought);
        note->getItems()[index]->setActualQuantity(brought);
    }

    bool shipped = false;
    if (!allInZone) {
        std::cout << "WarehouseSystem::createShipment: не весь товар в зоне отгрузки — "
                     "сначала отгрузите или подтвердите другие заказы.\n";
    } else if (shipment->checkReadiness()) {
        const bool confirmed =
            readInt("Оператор: товар и документы проверены, подтвердить отгрузку? 1 — да, 2 — нет", 1, 2, 1) == 1;
        if (confirmed) {
            shipped = shipment->dispatch(*warehouse_);
            addNotification(orderName + " отгружен по накладной " + note->getNumber(), "Отгрузка", "Менеджер");
        } else {
            std::cout << "WarehouseSystem::createShipment: отгрузка не подтверждена, товар остаётся в зоне отгрузки.\n";
        }
    } else {
        // Расхождение: запись о нём и дополнительная проверка — заказ возвращается на комплектацию.
        note->setStatus(DeliveryNoteStatus::Discrepancy);
        for (const auto& item : shipment->getItems()) {
            if (!item->isCorrect()) addNotification(item->createNotification(nextId_++));
        }
        order->startPicking();
        std::cout << "WarehouseSystem::createShipment: заказ возвращён на комплектацию (пункт 4), "
                     "собранный товар ждёт в зоне отгрузки.\n";
    }
    note->printInfo();
    shipment->printInfo();

    std::cout << "\nИтог: " << orderName << (shipped ? " отгружен." : " не отгружен.") << "\n";
}

// ---------- 7. Уведомления ----------

void WarehouseSystem::showNotifications() {
    printScenarioTitle("7. Уведомления");
    printClassChain({"WarehouseSystem", "Notification"});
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

std::vector<OrderChoice> WarehouseSystem::openOrders() const {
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

void WarehouseSystem::continueOrder(int id, bool cancel) {
    for (const auto& order : orders_) {
        if (order->getId() != id || order->getStatus() == OrderStatus::Shipped) continue;
        if (cancel) cancelOrder(order.get());
        else if (order->getStatus() == OrderStatus::Picking) pickOrder(order.get());
        return;
    }
}
