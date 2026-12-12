#pragma once
#include "shared/stock_port.h"
#include <array>
#include <optional>

struct Transfer {
    int id;
    int source;
    int destination;
    std::string sku;
    int quantity;
    enum class Status { InTransit, Received, Rejected } status;
    std::string problem;
};

class TransferFacade {
public:
    TransferFacade(TransferStock& central, TransferStock& branch) : warehouses_{&central, &branch} {}
    // Индексы складов: 0 — центральный, 1 — филиал.
    Transfer send(int from, int to, const std::string& sku, int quantity);
    // Пустой результат означает неизвестный номер. Полученную заявку можно читать повторно.
    std::optional<Transfer> receive(int id);
    const std::vector<Transfer>& history() const { return history_; }
    std::size_t inTransitCount() const;
private:
    std::array<TransferStock*, 2> warehouses_;
    std::vector<Transfer> history_;
};
