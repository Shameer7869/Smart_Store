#pragma once
#include "models.h"
#include "storage.h"
#include <vector>
#include <string>
#include <utility>

class StoreManager {
public:
    StoreManager();

    // Products
    void addProduct(int id, const std::string& name, Category cat,
                    double purchase, double selling, int qty);
    void updateProduct(int id, const std::string& name, Category cat,
                       double purchase, double selling, int qty);
    void deleteProduct(int id);
    std::vector<Product>&       allProducts();
    const std::vector<Product>& allProducts() const;
    Product*       findProduct(int id);
    const Product* findProduct(int id) const;
    std::vector<Product> searchProducts(const std::string& query) const;

    // Inventory
    void restock(int id, int qty);
    std::vector<Product> lowStock(int threshold = 10) const;

    // Sales
    Sale completeSale(const std::vector<SaleItem>& requestedItems);
    std::vector<Sale>&       sales();
    const std::vector<Sale>& sales() const;

    // Reports
    double totalRevenue() const;
    double totalProfit()  const;
    double todayRevenue() const;
    int    totalProducts() const;
    int    totalStockUnits() const;
    int    lowStockCount(int threshold = 10) const;
    int    totalSaleCount() const;
    std::vector<std::pair<std::string,int>> bestSellers(int topN) const;

private:
    ProductRepository productRepo;
    SalesRepository   salesRepo;
};

extern StoreManager* g_store;