#include "warehouse_entities.h"
#include <stdexcept>

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <iterator>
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
    } else if (location && location->cell_) {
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

// BatchHolder

BatchHolder::BatchHolder(std::string title, bool cell) : title_(std::move(title)), cell_(cell) {}

BatchHolder::~BatchHolder() {
    for (const auto& batch : batches_) {
        batch->location = nullptr;
        batch->updateStatus();
    }
}

bool BatchHolder::addBatch(const std::shared_ptr<GoodsBatch>& batch) {
    // Копия указателя: ссылка batch может указывать на элемент списка старого места,
    // который удалится при переносе.
    const std::shared_ptr<GoodsBatch> moved = batch;
    if (moved->location == this) {
        return false;
    }
    if (moved->location != nullptr) {
        moved->location->eraseBatch(moved.get());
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

double BatchHolder::getCurrentVolume() const {
    double total = 0.0;
    for (const auto& batch : batches_) total += batch->getVolume();
    return total;
}

// StorageCell

StorageCell::StorageCell(std::string address, double capacity)
    : address_(std::move(address)), capacity_(capacity), stock_("ячейка " + address_, true) {
    std::cout << "StorageCell::StorageCell: ячейка " << address_ << " создана.\n";
}

double StorageCell::freeVolume() const {
    const double result = capacity_ - getCurrentVolume() - reservedVolume_;
    return result > 0.0 ? result : 0.0;
}

bool StorageCell::hasSpace(double volume) const {
    const bool result = (volume > 0.0) && freeVolume() + kEpsilon >= volume;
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
    if (!batch || batch->getVolume() <= 0.0) {
        std::cout << "StorageCell::placeBatch: некорректная партия.\n";
        return false;
    }
    if (contains(*batch)) {
        std::cout << "StorageCell::placeBatch: партия #" << batch->id << " уже в ячейке " << address_ << ".\n";
        return true;
    }
    if (freeVolume() + kEpsilon < batch->getVolume()) {
        std::cout << "StorageCell::placeBatch: в ячейке " << address_ << " недостаточно места.\n";
        return false;
    }
    const int batchId = batch->id;
    stock_.addBatch(batch);
    std::cout << "StorageCell::placeBatch: партия #" << batchId << " размещена в ячейке " << address_ << ".\n";
    return true;
}

bool StorageCell::removeBatch(GoodsBatch* batch) {
    const int batchId = batch ? batch->id : 0;
    if (stock_.eraseBatch(batch)) {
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
    std::cout << " м³ | партий " << getBatches().size() << ".\n";
    for (const auto& batch : getBatches()) batch->printInfo("        ");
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

BufferZone::BufferZone(std::string name, double capacity)
    : name_(std::move(name)), capacity_(capacity), stock_("зона «" + name_ + "»", false) {
    std::cout << "BufferZone::BufferZone: зона «" << name_ << "» создана.\n";
}

bool BufferZone::hasSpace(double volume) const {
    const bool result = (volume > 0.0) && capacity_ - getCurrentVolume() + kEpsilon >= volume;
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
    if (contains(*batch)) {
        return true;
    }
    if (!hasSpace(batch->getVolume())) {
        std::cout << "BufferZone::placeBatch: партию разместить нельзя.\n";
        return false;
    }
    const int batchId = batch->id;
    stock_.addBatch(batch);
    std::cout << "BufferZone::placeBatch: партия #" << batchId << " размещена в зоне «" << name_ << "».\n";
    return true;
}

bool BufferZone::removeBatch(GoodsBatch* batch) {
    const int batchId = batch ? batch->id : 0;
    if (stock_.eraseBatch(batch)) {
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
    std::cout << " м³ | партий " << getBatches().size() << ".\n";
    for (const auto& batch : getBatches()) batch->printInfo("    ");
}

const std::string& BufferZone::getName() const { return name_; }

StorageCell* StorageCell::findCell(double volume, bool emptyOnly) {
    std::cout << "StorageCell::findCell [" << address_ << "]: вызван.\n";
    if (emptyOnly && (!getBatches().empty() || reservedVolume_ > kEpsilon)) return nullptr;
    return hasSpace(volume) ? this : nullptr;
}

LocationGroup::LocationGroup(std::string title) : title_(std::move(title)) {}
void LocationGroup::addLocation(std::unique_ptr<StorageNode> location) {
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

// Выбор ячейки

StorageCell* EmptyFirst::select(StorageNode& layout, double volume) const {
    std::cout << "EmptyFirst::select: сначала пустая ячейка.\n";
    if (auto* cell = layout.findCell(volume, true)) return cell;
    return layout.findCell(volume, false);
}

StorageCell* BestFit::select(StorageNode& layout, double volume) const {
    std::cout << "BestFit::select: выбираем ячейку с наименьшим остатком места.\n";
    std::vector<StorageCell*> cells;
    layout.collectCells(cells);
    StorageCell* best = nullptr;
    double bestFree = 0.0;
    for (auto* cell : cells) {
        if (!cell->hasSpace(volume)) continue;
        const double free = cell->getCapacity() - cell->getCurrentVolume() - cell->getReservedVolume();
        if (!best || free + kEpsilon < bestFree) {
            best = cell;
            bestFree = free;
        }
    }
    return best;
}

// WarehouseBuilder

WarehouseBuilder& WarehouseBuilder::addShelf(const std::string& cabinet, const std::string& shelf,
                                             const std::vector<double>& capacities) {
    const auto validSegment = [](const std::string& value) { return !value.empty() && value.find('-') == std::string::npos; };
    if (!validSegment(cabinet) || !validSegment(shelf) || capacities.empty() ||
        std::any_of(capacities.begin(), capacities.end(), [](double v) { return !std::isfinite(v) || v <= 0; }))
        throw std::invalid_argument("Некорректная полка или вместимость ячейки");
    for (const auto& spec : shelves_) {
        if (spec.cabinet == cabinet && spec.shelf == shelf)
            throw std::invalid_argument("Адрес полки уже существует");
    }
    shelves_.push_back({cabinet, shelf, capacities});
    return *this;
}

WarehouseBuilder& WarehouseBuilder::setBuffers(double receiving, double shipping) {
    if (!std::isfinite(receiving) || !std::isfinite(shipping) || receiving <= 0 || shipping <= 0)
        throw std::invalid_argument("Некорректная вместимость буферных зон");
    receiving_ = receiving;
    shipping_ = shipping;
    return *this;
}

std::unique_ptr<Warehouse> WarehouseBuilder::build(int id, std::string name, std::string address) && {
    if (shelves_.empty() || receiving_ <= 0 || shipping_ <= 0)
        throw std::logic_error("Для склада нужны ячейки и две буферные зоны");
    std::cout << "WarehouseBuilder::build: собираем дерево ячеек и две буферные зоны.\n";
    auto layout = std::make_unique<LocationGroup>("склад");
    std::vector<std::pair<std::string, StorageCabinet*>> cabinets;
    for (const auto& spec : shelves_) {
        auto found = std::find_if(cabinets.begin(), cabinets.end(), [&](const auto& c) { return c.first == spec.cabinet; });
        if (found == cabinets.end()) {
            auto cabinet = std::make_unique<StorageCabinet>(spec.cabinet);
            cabinets.emplace_back(spec.cabinet, cabinet.get());
            layout->addLocation(std::move(cabinet));
            found = std::prev(cabinets.end());
        }
        auto prefix = spec.cabinet + "-" + spec.shelf;
        auto shelf = std::make_unique<Shelf>(prefix);
        for (std::size_t i = 0; i < spec.capacities.size(); ++i)
            shelf->addLocation(std::make_unique<StorageCell>(prefix + "-" + std::to_string(i + 1), spec.capacities[i]));
        found->second->addLocation(std::move(shelf));
    }
    auto receiving = std::make_unique<BufferZone>("Зона приёмки", receiving_);
    auto shipping = std::make_unique<BufferZone>("Зона отгрузки", shipping_);
    return std::unique_ptr<Warehouse>(new Warehouse(id, std::move(name), std::move(address),
                                                   std::move(layout), std::move(receiving), std::move(shipping)));
}

std::unique_ptr<Warehouse> WarehouseBuilder::standard(int id, std::string name, std::string address) {
    WarehouseBuilder builder;
    builder.addShelf("A", "1", {0.15, 0.15})
           .addShelf("A", "2", {0.15, 0.15})
           .addShelf("B", "1", {0.30, 0.30})
           .setBuffers(8.0, 4.0);
    return std::move(builder).build(id, std::move(name), std::move(address));
}

Warehouse::Warehouse(int id, std::string name, std::string address, std::unique_ptr<LocationGroup> layout,
                     std::unique_ptr<BufferZone> receiving, std::unique_ptr<BufferZone> shipping)
    : id_(id), name_(std::move(name)), address_(std::move(address)), layout_(std::move(layout)),
      receiving_(std::move(receiving)), shipping_(std::move(shipping)) {
    std::cout << "Warehouse::Warehouse: склад «" << name_ << "» создан.\n";
}

void Warehouse::setCellSelection(std::unique_ptr<CellSelectionStrategy> strategy) {
    if (!strategy) throw std::invalid_argument("Нужна стратегия выбора ячейки");
    selection_ = std::move(strategy);
}

StorageCell* Warehouse::findFreeCell(double volume) const {
    std::cout << "Warehouse::findFreeCell: вызван.\n";
    return selection_->select(*layout_, volume);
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
        if (cell->contains(*batch)) return cell->removeBatch(batch);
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

std::string GoodsBatch::locationTitle() const { return location ? location->title_ : ""; }
