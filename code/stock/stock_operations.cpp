#include "warehouse_facade.h"
#include "allocation.h"
#include <algorithm>
#include <set>
#include <stdexcept>

// Операции с физическими остатками. Заказы и заявки на перевозку здесь неизвестны.
std::vector<PickOffer> WarehouseFacade::offer(const std::string& sku) const {
    std::vector<PickOffer> result;
    if (const auto* product = catalog_.findBySku(sku)) {
        for (const auto& batch : warehouse_->findBatches(*product)) {
            if (batch.available > 0) result.push_back({batch.id, batch.place, batch.available});
        }
    }
    return result;
}

int WarehouseFacade::collect(const std::string& sku, int batchId, int quantity, int collectedId) {
    auto* product = catalog_.findBySku(sku);
    if (!product || quantity <= 0) return 0;
    auto entry = collected_.find(collectedId);
    if (collectedId && (entry == collected_.end() || entry->second.product != product)) return 0;
    const auto offers = offer(sku);
    const auto found = std::find_if(offers.begin(), offers.end(), [&](const auto& candidate) {
        return candidate.batchId == batchId && candidate.available >= quantity;
    });
    if (found == offers.end() || !warehouse_->pick(batchId, quantity)) return 0;
    if (!collectedId) {
        collectedId = nextId_++;
        collected_.emplace(collectedId, Collected{product, quantity, nullptr});
    } else {
        entry->second.quantity += quantity;
    }
    return collectedId;
}

int WarehouseFacade::stagedQuantity(int id) const {
    const auto found = collected_.find(id);
    return found != collected_.end() && found->second.staged ? found->second.staged->quantity : 0;
}

DispatchRoute WarehouseFacade::prepareOutbound(const std::vector<CargoLine>& lines) {
    double volume = 0.0;
    double stagedVolume = 0.0;
    std::set<int> ids;
    for (const auto& line : lines) {
        const auto found = collected_.find(line.collectedId);
        if (found == collected_.end() || !ids.insert(line.collectedId).second ||
            line.quantity < 0 || line.quantity > found->second.quantity) {
            throw std::logic_error("Некорректный состав подготовленного груза");
        }
        const auto& stock = found->second;
        volume += line.quantity * stock.product->getUnitVolume();
        if (stock.staged) stagedVolume += stock.staged->getVolume();
    }
    const bool direct = warehouse_->needsDirectLoading(volume);
    const bool fits = warehouse_->canStageShipment(volume, stagedVolume);
    for (const auto& line : lines) {
        auto& stock = collected_.at(line.collectedId);
        stock.quantity = line.quantity; // фактически годный товар, брак списан
        if (stock.staged && stock.staged->quantity > stock.quantity) {
            warehouse_->stage(stock.staged, stock.quantity);
            if (!stock.quantity) stock.staged.reset();
        }
    }
    if (!fits) return direct ? DispatchRoute::DirectBlocked : DispatchRoute::Blocked;
    if (direct) return DispatchRoute::Direct;
    for (const auto& line : lines) {
        if (!line.quantity) continue;
        auto& stock = collected_.at(line.collectedId);
        auto batch = stock.staged;
        if (!batch) {
            batch = std::make_shared<GoodsBatch>(nextId_++, *stock.product, stock.quantity);
            batch->reserveQuantity(stock.quantity);
        }
        if (!warehouse_->stage(batch, stock.quantity)) throw std::logic_error("Не удалось применить план отгрузки");
        stock.staged = std::move(batch);
    }
    return DispatchRoute::Buffer;
}

bool WarehouseFacade::returnCollected(const std::vector<int>& ids) {
    const auto cells = warehouse_->cells();
    auto spaces = freeSpaces(cells);
    spaces.insert(spaces.begin(), warehouse_->receivingFree());
    std::vector<AllocationLine> lines;
    std::set<int> distinct;
    for (int id : ids) {
        const auto found = collected_.find(id);
        if (found == collected_.end() || !distinct.insert(id).second) return false;
        lines.push_back({found->second.quantity, found->second.product->getUnitVolume()});
    }
    const auto plan = planAllocation(spaces, lines);
    if (!plan) return false;
    for (std::size_t row = 0; row < ids.size(); ++row) {
        auto& stock = collected_.at(ids[row]);
        for (std::size_t place = 0; place < spaces.size(); ++place) {
            const int quantity = (*plan)[place][row];
            if (quantity == 0) continue;
            auto batch = std::make_shared<GoodsBatch>(nextId_++, *stock.product, quantity);
            const bool ok = place == 0 ? warehouse_->receive(batch) : warehouse_->placeAt(cells[place - 1].address, batch);
            if (!ok) throw std::logic_error("Не удалось применить план возврата");
        }
    }
    dispatchCollected(ids);
    return true;
}

void WarehouseFacade::dispatchCollected(const std::vector<int>& ids) {
    for (int id : ids) {
        const auto found = collected_.find(id);
        if (found == collected_.end()) continue;
        auto& stage = found->second.staged;
        if (stage) {
            warehouse_->removeBatch(stage.get());
            stage->decreaseQuantity(stage->quantity, true);
        }
        collected_.erase(found);
    }
}

StockResult WarehouseFacade::withdraw(const std::string& sku, int quantity) {
    if (quantity <= 0) return StockResult::Invalid;
    if (!catalog_.findBySku(sku)) return StockResult::UnknownSku;
    const auto offers = offer(sku);
    int available = 0;
    for (const auto& offer : offers) available += offer.available;
    if (available < quantity) return StockResult::NotEnough;
    for (const auto& offer : offers) {
        const int take = std::min(quantity, offer.available);
        if (!warehouse_->pick(offer.batchId, take)) throw std::logic_error("Остаток изменился во время списания");
        quantity -= take;
        if (!quantity) break;
    }
    return StockResult::Ok;
}

StockResult WarehouseFacade::checkCargo(const std::string& sku, int quantity) const {
    if (quantity <= 0) return StockResult::Invalid;
    auto* product = catalog_.findBySku(sku);
    if (!product) return StockResult::UnknownSku;
    if (quantity * product->getUnitVolume() > warehouse_->receivingCapacity() + 0.0001) return StockResult::Invalid;
    return StockResult::Ok;
}

StockResult WarehouseFacade::receiveCargo(const std::string& sku, int quantity) {
    const auto check = checkCargo(sku, quantity);
    if (check != StockResult::Ok) return check;
    auto* product = catalog_.findBySku(sku);
    return warehouse_->receive(std::make_shared<GoodsBatch>(nextId_++, *product, quantity))
        ? StockResult::Ok : StockResult::BufferFull;
}
