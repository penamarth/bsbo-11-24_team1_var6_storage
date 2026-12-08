#include "warehouse_entities.h"
#include <stdexcept>

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <utility>

namespace {

const double kEpsilon = 0.0001;

void printVolume(double value) {
    std::cout << std::fixed << std::setprecision(2) << value;
}

} // namespace

// GoodsBatch

GoodsBatch::GoodsBatch(int batchId, Product& item, int count)
    : id(batchId), quantity(count), product(&item) {
    if (count <= 0) throw std::invalid_argument("Количество партии должно быть положительным");
    std::cout << "GoodsBatch::GoodsBatch: партия #" << id << " («" << product->getName()
              << "», " << quantity << " шт.) создана.\n";
}

void GoodsBatch::receive() {
    updateStatus();
    std::cout << "GoodsBatch::receive: партия #" << id << " принята, статус — "
              << statusText(status) << ".\n";
}

bool GoodsBatch::reserveQuantity(int value) {
    if (value <= 0 || value > quantity - reservedQuantity) {
        std::cout << "GoodsBatch::reserveQuantity: нельзя зарезервировать " << value
                  << " шт. партии #" << id << ".\n";
        return false;
    }
    reservedQuantity += value;
    updateStatus();
    std::cout << "GoodsBatch::reserveQuantity: зарезервировано " << value
              << " шт. партии #" << id << ".\n";
    return true;
}

void GoodsBatch::decreaseQuantity(int value, bool fromReserve) {
    if (value <= 0) {
        std::cout << "GoodsBatch::decreaseQuantity: количество должно быть больше нуля.\n";
        return;
    }
    value = std::min(value, quantity);
    quantity -= value;
    if (fromReserve) {
        reservedQuantity = std::max(0, reservedQuantity - value);
    }
    reservedQuantity = std::min(reservedQuantity, quantity);
    updateStatus();
    std::cout << "GoodsBatch::decreaseQuantity: количество партии #" << id
              << " уменьшено на " << value << " шт., осталось " << quantity << " шт.\n";
}

void GoodsBatch::changeQuantity(int newQuantity) {
    const int oldQuantity = quantity;
    quantity = std::max(0, newQuantity);
    reservedQuantity = std::min(reservedQuantity, quantity);
    updateStatus();
    std::cout << "GoodsBatch::changeQuantity: количество партии #" << id << " изменено с "
              << oldQuantity << " на " << quantity << " шт.\n";
}

int GoodsBatch::getAvailableQuantity() const {
    const int result = quantity - reservedQuantity;
    std::cout << "GoodsBatch::getAvailableQuantity: доступно " << result
              << " шт. партии #" << id << ".\n";
    return result;
}

std::shared_ptr<GoodsBatch> GoodsBatch::split(int newId, int partQuantity) {
    if (partQuantity <= 0 || partQuantity >= quantity - reservedQuantity) {
        std::cout << "GoodsBatch::split: партию #" << id << " нельзя разделить на " << partQuantity << " шт.\n";
        return nullptr;
    }
    quantity -= partQuantity;
    std::cout << "GoodsBatch::split: от партии #" << id << " отделено " << partQuantity
              << " шт., в ней осталось " << quantity << " шт.\n";
    return std::make_shared<GoodsBatch>(newId, *product, partQuantity);
}

double GoodsBatch::getUnitVolume() const { return product->getUnitVolume(); }

void GoodsBatch::updateStatus() {
    if (quantity <= 0) {
        status = BatchStatus::Depleted;
    } else if (reservedQuantity > 0) {
        status = BatchStatus::Reserved;
    } else if (dynamic_cast<StorageCell*>(location) != nullptr) {
        status = BatchStatus::Stored;
    } else {
        status = BatchStatus::Received;   // ещё не размещена в ячейке
    }
}

void GoodsBatch::printInfo(const std::string& indent) const {
    std::cout << indent << "GoodsBatch::printInfo: партия #" << id << " «" << product->getName() << "» — "
              << quantity << " шт. (резерв " << reservedQuantity << "), ";
    printVolume(getVolume());
    std::cout << " м³, статус: " << statusText(status) << ".\n";
}

const char* GoodsBatch::statusText(BatchStatus value) {
    switch (value) {
        case BatchStatus::Received: return "принята";
        case BatchStatus::Stored: return "размещена";
        case BatchStatus::Reserved: return "зарезервирована";
        case BatchStatus::Depleted: return "израсходована";
    }
    return "неизвестно";
}

double GoodsBatch::getVolume() const {
    return getUnitVolume() * quantity;
}

// StorageLocation

