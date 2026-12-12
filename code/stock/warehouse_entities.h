#pragma once

#include <optional>

#include "storage.h"
#include "shared/catalog_types.h"

#include <memory>
#include <string>
#include <vector>

enum class DeliveryNoteStatus { Created, Expected, Received, Completed, Discrepancy };
enum class DeliveryStatus { Expected, Arrived, Accepted, Discrepancy };
enum class StocktakeStatus { Created, InProgress, Completed };

// Резерв места в одной ячейке под позицию накладной.
struct CellReservation {
    std::string address;
    double volume;
};

class DeliveryNoteItem {
public:
    DeliveryNoteItem(int id, Product* product, int expectedQuantity);

    void setActualQuantity(int quantity);
    void setStorageCell(const std::string& address, double reservedVolume);
    void clearReservations() { reservations_.clear(); }
    int calculateDifference() const;
    bool isQuantityCorrect() const;
    void reject();
    void printInfo() const;

    Product* getProduct() const;
    int getExpectedQuantity() const;
    int getActualQuantity() const;
    const std::vector<CellReservation>& getReservations() const;
    double getReservedVolume() const;

private:
    int id_;
    int expectedQuantity_;
    int actualQuantity_ = 0;
    bool rejected_ = false;
    Product* product_;
    std::vector<CellReservation> reservations_;   // поставка может занять несколько ячеек
};

class Delivery;

class DeliveryNote {
public:
    DeliveryNote(int id, std::string number, std::string type, std::string dueDate);

    DeliveryNoteItem* addItem(std::unique_ptr<DeliveryNoteItem> item);
    bool checkQuantity() const;
    void setStatus(DeliveryNoteStatus status);
    void setDelivery(Delivery* delivery);
    std::unique_ptr<Notification> createNotification(int id, const std::string& message,
                                                     const std::string& role) const;
    void printInfo() const;

    static const char* statusText(DeliveryNoteStatus status);

    const std::vector<std::unique_ptr<DeliveryNoteItem>>& getItems() const;
    const std::string& getNumber() const;
    const std::string& getDueDate() const;
    const std::string& getType() const;
    DeliveryNoteStatus getStatus() const;
    Delivery* getDelivery() const;

private:
    int id_;
    std::string number_;
    std::string date_;
    std::string dueDate_;
    std::string type_;
    DeliveryNoteStatus status_ = DeliveryNoteStatus::Created;
    std::vector<std::unique_ptr<DeliveryNoteItem>> items_;
    Delivery* delivery_ = nullptr;
};

class Delivery {
public:
    Delivery(int id, std::shared_ptr<DeliveryNote> deliveryNote);

    void arrive();
    void accept();
    void acceptWithDiscrepancy();
    void printInfo() const;

    const std::shared_ptr<DeliveryNote>& getDeliveryNote() const;
    DeliveryStatus getStatus() const;

private:
    int id_;
    std::string arrivalDate_;
    DeliveryStatus status_ = DeliveryStatus::Expected;
    std::shared_ptr<DeliveryNote> deliveryNote_;
};

class StocktakeItem {
public:
    StocktakeItem(int id, Product* product, const std::string& address, int expectedQuantity, int batchId);

    void setActualQuantity(int quantity);
    int calculateDifference();
    bool isCorrect() const;
    void markForRecheck();
    void skipCount();
    bool isChecked() const;
    void excludeMissingBatch();
    void updateSnapshot(const std::string& address, int quantity);
    int getBatchId() const { return batchId_; }
    std::unique_ptr<Notification> createNotification(int id) const;
    void printInfo() const;

    int getDifference() const;
    std::optional<int> getActualQuantity() const;
    const std::string& getStatus() const;

private:
    int id_;
    int expectedQuantity_;
    int batchId_;
    std::optional<int> actualQuantity_;
    int difference_ = 0;
    std::string status_ = "не проверено";
    Product* product_;
    std::string address_;
};

class StocktakeSession {
public:
    explicit StocktakeSession(int id);

    void start();
    void finish();
    StocktakeItem* addItem(std::unique_ptr<StocktakeItem> item);
    bool isComplete() const;
    bool inProgress() const { return status_ == StocktakeStatus::InProgress; }
    int getId() const { return id_; }
    const auto& getItems() const { return items_; }
    void printInfo() const;

private:
    int id_;
    std::string date_;
    StocktakeStatus status_ = StocktakeStatus::Created;
    std::vector<std::unique_ptr<StocktakeItem>> items_;
};
