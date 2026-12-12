#pragma once

#include <string>
#include <vector>

// Через эту границу не передаются партии, ячейки и складские документы.
struct PickOffer { int batchId; std::string address; int available; };
struct CargoLine { int collectedId; int quantity; };
enum class DispatchRoute { Buffer, Direct, Blocked, DirectBlocked };
enum class StockResult { Ok, Invalid, UnknownSku, NotEnough, BufferFull };

class PickingStock {
public:
    virtual ~PickingStock() = default;
    virtual std::vector<PickOffer> offer(const std::string& sku) const = 0;
    // Возвращает номер отобранного товара (0 при отказе). Номер принадлежит этому складу.
    virtual int collect(const std::string& sku, int batchId, int quantity, int collectedId) = 0;
    virtual int stagedQuantity(int collectedId) const = 0;
    virtual DispatchRoute prepareOutbound(const std::vector<CargoLine>& lines) = 0;
    virtual bool returnCollected(const std::vector<int>& collectedIds) = 0;
    virtual void dispatchCollected(const std::vector<int>& collectedIds) = 0;
};

class TransferStock {
public:
    virtual ~TransferStock() = default;
    virtual StockResult withdraw(const std::string& sku, int quantity) = 0;
    virtual StockResult checkCargo(const std::string& sku, int quantity) const = 0;
    virtual StockResult receiveCargo(const std::string& sku, int quantity) = 0;
};