BatchHolder::BatchHolder(int id, double capacity) : id_(id), capacity_(capacity) {}

BatchHolder::~BatchHolder() {
    for (const auto& batch : batches_) {
        batch->location = nullptr;
        batch->updateStatus();
    }
}

bool BatchHolder::isValidVolume(double volume) {
    return volume > 0.0;
}

bool BatchHolder::addBatch(const std::shared_ptr<GoodsBatch>& batch) {
    // Копия указателя: ссылка batch может указывать на элемент списка старого места,
    // который удалится при переносе.
    const std::shared_ptr<GoodsBatch> moved = batch;
    if (moved->location == this) {
        return false;
    }
    if (moved->location != nullptr) {
        moved->location->removeBatch(moved.get());
    }
    moved->location = this;
    batches_.push_back(moved);
    moved->updateStatus();
    return true;
}

bool BatchHolder::eraseBatch(GoodsBatch* batch) {
    if (batch == nullptr) {
        return false;
    }
    const auto it = std::find_if(
        batches_.begin(), batches_.end(),
        [batch](const std::shared_ptr<GoodsBatch>& item) { return item.get() == batch; });
    if (it == batches_.end()) {
        return false;
    }
    batch->location = nullptr;
    batch->updateStatus();
    batches_.erase(it);
    return true;
}

int BatchHolder::getId() const { return id_; }
double BatchHolder::getCapacity() const { return capacity_; }
const std::vector<std::shared_ptr<GoodsBatch>>& BatchHolder::getBatches() const { return batches_; }

double BatchHolder::getCurrentVolume() const {
    double total = 0.0;
    for (const auto& batch : batches_) total += batch->getVolume();
    return total;
}

// StorageCell

StorageCell::StorageCell(int id, std::string address, double capacity)
    : BatchHolder(id, capacity), address_(std::move(address)) {
    std::cout << "StorageCell::StorageCell: ячейка " << address_ << " создана.\n";
}

double StorageCell::freeVolume() const {
    const double result = capacity_ - getCurrentVolume() - reservedVolume_;
    return result > 0.0 ? result : 0.0;
}

bool StorageCell::hasSpace(double volume) const {
    const bool result = isValidVolume(volume) && freeVolume() + kEpsilon >= volume;
    std::cout << "StorageCell::hasSpace: ячейка " << address_ << ", свободно ";
    printVolume(freeVolume());
    std::cout << " м³, нужно ";
    printVolume(volume);
    std::cout << " м³ — " << (result ? "подходит" : "не подходит") << ".\n";
    return result;
}

double StorageCell::getAvailableVolume() const {
    const double result = freeVolume();
    std::cout << "StorageCell::getAvailableVolume: в ячейке " << address_ << " свободно ";
    printVolume(result);
    std::cout << " м³.\n";
    return result;
}

bool StorageCell::placeBatch(const std::shared_ptr<GoodsBatch>& batch) {
    if (!batch || !isValidVolume(batch->getVolume())) {
        std::cout << "StorageCell::placeBatch: некорректная партия.\n";
        return false;
    }
    if (batch->location == this) {
        std::cout << "StorageCell::placeBatch: партия #" << batch->id << " уже в ячейке " << address_ << ".\n";
        return true;
    }
    if (freeVolume() + kEpsilon < batch->getVolume()) {
        std::cout << "StorageCell::placeBatch: в ячейке " << address_ << " недостаточно места.\n";
        return false;
    }
    const int batchId = batch->id;
    addBatch(batch);
    std::cout << "StorageCell::placeBatch: партия #" << batchId << " размещена в ячейке " << address_ << ".\n";
    return true;
}

bool StorageCell::removeBatch(GoodsBatch* batch) {
    const int batchId = batch ? batch->id : 0;
    if (eraseBatch(batch)) {
        std::cout << "StorageCell::removeBatch: партия #" << batchId
                  << " убрана из ячейки " << address_ << ".\n";
        return true;
    }
    std::cout << "StorageCell::removeBatch: партия не найдена в ячейке " << address_ << ".\n";
    return false;
}

void StorageCell::inventory() const {
    std::cout << "      StorageCell::inventory: ячейка " << address_ << " | занято ";
    printVolume(getCurrentVolume());
    std::cout << " из ";
    printVolume(capacity_);
    std::cout << " м³ | резерв ";
    printVolume(reservedVolume_);
    std::cout << " м³ | партий " << batches_.size() << ".\n";
    for (const auto& batch : batches_) batch->printInfo("        ");
}

std::string StorageCell::getTitle() const {
    return "ячейка " + address_;
}

