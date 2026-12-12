#include "console_menu.h"
#include "stock/warehouse_facade.h"
#include "fulfillment/fulfillment_facade.h"
#include "transfers/transfer_facade.h"
#include <iostream>

namespace {
const char* const kLine = "==================================================";
const char* const kThinLine = "--------------------------------------------------";

}

void ConsoleMenu::printMenu() const {
    std::cout << "\033[2J\033[H";
    std::cout << kLine << "\n";
    std::cout << "        ИНФОРМАЦИОННАЯ СИСТЕМА СКЛАДА\n";
    std::cout << " " << system_.warehouseTitle() << "\n";
    std::cout << kLine << "\n";
    system_.printStatusBar();
    std::cout << kThinLine << "\n";

    const std::size_t expected = system_.expectedCount();
    const std::size_t waiting = system_.waitingCount();
    const std::size_t picking = fulfillment_.orderCount(true);
    const std::size_t ready = fulfillment_.orderCount(false);
    const int unread = system_.countUnreadNotifications() + fulfillment_.unreadCount();

    std::cout << " 1. Показать структуру склада\n";
    std::cout << " 2. Подготовка и приёмка товара";
    if (expected > 0) std::cout << "   (ожидается поставок: " << expected << ")";
    std::cout << "\n 3. Размещение товара";
    if (waiting > 0) std::cout << "   (ждут размещения: " << waiting << ")";
    if (branch_.waitingCount() > 0) std::cout << "   (в филиале: " << branch_.waitingCount() << ")";
    std::cout << "\n 4. Создание и комплектация заказа";
    if (picking > 0) std::cout << "   (не собрано заказов: " << picking << ")";
    std::cout << "\n 5. Инвентаризация";
    std::cout << "\n 6. Отгрузка товара";
    if (ready > 0) std::cout << "   (готово заказов: " << ready << ")";
    std::cout << "\n 7. Показать уведомления";
    if (unread > 0) std::cout << "   (новых: " << unread << ")";
    std::cout << "\n 8. Выход\n 9. Перемещения между складами (в пути: " << transfers_.inTransitCount()
              << ")\n 0. Выбрать правило поиска ячейки центрального склада\n";
    std::cout << kThinLine << "\n";

    if (!menuMessage_.empty()) {
        std::cout << " ! " << menuMessage_ << "\n";
    }
}

int ConsoleMenu::readMenuChoice() {
    std::cout << "Введите номер пункта (0–9) и нажмите Enter: ";
    std::string line;
    if (!console_.readLine(line)) {
        return 8;
    }
    if (line.size() == 1 && line[0] >= '0' && line[0] <= '9') {
        return line[0] - '0';
    }
    menuMessage_ = line.empty() ? "Вы ничего не ввели. Выберите пункт от 0 до 9."
                                : "Пункта «" + line + "» нет. Выберите пункт от 0 до 9.";
    return -1;
}

void ConsoleMenu::runMenu() {
    while (!console_.inputClosed()) {
        printMenu();
        menuMessage_.clear();
        const int choice = readMenuChoice();

        try {
            switch (choice) {
                case 0: system_.setBestFit(console_.readInt(
                    "Правило: 1 — сначала пустая ячейка, 2 — минимальный остаток места", 1, 2, 1) == 2); break;
                case 1: system_.showWarehouseStructure(); fulfillment_.printPicked(); break;
                case 2: deliveryMenu(); break;
                case 3: placementMenu(); break;
                case 4: orderMenu(); break;
                case 5: system_.startStocktake(); break;
                case 6: fulfillment_.createShipment(); break;
                case 7:
                    console_.printScenarioTitle("7. Уведомления");
                    if (!system_.hasNotifications() && !fulfillment_.hasNotifications()) {
                        std::cout << "Уведомлений пока нет.\n";
                    } else {
                        std::cout << "* — новое уведомление\n\n";
                        system_.printNotifications();
                        fulfillment_.printNotifications();
                    }
                    break;
                case 9: transferMenu(); break;
                case 8:
                    std::cout << "\nРабота завершена. До свидания!\n";
                    return;
                default:
                    continue;   // ошибка ввода — сообщение покажется под меню
            }
        } catch (const ConsoleIO::EndOfInput&) {
            std::cout << "\nВвод завершён. Действие без подтверждения не выполнено.\n";
            return;
        }
        console_.waitForEnter();
    }
}

