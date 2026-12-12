#pragma once
#include "catalog_types.h"
#include <memory>
#include <vector>

class ProductCatalog {
public:
    ProductCatalog();
    Product* findBySku(const std::string& sku) const;
    Product& at(std::size_t index) const { return *products_.at(index); }
    std::size_t size() const { return products_.size(); }
private:
    std::vector<std::unique_ptr<Product>> products_;
};