bool StorageCell::reserveSpace(double volume) {
    if (!hasSpace(volume)) {
        std::cout << "StorageCell::reserveSpace: место в ячейке " << address_
                  << " зарезервировать нельзя.\n";
        return false;
    }
    reservedVolume_ += volume;
    std::cout << "StorageCell::reserveSpace: в ячейке " << address_ << " зарезервировано ";
    printVolume(volume);
    std::cout << " м³.\n";
    return true;
}

void StorageCell::releaseSpace(double volume) {
    reservedVolume_ = std::max(0.0, reservedVolume_ - volume);
    std::cout << "StorageCell::releaseSpace: резерв ячейки " << address_ << " уменьшен на ";
    printVolume(volume);
    std::cout << " м³.\n";
}

const std::string& StorageCell::getAddress() const { return address_; }
double StorageCell::getReservedVolume() const { return reservedVolume_; }

// BufferZone

BufferZone::BufferZone(int id, std::string name, double capacity)
    : BatchHolder(id, capacity), name_(std::move(name)) {
    std::cout << "BufferZone::BufferZone: зона «" << name_ << "» создана.\n";
}

bool BufferZone::hasSpace(double volume) const {
    const bool result = isValidVolume(volume) && capacity_ - getCurrentVolume() + kEpsilon >= volume;
    std::cout << "BufferZone::hasSpace: зона «" << name_ << "» — "
              << (result ? "места достаточно" : "места не хватает") << ".\n";
    return result;
}

double BufferZone::getAvailableVolume() const {
    const double freeVolume = capacity_ - getCurrentVolume();
    const double result = freeVolume > 0.0 ? freeVolume : 0.0;
    std::cout << "BufferZone::getAvailableVolume: в зоне «" << name_ << "» свободно ";
    printVolume(result);
    std::cout << " м³.\n";
    return result;
}

bool BufferZone::placeBatch(const std::shared_ptr<GoodsBatch>& batch) {
    if (!batch) {
        std::cout << "BufferZone::placeBatch: пустую партию разместить нельзя.\n";
        return false;
    }
    if (batch->location == this) {
        return true;
    }
    if (!hasSpace(batch->getVolume())) {
        std::cout << "BufferZone::placeBatch: партию разместить нельзя.\n";
        return false;
    }
    const int batchId = batch->id;
    addBatch(batch);
    std::cout << "BufferZone::placeBatch: партия #" << batchId << " размещена в зоне «" << name_ << "».\n";
    return true;
}

bool BufferZone::removeBatch(GoodsBatch* batch) {
    const int batchId = batch ? batch->id : 0;
    if (eraseBatch(batch)) {
        std::cout << "BufferZone::removeBatch: партия #" << batchId
                  << " убрана из зоны «" << name_ << "».\n";
        return true;
    }
    std::cout << "BufferZone::removeBatch: партия не найдена в зоне «" << name_ << "».\n";
    return false;
}

void BufferZone::inventory() const {
    std::cout << "  BufferZone::inventory: зона «" << name_ << "» | занято ";
    printVolume(getCurrentVolume());
    std::cout << " из ";
    printVolume(capacity_);
    std::cout << " м³ | партий " << batches_.size() << ".\n";
    for (const auto& batch : batches_) batch->printInfo("    ");
}

std::string BufferZone::getTitle() const {
    return "зона «" + name_ + "»";
}

const std::string& BufferZone::getName() const { return name_; }

StorageCell* StorageCell::findCell(double volume, bool emptyOnly) {
    std::cout << "StorageCell::findCell [" << address_ << "]: вызван.\n";
    if (emptyOnly && (!batches_.empty() || reservedVolume_ > kEpsilon)) return nullptr;
    return hasSpace(volume) ? this : nullptr;
}

LocationGroup::LocationGroup(std::string title) : title_(std::move(title)) {}
void LocationGroup::addLocation(std::unique_ptr<StorageLocation> location) {
    if (location) children_.push_back(std::move(location));
}
StorageCell* LocationGroup::findCell(double volume, bool emptyOnly) {
    std::cout << "LocationGroup::findCell [" << title_ << "]: вызван.\n";
    for (const auto& child : children_) {
        if (auto* cell = child->findCell(volume, emptyOnly)) return cell;
    }
    return nullptr;
}
void LocationGroup::collectCells(std::vector<StorageCell*>& cells) {
    for (const auto& child : children_) child->collectCells(cells);
}
double LocationGroup::getAvailableVolume() const {
    double total = 0;
    for (const auto& child : children_) total += child->getAvailableVolume();
    return total;
}
void LocationGroup::inventory() const {
    std::cout << "LocationGroup::inventory [" << title_ << "]: вызван.\n";
    for (const auto& child : children_) child->inventory();
}

