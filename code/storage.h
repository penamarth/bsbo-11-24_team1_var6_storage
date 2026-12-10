#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

class StorageNode;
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
    friend class BatchHolder;
    friend class StorageCell;
    friend class BufferZone;
    friend class Warehouse;
    class BatchHolder* location = nullptr;
public:
    BatchStatus status = BatchStatus::Received;


};

class StorageNode {
public:
    virtual ~StorageNode() = default;
    virtual StorageCell* findCell(double volume, bool emptyOnly) = 0;
    virtual void collectCells(std::vector<StorageCell*>& cells) = 0;
    virtual double getAvailableVolume() const = 0;
    virtual void inventory() const = 0;

};

// Внутренний список партий одного физического места.
class BatchHolder final {
    friend class GoodsBatch;
    friend class StorageCell;
    friend class BufferZone;

    BatchHolder(std::string title, bool cell);
    ~BatchHolder();
    BatchHolder(const BatchHolder&) = delete;
    BatchHolder& operator=(const BatchHolder&) = delete;
    bool addBatch(const std::shared_ptr<GoodsBatch>& batch);
    bool eraseBatch(GoodsBatch* batch);
    double getCurrentVolume() const;

    std::string title_;
    bool cell_;
    std::vector<std::shared_ptr<GoodsBatch>> batches_;
};

class StorageCell final : public StorageNode {
public:
    StorageCell(std::string address, double capacity);

    bool hasSpace(double volume) const;
    double getAvailableVolume() const override;
    bool placeBatch(const std::shared_ptr<GoodsBatch>& batch);
    bool removeBatch(GoodsBatch* batch);
    void inventory() const override;
    bool contains(const GoodsBatch& batch) const { return batch.location == &stock_; }
    double getCapacity() const { return capacity_; }
    double getCurrentVolume() const { return stock_.getCurrentVolume(); }
    const auto& getBatches() const { return stock_.batches_; }

    StorageCell* findCell(double volume, bool emptyOnly) override;
    void collectCells(std::vector<StorageCell*>& cells) override { cells.push_back(this); }
    bool reserveSpace(double volume);
    void releaseSpace(double volume);

    const std::string& getAddress() const;
    double getReservedVolume() const;

private:
    double freeVolume() const;

    std::string address_;
    double capacity_;
    BatchHolder stock_;
    double reservedVolume_ = 0.0;
};

class BufferZone final {
public:
    BufferZone(std::string name, double capacity);

    bool hasSpace(double volume) const;
    double getAvailableVolume() const;
    bool placeBatch(const std::shared_ptr<GoodsBatch>& batch);
    bool removeBatch(GoodsBatch* batch);
    void inventory() const;
    bool contains(const GoodsBatch& batch) const { return batch.location == &stock_; }
    double getCapacity() const { return capacity_; }
    double getCurrentVolume() const { return stock_.getCurrentVolume(); }
    const auto& getBatches() const { return stock_.batches_; }

    const std::string& getName() const;

private:
    std::string name_;
    double capacity_;
    BatchHolder stock_;
};

class LocationGroup final : public StorageNode {
public:
    explicit LocationGroup(std::string title);
    void addLocation(std::unique_ptr<StorageNode> location);
    StorageCell* findCell(double volume, bool emptyOnly) override;
    void collectCells(std::vector<StorageCell*>& cells) override;
    double getAvailableVolume() const override;
    void inventory() const override;
private:
    std::string title_;
    std::vector<std::unique_ptr<StorageNode>> children_;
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
    bool stage(const std::shared_ptr<GoodsBatch>& batch, int quantity);
    bool canStageShipment(double volume, double alreadyStaged) const;
    bool needsDirectLoading(double volume) const;
    bool isReceiving(const GoodsBatch& batch) const { return receiving_->contains(batch); }
    bool isShipping(const GoodsBatch& batch) const { return shipping_->contains(batch); }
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
    StorageCell* findFreeCell(double volume) const;
    StorageCell* resolve(const std::string& address) const;
    std::vector<StorageCell*> getAllCells() const;
    int id_;
    std::string name_;
    std::string address_;
    std::unique_ptr<LocationGroup> layout_ = std::make_unique<LocationGroup>("склад");
    std::unique_ptr<BufferZone> receiving_, shipping_;
};
