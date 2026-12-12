#pragma once
#include <string>

// Дата в формате ДД.ММ.ГГГГ (сегодня + daysFromToday).
std::string currentDate(int daysFromToday = 0);
// Дата ДД.ММ.ГГГГ -> число ГГГГММДД, чтобы даты можно было сравнивать.
int dateKey(const std::string& date);

class Product {
public:
    Product(int id, std::string name, std::string sku, double unitVolume);

    void printInfo() const;
    int getId() const;
    const std::string& getName() const;
    const std::string& getSku() const;
    double getUnitVolume() const;

private:
    int id_;
    std::string name_;
    std::string sku_;
    double unitVolume_;
};

class Notification {
public:
    Notification(int id, std::string message, std::string type, std::string recipientRole);

    void send() const;
    void markAsRead();
    void printInfo() const;
    bool isRead() const;

private:
    int id_;
    std::string message_;
    std::string date_;
    std::string type_;
    std::string recipientRole_;
    bool isRead_ = false;
};