// Warehouse

Warehouse::Warehouse(int id, std::string name, std::string address)
    : id_(id), name_(std::move(name)), address_(std::move(address)) {
    std::cout << "Warehouse::Warehouse: склад «" << name_ << "» создан.\n";
    int nextLocationId = 100;
    // Шкаф A: две полки по две ячейки.
    auto cabinetA = std::make_unique<StorageCabinet>("A");
    for (int shelfNumber = 1; shelfNumber <= 2; ++shelfNumber) {
        const std::string shelfName = "A-" + std::to_string(shelfNumber);
        auto shelf = std::make_unique<Shelf>(shelfName);
        for (int cellNumber = 1; cellNumber <= 2; ++cellNumber) {
            shelf->addLocation(std::make_unique<StorageCell>(
                nextLocationId++, shelfName + "-" + std::to_string(cellNumber), 0.15));
        }
        cabinetA->addLocation(std::move(shelf));
    }
    layout_->addLocation(std::move(cabinetA));

    // Шкаф B: одна полка с двумя большими ячейками.
    auto cabinetB = std::make_unique<StorageCabinet>("B");
    auto shelfB = std::make_unique<Shelf>("B-1");
    shelfB->addLocation(std::make_unique<StorageCell>(nextLocationId++, "B-1-1", 0.30));
    shelfB->addLocation(std::make_unique<StorageCell>(nextLocationId++, "B-1-2", 0.30));
    cabinetB->addLocation(std::move(shelfB));
    layout_->addLocation(std::move(cabinetB));

    receiving_ = std::make_unique<BufferZone>(4, "Зона приёмки", 8.0);
    shipping_ = std::make_unique<BufferZone>(5, "Зона отгрузки", 4.0);
}


StorageCell* Warehouse::findFreeCell(double volume) const {
    std::cout << "Warehouse::findFreeCell: вызван.\n";
    for (bool emptyOnly : {true, false}) {
        if (auto* cell = layout_->findCell(volume, emptyOnly)) return cell;
    }
    return nullptr;
}

bool Warehouse::placeBatch(const std::shared_ptr<GoodsBatch>& batch) {
    auto* cell = batch ? findFreeCell(batch->getVolume()) : nullptr;
    return cell && cell->placeBatch(batch);
}

bool Warehouse::stage(const std::shared_ptr<GoodsBatch>& batch, int quantity) {
    std::cout << "Warehouse::stage: вызван.\n";
    if (!batch || quantity < 0) return false;

    const bool inZone = isShipping(*batch);
    const double unitVolume = batch->getUnitVolume();
    const int added = quantity - batch->quantity;
    if (quantity == 0) {
        if (inZone) shipping_->removeBatch(batch.get());
    } else {
        // Для уже размещённой партии место нужно только на добавляемые единицы.
        const int unitsToFit = inZone ? added : quantity;
        if (unitsToFit > 0 && !shipping_->hasSpace(unitsToFit * unitVolume)) return false;
    }

    if (added > 0) {
        batch->changeQuantity(quantity);
        batch->reserveQuantity(added);
    } else if (added < 0) {
        batch->decreaseQuantity(-added, true);
    }
    return quantity == 0 || inZone || shipping_->placeBatch(batch);
}

bool Warehouse::needsDirectLoading(double volume) const {
    return volume > shippingCapacity() + kEpsilon;
}

bool Warehouse::canStageShipment(double volume, double alreadyStaged) const {
    const double otherOrders = std::max(0.0, shipping_->getCurrentVolume() - alreadyStaged);
    if (needsDirectLoading(volume)) return otherOrders <= kEpsilon;
    return otherOrders + volume <= shippingCapacity() + kEpsilon;
}

bool Warehouse::removeBatch(GoodsBatch* batch) {
    if (!batch) return false;
    if (isReceiving(*batch)) return receiving_->removeBatch(batch);
    if (isShipping(*batch)) return shipping_->removeBatch(batch);
    for (auto* cell : getAllCells())
        if (batch->location == cell) return cell->removeBatch(batch);
    return false;
}

namespace {
BatchView snapshot(const GoodsBatch& batch) {
    return {batch.id, batch.product, batch.quantity, batch.quantity - batch.reservedQuantity, batch.locationTitle()};
}
}
double BatchView::getVolume() const { return quantity * product->getUnitVolume(); }

