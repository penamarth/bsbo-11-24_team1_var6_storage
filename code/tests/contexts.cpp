#include "console_io.h"
#include "stock/warehouse_facade.h"
#include "transfers/transfer_facade.h"
#include <cassert>
#include <sstream>
#include <iostream>

int main() {
    ConsoleIO console;
    ProductCatalog catalog;
    WarehouseFacade central(console, catalog, 1, "Центр", "А", true);
    WarehouseFacade branch(console, catalog, 2, "Филиал", "Б");
    TransferFacade transfers(central, branch);
    assert(branch.receiveCargo("MLK-001", 400) == StockResult::Ok);
    assert(transfers.send(0, 1, "MLK-001", 401).status == Transfer::Status::Rejected);
    assert(central.offer("MLK-001").front().available == 6);
    auto cargo = transfers.send(0, 1, "MLK-001", 2);
    assert(cargo.status == Transfer::Status::InTransit && transfers.inTransitCount() == 1);
    assert(central.offer("MLK-001").front().available == 4 && branch.waitingCount() == 1);
    auto refused = transfers.receive(cargo.id);
    assert(refused->status == Transfer::Status::InTransit && !refused->problem.empty());
    assert(branch.waitingCount() == 1 && !transfers.receive(999));
    // Размещение части уже принятого груза освобождает буфер, не меняя отправителя.
    std::istringstream input("0\n");
    auto* saved = std::cin.rdbuf(input.rdbuf());
    branch.placeGoods();
    std::cin.rdbuf(saved);
    assert(transfers.receive(cargo.id)->status == Transfer::Status::Received);
    assert(branch.waitingCount() == 2 && transfers.inTransitCount() == 0);
    assert(transfers.receive(cargo.id)->status == Transfer::Status::Received);
    assert(branch.waitingCount() == 2 && central.offer("MLK-001").front().available == 4);
    const auto reversed = transfers.send(1, 0, "MLK-001", 1);
    assert(reversed.status == Transfer::Status::InTransit);
    assert(transfers.receive(reversed.id)->status == Transfer::Status::Received);
    assert(central.waitingCount() == 1);
    std::cout << "PASS transfer: full receiver, retry, duplicate receipt and reverse direction\n";
}
