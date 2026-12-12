#include "warehouse_entities.h"

#include <algorithm>
#include <ctime>
#include <iostream>
#include <utility>

namespace {

const char* deliveryStatusText(DeliveryStatus status) {
    switch (status) {
        case DeliveryStatus::Expected: return "ожидается";
        case DeliveryStatus::Arrived: return "прибыла";
        case DeliveryStatus::Accepted: return "принята";
        case DeliveryStatus::Discrepancy: return "принята с расхождением";
    }
    return "неизвестно";
}

} // namespace

// Даты

DeliveryNoteItem::DeliveryNoteItem(int id, Product* product, int expectedQuantity)
    : id_(id), expectedQuantity_(expectedQuantity), product_(product) {
    std::cout << "DeliveryNoteItem::DeliveryNoteItem: позиция «" << product_->getName()
              << "» создана, ожидается " << expectedQuantity_ << " шт.\n";
}

void DeliveryNoteItem::setActualQuantity(int quantity) {
    actualQuantity_ = quantity;
    std::cout << "DeliveryNoteItem::setActualQuantity: фактическое количество — " << quantity << " шт.\n";
}

void DeliveryNoteItem::setStorageCell(const std::string& address, double reservedVolume) {
    if (address.empty()) {
        return;
    }
    reservations_.push_back({address, reservedVolume});
    std::cout << "DeliveryNoteItem::setStorageCell: для позиции «" << product_->getName()
              << "» назначена ячейка " << address << ".\n";
}

int DeliveryNoteItem::calculateDifference() const {
    const int result = actualQuantity_ - expectedQuantity_;
    std::cout << "DeliveryNoteItem::calculateDifference: расхождение — " << result << " шт.\n";
    return result;
}

bool DeliveryNoteItem::isQuantityCorrect() const {
    const bool result = !rejected_ && actualQuantity_ == expectedQuantity_;
    std::cout << "DeliveryNoteItem::isQuantityCorrect: позиция «" << product_->getName() << "» — "
              << (rejected_ ? "отклонена" : (result ? "количество совпадает" : "количество не совпадает"))
              << ".\n";
    return result;
}

void DeliveryNoteItem::reject() {
    rejected_ = true;
    std::cout << "DeliveryNoteItem::reject: позиция «" << product_->getName() << "» отклонена.\n";
}

void DeliveryNoteItem::printInfo() const {
    std::cout << "DeliveryNoteItem::printInfo: позиция #" << id_ << " «" << product_->getName()
              << "», ожидается " << expectedQuantity_ << ", фактически " << actualQuantity_ << " шт.\n";
}

Product* DeliveryNoteItem::getProduct() const { return product_; }
int DeliveryNoteItem::getExpectedQuantity() const { return expectedQuantity_; }
int DeliveryNoteItem::getActualQuantity() const { return actualQuantity_; }
const std::vector<CellReservation>& DeliveryNoteItem::getReservations() const { return reservations_; }

double DeliveryNoteItem::getReservedVolume() const {
    double total = 0.0;
    for (const auto& reservation : reservations_) total += reservation.volume;
    return total;
}

// DeliveryNote

DeliveryNote::DeliveryNote(int id, std::string number, std::string type, std::string dueDate)
    : id_(id), number_(std::move(number)), date_(currentDate()), dueDate_(std::move(dueDate)),
      type_(std::move(type)) {
    std::cout << "DeliveryNote::DeliveryNote: накладная " << number_ << " (" << type_
              << ") создана, срок " << dueDate_ << ".\n";
}

DeliveryNoteItem* DeliveryNote::addItem(std::unique_ptr<DeliveryNoteItem> item) {
    DeliveryNoteItem* result = item.get();
    items_.push_back(std::move(item));
    std::cout << "DeliveryNote::addItem: позиция добавлена в накладную " << number_ << ".\n";
    return result;
}

bool DeliveryNote::checkQuantity() const {
    bool result = !items_.empty();
    for (const auto& item : items_) {
        if (!item->isQuantityCorrect()) result = false;
    }
    std::cout << "DeliveryNote::checkQuantity: по накладной " << number_ << " количество "
              << (result ? "сходится" : "НЕ сходится") << ".\n";
    return result;
}

