#include "catalog_types.h"
#include <ctime>
#include <iostream>
#include <utility>

std::string currentDate(int daysFromToday) {
    const std::time_t now = std::time(nullptr) + static_cast<std::time_t>(daysFromToday) * 24 * 60 * 60;
    const std::tm* local = std::localtime(&now);
    char buffer[16] = {};
    std::strftime(buffer, sizeof(buffer), "%d.%m.%Y", local);
    return buffer;
}

int dateKey(const std::string& date) {
    // ДД.ММ.ГГГГ
    if (date.size() != 10) {
        return 0;
    }
    const int day = std::stoi(date.substr(0, 2));
    const int month = std::stoi(date.substr(3, 2));
    const int year = std::stoi(date.substr(6, 4));
    return year * 10000 + month * 100 + day;
}

// Product

Product::Product(int id, std::string name, std::string sku, double unitVolume)
    : id_(id), name_(std::move(name)), sku_(std::move(sku)), unitVolume_(unitVolume) {
    std::cout << "Product::Product: товар «" << name_ << "» создан.\n";
}

void Product::printInfo() const {
    std::cout << "Product::printInfo: #" << id_ << " «" << name_ << "», артикул "
              << sku_ << ", объём единицы " << unitVolume_ << " м³.\n";
}

int Product::getId() const { return id_; }
const std::string& Product::getName() const { return name_; }
const std::string& Product::getSku() const { return sku_; }
double Product::getUnitVolume() const { return unitVolume_; }

// Notification

Notification::Notification(int id, std::string message, std::string type, std::string recipientRole)
    : id_(id), message_(std::move(message)), date_(currentDate()), type_(std::move(type)),
      recipientRole_(std::move(recipientRole)) {
    std::cout << "Notification::Notification: уведомление создано.\n";
}

void Notification::send() const {
    std::cout << "Notification::send: «" << message_ << "» отправлено роли «" << recipientRole_ << "».\n";
}

void Notification::markAsRead() {
    isRead_ = true;
}

void Notification::printInfo() const {
    std::cout << "Notification::printInfo: #" << id_ << (isRead_ ? "   " : " * ") << date_
              << " [" << type_ << "] " << message_ << " (получатель: " << recipientRole_ << ")\n";
}

bool Notification::isRead() const { return isRead_; }

// DeliveryNoteItem