std::vector<BatchView> Warehouse::findBatches(const Product& product) const {
    std::cout << "Warehouse::findBatches: вызван.\n";
    std::vector<BatchView> result;
    for (auto* cell : getAllCells())
        for (const auto& batch : cell->getBatches())
            if (batch->product->getId() == product.getId() && batch->quantity > 0)
                result.push_back(snapshot(*batch));
    return result;
}

std::vector<BatchView> Warehouse::waiting() const {
    std::vector<BatchView> result;
    for (const auto& batch : receiving_->getBatches()) result.push_back(snapshot(*batch));
    return result;
}

bool Warehouse::putAway(int id, const std::string& address, int quantity, int newId) {
    std::cout << "Warehouse::putAway: вызван.\n";
    auto* cell = resolve(address);
    for (auto batch : receiving_->getBatches()) {
        if (batch->id != id) continue;
        if (!cell || !cell->hasSpace(quantity * batch->getUnitVolume())) return false;
        if (quantity == batch->quantity) return cell->placeBatch(batch);
        auto part = batch->split(newId, quantity);
        return part && cell->placeBatch(part);
    }
    return false;
}

double Warehouse::getAvailableVolume() const {
    double total = layout_->getAvailableVolume();
    std::cout << "Warehouse::getAvailableVolume: в ячейках склада свободно ";
    printVolume(total);
    std::cout << " м³.\n";
    return total;
}

void Warehouse::inventory() const {
    std::cout << "Warehouse::inventory: склад «" << name_ << "», адрес: " << address_ << ".\n";
    layout_->inventory();
    receiving_->inventory();
    shipping_->inventory();
}

std::vector<StorageCell*> Warehouse::getAllCells() const {
    std::vector<StorageCell*> result;
    layout_->collectCells(result);
    return result;
}

int Warehouse::getId() const { return id_; }
const std::string& Warehouse::getName() const { return name_; }
const std::string& Warehouse::getAddress() const { return address_; }
namespace {
CellView describe(const StorageCell& cell) {
    std::vector<BatchView> batches;
    for (const auto& batch : cell.getBatches()) batches.push_back(snapshot(*batch));
    return {cell.getAddress(), cell.getCapacity(), cell.getCurrentVolume(),
            cell.getReservedVolume(), std::move(batches)};
}
}

std::optional<CellView> Warehouse::suggestCell(double volume) const {
    std::cout << "Warehouse::suggestCell: вызван.\n";
    if (auto* cell = findFreeCell(volume)) return describe(*cell);
    return std::nullopt;
}
std::vector<CellView> Warehouse::cells() const {
    std::vector<CellView> result;
    for (auto* cell : getAllCells()) result.push_back(describe(*cell));
    return result;
}
StorageCell* Warehouse::resolve(const std::string& address) const {
    for (auto* cell : getAllCells()) if (cell->getAddress() == address) return cell;
    return nullptr;
}
bool Warehouse::reserve(const std::string& address, double volume) {
    std::cout << "Warehouse::reserve: вызван.\n";
    auto* cell = resolve(address);
    return cell && cell->reserveSpace(volume);
}
void Warehouse::release(const std::string& address, double volume) {
    std::cout << "Warehouse::release: вызван.\n";
    if (auto* cell = resolve(address)) cell->releaseSpace(volume);
}
bool Warehouse::placeAt(const std::string& address, const std::shared_ptr<GoodsBatch>& batch) {
    auto* cell = resolve(address);
    return cell && cell->placeBatch(batch);
}
bool Warehouse::reconcile(const std::string& address, int batchId, int actual) {
    std::cout << "Warehouse::reconcile: вызван.\n";
    auto* cell = resolve(address);
    if (!cell || actual < 0) return false;
    const auto& batches = cell->getBatches();
    auto found = std::find_if(batches.begin(), batches.end(), [batchId](const auto& b) { return b->id == batchId; });
    if (found == batches.end()) return false;
    auto retained = *found;
    GoodsBatch& batch = *retained;
    int excess = actual - batch.quantity;
    if (excess > 0 && !cell->hasSpace(excess * batch.getUnitVolume())) return false;
    batch.changeQuantity(actual);
    if (actual == 0) removeBatch(&batch);
    return true;
}
bool Warehouse::pick(int batchId, int quantity) {
    std::cout << "Warehouse::pick: вызван.\n";
    for (auto* cell : getAllCells()) {
        for (auto batch : cell->getBatches()) {
            if (batch->id != batchId) continue;
            if (!batch->reserveQuantity(quantity)) return false;
            batch->decreaseQuantity(quantity, true);
            if (batch->quantity == 0) cell->removeBatch(batch.get());
            return true;
        }
    }
    return false;
}

std::string GoodsBatch::locationTitle() const { return location ? location->getTitle() : ""; }
