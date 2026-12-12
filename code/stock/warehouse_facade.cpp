#include "warehouse_facade.h"
#include "allocation.h"

#include <algorithm>
#include <cstdio>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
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
    warehouse_ = WarehouseBuilder::standard(id, std::move(name), std::move(address));

    // Начальные остатки, чтобы любой сценарий можно было показать сразу.
    if (!seed) return;
    auto milk = std::make_shared<GoodsBatch>(nextId_++, catalog_.at(0), 6);
    warehouse_->placeBatch(milk);
    auto sugar = std::make_shared<GoodsBatch>(nextId_++, catalog_.at(2), 4);
    warehouse_->placeBatch(sugar);
}

void WarehouseFacade::setBestFit(bool enabled) {
    if (enabled) warehouse_->setCellSelection(std::make_unique<BestFit>());
    else warehouse_->setCellSelection(std::make_unique<EmptyFirst>());
    std::cout << "Выбор ячейки: " << (enabled ? "минимальный остаток места" : "сначала пустая ячейка") << ".\n";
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

    for (const auto& line : lines) {
        note->addItem(std::make_unique<DeliveryNoteItem>(nextId_++, line.first, line.second));
    }
    std::string prepared;
    const bool allPrepared = prepareDelivery(*note, prepared);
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

bool WarehouseFacade::prepareDelivery(DeliveryNote& note, std::string& prepared) {
    bool allPrepared = true;
    for (const auto& item : note.getItems()) {
        if (item->getReservations().empty() && !prepareItem(*item)) allPrepared = false;
    }
    if (!allPrepared) allPrepared = replanReservations(note);

    std::set<std::string> addresses;
    for (const auto& item : note.getItems()) {
        for (const auto& reservation : item->getReservations()) {
            if (addresses.insert(reservation.address).second) {
                prepared += (prepared.empty() ? "" : ", ") + reservation.address;
            }
        }
    }
    return allPrepared;
}

bool WarehouseFacade::replanReservations(DeliveryNote& note) {
    auto cells = warehouse_->cells();
    const auto& items = note.getItems();
    std::vector<AllocationLine> lines;
    for (const auto& item : items) {
        lines.push_back({item->getExpectedQuantity(), item->getProduct()->getUnitVolume()});
        // В расчёте можно перераспределять только резервы этой накладной.
        for (const auto& reservation : item->getReservations()) {
            for (auto& cell : cells) {
                if (cell.address == reservation.address) cell.reserved -= reservation.volume;
            }
        }
    }

    const auto plan = planAllocation(freeSpaces(cells), lines);
    if (!plan) return false;

    std::cout << "WarehouseFacade::replanReservations: место найдено при перераспределении резервов.\n";
    for (const auto& item : items) {
        for (const auto& reservation : item->getReservations()) {
            warehouse_->release(reservation.address, reservation.volume);
        }
        item->clearReservations();
    }
    for (std::size_t c = 0; c < cells.size(); ++c) {
        for (std::size_t r = 0; r < items.size(); ++r) {
            if ((*plan)[c][r] == 0) continue;
            const double volume = (*plan)[c][r] * lines[r].unit;
            warehouse_->reserve(cells[c].address, volume);
            items[r]->setStorageCell(cells[c].address, volume);
        }
    }
    return true;
}

bool WarehouseFacade::prepareItem(DeliveryNoteItem& item) {
    Product* product = item.getProduct();
    const int quantity = item.getExpectedQuantity();
    const double volume = product->getUnitVolume() * quantity;
    auto cell = warehouse_->suggestCell(volume);
    if (cell && warehouse_->reserve(cell->address, volume)) {
        item.setStorageCell(cell->address, volume);
        return true;
    }

    // В одну ячейку не помещается — резервируем место в нескольких, если хватает в сумме.
    const double unit = product->getUnitVolume();
    if (countFreeUnits(unit) < quantity) return false;
    std::cout << "WarehouseFacade::prepareItem: в одну ячейку не помещается, резервируем несколько.\n";
    int left = quantity;
    while (left > 0) {
        cell = warehouse_->suggestCell(unit);
        if (!cell) break;
        const int fit = std::min(left, static_cast<int>((cell->freeVolume() + 0.0001) / unit));
        if (fit <= 0 || !warehouse_->reserve(cell->address, fit * unit)) break;
        item.setStorageCell(cell->address, fit * unit);
        left -= fit;
    }
    if (left == 0) return true;
    for (const auto& reservation : item.getReservations()) {
        warehouse_->release(reservation.address, reservation.volume);
    }
    item.clearReservations();
    return false;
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
        if (!prepareDelivery(*note, prepared)) {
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

    const auto cells = warehouse_->cells();
    std::vector<AllocationLine> lines;
    for (const auto& batch : waiting) {
        lines.push_back({batch.quantity, batch.product->getUnitVolume()});
    }
    auto plan = choice == 0 && waiting.size() > 1
        ? planAllocation(freeSpaces(cells), lines) : std::nullopt;

    printMethodsHeader();
    int placed = 0;
    int total = 0;
    for (std::size_t index = 0; index < waiting.size(); ++index) {
        if (choice != 0 && static_cast<std::size_t>(choice - 1) != index) continue;
        const auto& batch = waiting[index];
        ++total;

        std::cout << "WarehouseFacade::placeGoods: размещение партии #" << batch.id << ".\n";
        auto cell = warehouse_->suggestCell(batch.getVolume());
        if (plan) {
            // Предпочтительный адрес годится, если после него помещаются и остальные партии.
            auto remaining = lines;
            remaining[index].quantity = 0;
            if (cell) {
                auto spaces = freeSpaces(warehouse_->cells());
                const auto dest = std::find_if(cells.begin(), cells.end(), [&](const CellView& view) {
                    return view.address == cell->address;
                });
                const auto pos = static_cast<std::size_t>(dest - cells.begin());
                spaces[pos] -= batch.getVolume();
                if (auto rest = planAllocation(spaces, remaining)) {
                    (*rest)[pos][index] = batch.quantity;
                    plan = std::move(rest);
                }
            }
            auto whole = std::find_if(plan->begin(), plan->end(), [&](const auto& allocations) {
                return allocations[index] == batch.quantity;
            });
            if (whole != plan->end()) {
                cell = cells[static_cast<std::size_t>(whole - plan->begin())];
            } else {
                cell.reset();
            }
            // Эта строка больше не участвует в перерасчёте даже при отказе кладовщика.
            lines[index].quantity = 0;
        }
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
        std::cout << "WarehouseFacade::placeGoods: размещаем партию по частям.\n";
        int left = batch.quantity;
        const double unit = batch.product->getUnitVolume();
        if (plan) {
            for (std::size_t c = 0; c < cells.size(); ++c) {
                const int fit = (*plan)[c][index];
                if (fit > 0 && warehouse_->putAway(batch.id, cells[c].address, fit, nextId_++)) left -= fit;
            }
        }
        while (!plan && left > 0) {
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
            item->skipCount();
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
                        " не завершена: есть открытые позиции", "Инвентаризация", "Оператор");
    }
    session->printInfo();

    std::cout << "\nИтог: позиций " << items.size() << ", закрыто " << items.size() - skipped
              << ", расхождений " << differences
              << (complete ? ", инвентаризация завершена.\n" : ", инвентаризация НЕ завершена.\n");
}

// ---------- 7. Уведомления ----------

void WarehouseFacade::printNotifications() {
    for (const auto& notification : notifications_) {
        notification->printInfo();
        notification->markAsRead();
    }
}