void ConsoleMenu::deliveryMenu() {
    console_.printScenarioTitle("2. Подготовка и приёмка товара");
    const std::size_t expected = system_.expectedCount();
    std::cout << "  1. Зарегистрировать поставку (оператор)\n";
    std::cout << "  2. Принять поставку (кладовщик)   [ожидается: " << expected << "]\n";
    std::cout << "  3. Проверить сроки поставок\n";
    std::cout << "  4. Отменить поставку\n";
    const int choice = console_.readInt("Что делаем", 1, 4, expected > 0 ? 2 : 1);
    std::cout << "\n";

    if (choice == 1) system_.registerDelivery();
    else if (choice == 2) system_.receiveDelivery();
    else if (choice == 3) system_.checkDeliveryDates();
    else system_.cancelDelivery();
}

void ConsoleMenu::placementMenu() {
    if (branch_.waitingCount() == 0) {
        system_.placeGoods();
        return;
    }
    const int choice = console_.readInt("Где разместить товар? 1 — центральный склад, 2 — филиал",
                                       1, 2, system_.waitingCount() == 0 ? 2 : 1);
    (choice == 2 ? branch_ : system_).placeGoods();
    if (choice == 2) branch_.showWarehouseStructure();
}

void ConsoleMenu::orderMenu() {
    console_.printScenarioTitle("4. Создание и комплектация заказа");

    auto open = fulfillment_.openOrders();
    if (open.empty()) {
        fulfillment_.createOrder();
        return;
    }
    std::cout << "  1. Создать новый заказ\n";
    for (std::size_t i = 0; i < open.size(); ++i)
        std::cout << "  " << i + 2 << ". " << open[i].description << "\n";
    const int choice = console_.readInt("Что делаем", 1, static_cast<int>(open.size()) + 1, 1);
    if (choice == 1) {
        std::cout << "\n";
        fulfillment_.createOrder();
        return;
    }

    const auto& order = open[static_cast<std::size_t>(choice - 2)];
    bool cancel = false;
    if (order.picking) {
        cancel = console_.readInt("1 — дособрать заказ, 2 — отменить заказ", 1, 2, 1) == 2;
    } else {
        cancel = console_.readInt("Заказ уже собран. Отменить его? 1 — да, 2 — нет", 1, 2, 2) == 1;
        if (!cancel) return;
    }
    std::cout << "\n";
    if (cancel) {
        fulfillment_.continueOrder(order.id, true);
        return;
    }
    fulfillment_.continueOrder(order.id, false);
}

void ConsoleMenu::transferMenu() {
    console_.printScenarioTitle("9. Перемещения между складами");
    const auto print = [](const Transfer& entry) {
        const auto name = [](int id) { return id == 0 ? "Центральный склад" : "Филиал"; };
        const char* status = entry.status == Transfer::Status::InTransit ? "в пути"
                           : entry.status == Transfer::Status::Received ? "принят" : "отклонён";
        std::cout << "Груз #" << entry.id << ": " << name(entry.source) << " → " << name(entry.destination)
                  << ", " << entry.sku << ", " << entry.quantity << " шт. — " << status;
        if (!entry.problem.empty()) std::cout << " (" << entry.problem << ")";
        std::cout << ".\n";
    };
    std::cout << "  1. Отправить груз\n  2. Принять груз\n  3. Посмотреть историю\n";
    const int action = console_.readInt("Действие", 1, 3, 1);
    if (action == 1) {
        const int from = console_.readInt("Отправитель: 1 — центральный склад, 2 — филиал", 1, 2, 1) - 1;
        std::cout << "Артикул (Enter = MLK-001): ";
        auto sku = console_.readRequiredLine();
        if (sku.empty()) sku = "MLK-001";
        const int quantity = console_.readInt("Количество", 1, 1000, 1);
        print(transfers_.send(from, 1 - from, sku, quantity));
        return;
    }
    const auto& history = transfers_.history();
    if (history.empty()) {
        std::cout << "Перемещений пока нет.\n";
        return;
    }
    for (const auto& entry : history) print(entry);
    if (action == 2) {
        int defaultId = history.back().id;
        for (const auto& entry : history) {
            if (entry.status == Transfer::Status::InTransit) { defaultId = entry.id; break; }
        }
        const int id = console_.readInt("Номер груза", 1, static_cast<int>(history.size()), defaultId);
        const auto entry = transfers_.receive(id);
        if (entry) print(*entry);
    }
}
