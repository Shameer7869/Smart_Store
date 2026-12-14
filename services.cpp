#include "services.h"
#include <stdexcept>
#include <algorithm>
#include <ctime>
#include <sstream>
#include <cstdio>
#include <cctype>

StoreManager* g_store = nullptr;

static const char* CategoryNames[] = {
    "Grains", "Oils", "Dairy", "Beverages", "Snacks", "Household", "Other"
};

std::string categoryToString(Category c) {
    int i = (int)c;
    if (i < 0 || i >= (int)Category::COUNT) return "Other";
    return CategoryNames[i];
}

Category stringToCategory(const std::string& s) {
    for (int i = 0; i < (int)Category::COUNT; ++i)
        if (s == CategoryNames[i]) return (Category)i;
    return Category::Other;
}

static std::string todayStr() {
    time_t t = time(nullptr);
    tm lt; localtime_s(&lt, &t);
    char buf[16];
    snprintf(buf, sizeof(buf), "%04d-%02d-%02d",
             lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday);
    return buf;
}

StoreManager::StoreManager()
    : productRepo("data/products.csv"), salesRepo("data/sales.csv") {
    productRepo.load();
    salesRepo.load();
}

void StoreManager::addProduct(int id, const std::string& name, Category cat,
                              double purchase, double selling, int qty) {
    if (id <= 0)              throw std::invalid_argument("Product ID must be positive.");
    if (name.empty())         throw std::invalid_argument("Product name cannot be empty.");
    if (purchase < 0 || selling < 0)
                              throw std::invalid_argument("Prices cannot be negative.");
    if (qty < 0)              throw std::invalid_argument("Quantity cannot be negative.");
    if (selling < purchase)   throw std::invalid_argument("Selling price must be >= purchase price.");
    if (productRepo.findById(id))
                              throw std::runtime_error("Product ID already exists.");
    Product p;
    p.id = id; p.name = name; p.category = cat;
    p.purchasePrice = purchase; p.sellingPrice = selling; p.quantity = qty;
    productRepo.add(p);
}

void StoreManager::updateProduct(int id, const std::string& name, Category cat,
                                 double purchase, double selling, int qty) {
    if (!productRepo.findById(id)) throw std::runtime_error("Product not found.");
    if (name.empty())         throw std::invalid_argument("Product name cannot be empty.");
    if (purchase < 0 || selling < 0)
                              throw std::invalid_argument("Prices cannot be negative.");
    if (qty < 0)              throw std::invalid_argument("Quantity cannot be negative.");
    Product p;
    p.id = id; p.name = name; p.category = cat;
    p.purchasePrice = purchase; p.sellingPrice = selling; p.quantity = qty;
    productRepo.update(p);
}

void StoreManager::deleteProduct(int id) {
    if (!productRepo.remove(id)) throw std::runtime_error("Product not found.");
}

std::vector<Product>&       StoreManager::allProducts()       { return productRepo.getAll(); }
const std::vector<Product>& StoreManager::allProducts() const { return productRepo.getAll(); }
Product*                    StoreManager::findProduct(int id) { return productRepo.findById(id); }
const Product*              StoreManager::findProduct(int id) const { return productRepo.findById(id); }

std::vector<Product> StoreManager::searchProducts(const std::string& q) const {
    if (q.empty()) return productRepo.getAll();
    std::vector<Product> out;
    std::string ql = q;
    std::transform(ql.begin(), ql.end(), ql.begin(), ::tolower);
    for (const auto& p : productRepo.getAll()) {
        std::string nl = p.name;
        std::transform(nl.begin(), nl.end(), nl.begin(), ::tolower);
        if (nl.find(ql) != std::string::npos || std::to_string(p.id) == q)
            out.push_back(p);
    }
    return out;
}

void StoreManager::restock(int id, int qty) {
    if (qty <= 0) throw std::invalid_argument("Restock quantity must be positive.");
    Product* p = productRepo.findById(id);
    if (!p) throw std::runtime_error("Product not found.");
    p->quantity += qty;
    productRepo.save();
}

std::vector<Product> StoreManager::lowStock(int threshold) const {
    std::vector<Product> out;
    for (const auto& p : productRepo.getAll())
        if (p.quantity <= threshold) out.push_back(p);
    return out;
}

Sale StoreManager::completeSale(const std::vector<SaleItem>& requestedItems) {
    if (requestedItems.empty()) throw std::invalid_argument("Cart is empty.");
    for (const auto& it : requestedItems) {
        Product* p = productRepo.findById(it.productId);
        if (!p) throw std::runtime_error("Product not found (id " + std::to_string(it.productId) + ").");
        if (it.quantity <= 0)
            throw std::invalid_argument("Quantity must be positive for " + p->name + ".");
        if (it.quantity > p->quantity)
            throw std::runtime_error("Not enough stock for " + p->name +
                " (available: " + std::to_string(p->quantity) + ").");
    }
    Sale s;
    s.saleId = salesRepo.nextSaleId();
    s.date   = todayStr();
    for (const auto& req : requestedItems) {
        Product* p = productRepo.findById(req.productId);
        SaleItem it;
        it.productId   = p->id;
        it.productName = p->name;
        it.quantity    = req.quantity;
        it.unitPrice   = p->sellingPrice;
        it.lineTotal   = it.quantity * it.unitPrice;
        s.total  += it.lineTotal;
        s.profit += it.quantity * (p->sellingPrice - p->purchasePrice);
        s.items.push_back(it);
        p->quantity -= it.quantity;
    }
    productRepo.save();
    salesRepo.append(s);
    return s;
}

std::vector<Sale>&       StoreManager::sales()       { return salesRepo.getAll(); }
const std::vector<Sale>& StoreManager::sales() const { return salesRepo.getAll(); }

double StoreManager::totalRevenue() const {
    double t = 0; for (const auto& s : salesRepo.getAll()) t += s.total; return t;
}
double StoreManager::totalProfit() const {
    double t = 0; for (const auto& s : salesRepo.getAll()) t += s.profit; return t;
}
double StoreManager::todayRevenue() const {
    double t = 0; std::string d = todayStr();
    for (const auto& s : salesRepo.getAll()) if (s.date == d) t += s.total;
    return t;
}
int StoreManager::totalProducts()   const { return (int)productRepo.count(); }
int StoreManager::totalSaleCount()  const { return (int)salesRepo.getAll().size(); }
int StoreManager::totalStockUnits() const {
    int t = 0; for (const auto& p : productRepo.getAll()) t += p.quantity; return t;
}
int StoreManager::lowStockCount(int th) const {
    int t = 0; for (const auto& p : productRepo.getAll()) if (p.quantity <= th) ++t;
    return t;
}

std::vector<std::pair<std::string,int>> StoreManager::bestSellers(int topN) const {
    std::vector<std::pair<std::string,int>> out;
    for (const auto& s : salesRepo.getAll())
        for (const auto& it : s.items) {
            bool found = false;
            for (auto& p : out)
                if (p.first == it.productName) { p.second += it.quantity; found = true; break; }
            if (!found) out.push_back({it.productName, it.quantity});
        }
    std::sort(out.begin(), out.end(),
              [](const auto& a, const auto& b){ return a.second > b.second; });
    if ((int)out.size() > topN) out.resize(topN);
    return out;
}