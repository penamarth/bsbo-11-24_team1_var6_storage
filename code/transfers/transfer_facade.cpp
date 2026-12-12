#include "transfer_facade.h"
#include <algorithm>

namespace {
std::string reason(StockResult result) {
    switch (result) {
        case StockResult::UnknownSku: return "неизвестный артикул";
        case StockResult::NotEnough: return "недостаточно товара у отправителя";
        case StockResult::BufferFull: return "в зоне приёмки получателя сейчас нет места";
        case StockResult::Invalid: return "некорректное количество или груз не вмещается даже в пустую зону приёмки";
        default: return {};
    }
}
}

Transfer TransferFacade::send(int from, int to, const std::string& sku, int quantity) {
    history_.push_back({static_cast<int>(history_.size()) + 1, from, to, sku, quantity, Transfer::Status::Rejected, {}});
    auto& transfer = history_.back();
    if (from < 0 || from >= 2 || to < 0 || to >= 2 || from == to || warehouses_[from] == warehouses_[to]) {
        transfer.problem = "отправитель и получатель должны быть разными складами";
        return transfer;
    }
    auto result = warehouses_[to]->checkCargo(sku, quantity);
    if (result == StockResult::Ok) result = warehouses_[from]->withdraw(sku, quantity);
    if (result == StockResult::Ok) transfer.status = Transfer::Status::InTransit;
    else transfer.problem = reason(result);
    return transfer;
}

std::optional<Transfer> TransferFacade::receive(int id) {
    if (id < 1 || static_cast<std::size_t>(id) > history_.size()) return std::nullopt;
    auto& transfer = history_[static_cast<std::size_t>(id - 1)];
    if (transfer.status != Transfer::Status::InTransit) return transfer;
    const auto result = warehouses_[transfer.destination]->receiveCargo(transfer.sku, transfer.quantity);
    if (result == StockResult::Ok) {
        transfer.status = Transfer::Status::Received;
        transfer.problem.clear();
    } else {
        transfer.problem = reason(result);
    }
    return transfer;
}

std::size_t TransferFacade::inTransitCount() const {
    return std::count_if(history_.begin(), history_.end(), [](const auto& t) {
        return t.status == Transfer::Status::InTransit;
    });
}
