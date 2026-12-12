#include "stock/warehouse_facade.h"
#include "console_menu.h"
#include "fulfillment/fulfillment_facade.h"
#include "transfers/transfer_facade.h"

#ifdef _WIN32
#include <windows.h>
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#endif

int main() {
#ifdef _WIN32
    // Русские буквы и очистка экрана в консоли Windows.
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    HANDLE console = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (GetConsoleMode(console, &mode)) {
        SetConsoleMode(console, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
#endif

    ProductCatalog catalog;
    ConsoleIO console;
    WarehouseFacade system(console, catalog, 1, "Центральный склад", "ул. Складская, 1", true);
    WarehouseFacade branch(console, catalog, 2, "Филиал", "ул. Складская, 2");
    FulfillmentFacade fulfillment(console, catalog, system);
    TransferFacade transfers(system, branch);
    ConsoleMenu menu(console, system, branch, fulfillment, transfers);
    menu.runMenu();
    return 0;
}