void DeliveryNote::setStatus(DeliveryNoteStatus status) {
    status_ = status;
    std::cout << "DeliveryNote::setStatus: статус накладной " << number_ << " — "
              << statusText(status_) << ".\n";
}

void DeliveryNote::setDelivery(Delivery* delivery) {
    delivery_ = delivery;
    std::cout << "DeliveryNote::setDelivery: к накладной " << number_ << " привязана поставка.\n";
}

std::unique_ptr<Notification> DeliveryNote::createNotification(int id, const std::string& message,
                                                               const std::string& role) const {
    std::cout << "DeliveryNote::createNotification: уведомление по накладной " << number_ << ".\n";
    return std::make_unique<Notification>(id, "Поставка " + number_ + ": " + message, "Приёмка", role);
}

void DeliveryNote::printInfo() const {
    std::cout << "DeliveryNote::printInfo: накладная #" << id_ << " " << number_ << " (" << type_
              << ") от " << date_ << ", срок " << dueDate_ << ", позиций " << items_.size()
              << ", статус " << statusText(status_) << ".\n";
    for (const auto& item : items_) item->printInfo();
}

const char* DeliveryNote::statusText(DeliveryNoteStatus status) {
    switch (status) {
        case DeliveryNoteStatus::Created: return "создана";
        case DeliveryNoteStatus::Expected: return "ожидается";
        case DeliveryNoteStatus::Received: return "товар получен";
        case DeliveryNoteStatus::Completed: return "завершена";
        case DeliveryNoteStatus::Discrepancy: return "расхождение";
    }
    return "неизвестно";
}

const std::vector<std::unique_ptr<DeliveryNoteItem>>& DeliveryNote::getItems() const { return items_; }
const std::string& DeliveryNote::getNumber() const { return number_; }
const std::string& DeliveryNote::getDueDate() const { return dueDate_; }
const std::string& DeliveryNote::getType() const { return type_; }
DeliveryNoteStatus DeliveryNote::getStatus() const { return status_; }
Delivery* DeliveryNote::getDelivery() const { return delivery_; }

// Delivery

Delivery::Delivery(int id, std::shared_ptr<DeliveryNote> deliveryNote)
    : id_(id), deliveryNote_(std::move(deliveryNote)) {
    std::cout << "Delivery::Delivery: поставка #" << id_ << " по накладной "
              << deliveryNote_->getNumber() << " создана.\n";
    deliveryNote_->setDelivery(this);
}

void Delivery::arrive() {
    status_ = DeliveryStatus::Arrived;
    arrivalDate_ = currentDate();
    std::cout << "Delivery::arrive: поставка прибыла на склад " << arrivalDate_ << ".\n";
}

void Delivery::accept() {
    status_ = DeliveryStatus::Accepted;
    std::cout << "Delivery::accept: поставка принята.\n";
}

void Delivery::acceptWithDiscrepancy() {
    status_ = DeliveryStatus::Discrepancy;
    std::cout << "Delivery::acceptWithDiscrepancy: поставка принята с расхождением.\n";
}

void Delivery::printInfo() const {
    std::cout << "Delivery::printInfo: поставка #" << id_ << ", прибыла " << arrivalDate_
              << ", статус " << deliveryStatusText(status_) << ".\n";
}

const std::shared_ptr<DeliveryNote>& Delivery::getDeliveryNote() const { return deliveryNote_; }
DeliveryStatus Delivery::getStatus() const { return status_; }

// StocktakeItem

StocktakeItem::StocktakeItem(int id, Product* product, const std::string& address, int expectedQuantity, int batchId)
    : id_(id), expectedQuantity_(expectedQuantity), batchId_(batchId), product_(product), address_(address) {
    std::cout << "StocktakeItem::StocktakeItem: позиция создана, ячейка " << address_
              << ", товар «" << product_->getName() << "», по учёту " << expectedQuantity_ << " шт.\n";
}

void StocktakeItem::setActualQuantity(int quantity) {
    actualQuantity_ = quantity;
    std::cout << "StocktakeItem::setActualQuantity: фактически насчитано " << quantity << " шт.\n";
}

int StocktakeItem::calculateDifference() {
    difference_ = actualQuantity_ ? *actualQuantity_ - expectedQuantity_ : 0;
    if (difference_ == 0) {
        status_ = "проверено";
    } else {
        status_ = difference_ < 0 ? "недостача" : "излишек";
    }
    std::cout << "StocktakeItem::calculateDifference: расхождение — " << difference_
              << " шт., статус позиции — " << status_ << ".\n";
    return difference_;
}

