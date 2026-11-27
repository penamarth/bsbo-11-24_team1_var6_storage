#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

class StorageLocation;
class StorageCell;
class Product;

// Статус партии товара.
enum class BatchStatus { Received, Stored, Reserved, Depleted };

class GoodsBatch {
public:
    GoodsBatch(int id, Product& product, int quantity);

    void receive();
    bool reserveQuantity(int quantity);
    void decreaseQuantity(int quantity, bool fromReserve = false);
    void changeQuantity(int newQuantity);
    int getAvailableQuantity() const;
    std::shared_ptr<GoodsBatch> split(int newId, int partQuantity);
    double getUnitVolume() const;
    void updateStatus();
    void printInfo(const std::string& indent = "") const;

    static const char* statusText(BatchStatus status);

    int id;
    double getVolume() const;
    int quantity = 0;
    int reservedQuantity = 0;
    Product* const product;
    std::string locationTitle() const;
private:
    friend class BatchLocation;
    friend class StorageCell;
    friend class BufferZone;
    friend class Warehouse;
    class BatchLocation* location = nullptr;
public:
    BatchStatus status = BatchStatus::Received;


};

class StorageLocation {
public:
    virtual ~StorageLocation() = default;
    virtual StorageCell* findCell(double volume, bool emptyOnly) = 0;
    virtual void collectCells(std::vector<StorageCell*>& cells) = 0;
    virtual bool hasSpace(double volume) const = 0;
    virtual double getAvailableVolume() const = 0;
    virtual bool placeBatch(const std::shared_ptr<GoodsBatch>& batch) = 0;
    virtual bool removeBatch(GoodsBatch* batch) = 0;
    virtual void inventory() const = 0;
    virtual std::string getTitle() const = 0;

};

class BatchLocation : public StorageLocation {
public:
    BatchLocation(int id, double capacity);
    // Геттеры ничего не печатают — они нужны для строки состояния меню.
    int getId() const;
    double getCapacity() const;
    double getCurrentVolume() const;   // занятый объём = сумма объёмов партий
    const std::vector<std::shared_ptr<GoodsBatch>>& getBatches() const;

protected:
    static bool isValidVolume(double volume);
    bool addBatch(const std::shared_ptr<GoodsBatch>& batch);
    bool eraseBatch(GoodsBatch* batch);

    int id_;
    double capacity_;
    std::vector<std::shared_ptr<GoodsBatch>> batches_;
};

class StorageCell final : public BatchLocation {
public:
    StorageCell(int id, std::string address, double capacity);

    bool hasSpace(double volume) const override;
    double getAvailableVolume() const override;
    bool placeBatch(const std::shared_ptr<GoodsBatch>& batch) override;
    bool removeBatch(GoodsBatch* batch) override;
    void inventory() const override;
    std::string getTitle() const override;

    StorageCell* findCell(double volume, bool emptyOnly) override;
    void collectCells(std::vector<StorageCell*>& cells) override { cells.push_back(this); }
    bool reserveSpace(double volume);
    void releaseSpace(double volume);

    const std::string& getAddress() const;
    double getReservedVolume() const;

private:
    double freeVolume() const;

    std::string address_;
    double reservedVolume_ = 0.0;
};

class BufferZone final : public BatchLocation {
public:
    BufferZone(int id, std::string name, double capacity);

    bool hasSpace(double volume) const override;
    double getAvailableVolume() const override;
    bool placeBatch(const std::shared_ptr<GoodsBatch>& batch) override;
    bool removeBatch(GoodsBatch* batch) override;
    void inventory() const override;
    std::string getTitle() const override;

    StorageCell* findCell(double, bool) override { return nullptr; }
    void collectCells(std::vector<StorageCell*>&) override {}
    const std::string& getName() const;

private:
    std::string name_;
};

class LocationGroup : public StorageLocation {
public:
    explicit LocationGroup(std::string title);
    void addLocation(std::unique_ptr<StorageLocation> location);
    StorageCell* findCell(double volume, bool emptyOnly) override;
    void collectCells(std::vector<StorageCell*>& cells) override;
    bool hasSpace(double volume) const override;
    double getAvailableVolume() const override;
    bool placeBatch(const std::shared_ptr<GoodsBatch>& batch) override;
    bool removeBatch(GoodsBatch* batch) override;
    void inventory() const override;
    std::string getTitle() const override;
private:
    std::string title_;
    std::vector<std::unique_ptr<StorageLocation>> children_;
};

class Shelf final : public LocationGroup {
public:
    explicit Shelf(const std::string& number) : LocationGroup("полка " + number) {}
};

class StorageCabinet final : public LocationGroup {
public:
    explicit StorageCabinet(const std::string& number) : LocationGroup("шкаф " + number) {}
};

struct BatchView {
    int id;
    Product* product;
    int quantity, available;
    std::string place;
    double getVolume() const;
};

struct CellView {
    std::string address;
    double capacity, used, reserved;
    std::vector<BatchView> batches;
    double freeVolume() const { return capacity - used - reserved; }
};

class Warehouse final {
public:
    Warehouse(int id, std::string name, std::string address);

    std::optional<CellView> suggestCell(double volume) const;
    std::vector<CellView> cells() const;
    bool reconcile(const std::string& address, int batchId, int actual);
    bool pick(int batchId, int quantity);
    bool reserve(const std::string& address, double volume);
    void release(const std::string& address, double volume);
    bool placeAt(const std::string& address, const std::shared_ptr<GoodsBatch>& batch);
    bool receive(const std::shared_ptr<GoodsBatch>& batch) { return receiving_->placeBatch(batch); }
    bool stage(const std::shared_ptr<GoodsBatch>& batch) { return shipping_->placeBatch(batch); }
    bool isReceiving(const GoodsBatch& batch) const { return batch.location == receiving_.get(); }
    bool isShipping(const GoodsBatch& batch) const { return batch.location == shipping_.get(); }
    std::vector<BatchView> waiting() const;
    bool putAway(int id, const std::string& address, int quantity, int newId);
    auto stagedCount() const { return shipping_->getBatches().size(); }
    double shippingCapacity() const { return shipping_->getCapacity(); }
    double receivingFree() const { return receiving_->getAvailableVolume(); }
    bool placeBatch(const std::shared_ptr<GoodsBatch>& batch);
    bool removeBatch(GoodsBatch* batch);
    std::vector<BatchView> findBatches(const Product& product) const;
    double getAvailableVolume() const;
    void inventory() const;

    // Геттеры без вывода в консоль.
    int getId() const;
    const std::string& getName() const;
    const std::string& getAddress() const;
private:
    void addCabinet(std::unique_ptr<StorageCabinet> cabinet);
    StorageCell* findFreeCell(double volume) const;
    StorageCell* resolve(const std::string& address) const;
    std::vector<StorageCell*> getAllCells() const;
    int id_;
    std::string name_;
    std::string address_;
    std::vector<std::unique_ptr<StorageCabinet>> cabinets_;
    std::unique_ptr<BufferZone> receiving_, shipping_;
};
