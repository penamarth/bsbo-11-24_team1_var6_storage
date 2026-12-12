#include "product_catalog.h"

ProductCatalog::ProductCatalog() {
    products_.push_back(std::make_unique<Product>(10, "Молоко 3,2%", "MLK-001", 0.02));
    products_.push_back(std::make_unique<Product>(11, "Мука пшеничная 2 кг", "FLR-002", 0.05));
    products_.push_back(std::make_unique<Product>(12, "Сахар 1 кг", "SGR-001", 0.03));
}

Product* ProductCatalog::findBySku(const std::string& sku) const {
    for (const auto& product : products_)
        if (product->getSku() == sku) return product.get();
    return nullptr;
}