bool StocktakeItem::isCorrect() const {
    const bool result = isChecked() && difference_ == 0;
    std::cout << "StocktakeItem::isCorrect: остаток " << (result ? "корректен" : "НЕ совпадает") << ".\n";
    return result;
}

void StocktakeItem::markForRecheck() {
    status_ = "повторная проверка";
    std::cout << "StocktakeItem::markForRecheck: ячейка " << address_
              << " отмечена для повторной проверки.\n";
}

void StocktakeItem::skipCount() {
    actualQuantity_.reset();
    difference_ = 0;
    markForRecheck();
}

void StocktakeItem::excludeMissingBatch() {
    actualQuantity_.reset();
    status_ = "партия выбыла из ячеек";
    difference_ = 0;
    std::cout << "StocktakeItem::excludeMissingBatch: партия #" << batchId_
              << " больше не числится в ячейках; остаток не меняется.\n";
}

void StocktakeItem::updateSnapshot(const std::string& address, int quantity) {
    address_ = address;
    expectedQuantity_ = quantity;
}

bool StocktakeItem::isChecked() const {
    return status_ != "не проверено" && status_ != "повторная проверка";
}

std::unique_ptr<Notification> StocktakeItem::createNotification(int id) const {
    std::cout << "StocktakeItem::createNotification: уведомление о расхождении.\n";
    const int amount = difference_ < 0 ? -difference_ : difference_;
    return std::make_unique<Notification>(
        id, "Ячейка " + address_ + ", «" + product_->getName() + "»: " + status_ +
            " " + std::to_string(amount) + " шт.",
        "Инвентаризация", "Оператор");
}

void StocktakeItem::printInfo() const {
    std::cout << "StocktakeItem::printInfo: позиция #" << id_ << ", ячейка " << address_
              << ", товар «" << product_->getName() << "», по учёту " << expectedQuantity_
              << (actualQuantity_ ? ", фактически " + std::to_string(*actualQuantity_) + " шт."
                                  : ", факт не указан")
              << ", статус — " << status_ << ".\n";
}

int StocktakeItem::getDifference() const { return difference_; }
std::optional<int> StocktakeItem::getActualQuantity() const { return actualQuantity_; }
const std::string& StocktakeItem::getStatus() const { return status_; }

// StocktakeSession

StocktakeSession::StocktakeSession(int id) : id_(id), date_(currentDate()) {
    std::cout << "StocktakeSession::StocktakeSession: сессия инвентаризации #" << id_
              << " от " << date_ << " создана.\n";
}

void StocktakeSession::start() {
    status_ = StocktakeStatus::InProgress;
    std::cout << "StocktakeSession::start: инвентаризация начата.\n";
}

void StocktakeSession::finish() {
    status_ = StocktakeStatus::Completed;
    std::cout << "StocktakeSession::finish: инвентаризация завершена.\n";
}

StocktakeItem* StocktakeSession::addItem(std::unique_ptr<StocktakeItem> item) {
    StocktakeItem* result = item.get();
    items_.push_back(std::move(item));
    std::cout << "StocktakeSession::addItem: позиция добавлена в сессию.\n";
    return result;
}

bool StocktakeSession::isComplete() const {
    const auto unchecked = std::count_if(items_.begin(), items_.end(),
        [](const std::unique_ptr<StocktakeItem>& item) { return !item->isChecked(); });
    std::cout << "StocktakeSession::isComplete: ";
    if (unchecked == 0) {
        std::cout << "все позиции закрыты.\n";
    } else {
        std::cout << "открыто позиций — " << unchecked << ".\n";
    }
    return unchecked == 0;
}

void StocktakeSession::printInfo() const {
    const char* statusText = status_ == StocktakeStatus::Completed ? "завершена"
                           : status_ == StocktakeStatus::InProgress ? "не завершена" : "создана";
    std::cout << "StocktakeSession::printInfo: сессия #" << id_ << " от " << date_
              << ", позиций " << items_.size() << ", статус — " << statusText << ".\n";
    for (const auto& item : items_) item->printInfo();
}
