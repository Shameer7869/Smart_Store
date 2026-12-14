#include "storage.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <algorithm>

// ---- CSV helpers ----

static std::string escapeCsv(const std::string& s) {
    if (s.find(',') == std::string::npos &&
        s.find('"') == std::string::npos &&
        s.find('\n') == std::string::npos)
        return s;
    std::string out = "\"";
    for (char c : s) {
        if (c == '"') out += "\"\"";
        else          out += c;
    }
    out += "\"";
    return out;
}

static std::vector<std::string> splitCsv(const std::string& line) {
    std::vector<std::string> fields;
    std::string cur;
    bool inQ = false;
    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (inQ) {
            if (c == '"') {
                if (i + 1 < line.size() && line[i + 1] == '"') { cur += '"'; ++i; }
                else                                            inQ = false;
            } else cur += c;
        } else {
            if      (c == '"') inQ = true;
            else if (c == ',') { fields.push_back(cur); cur.clear(); }
            else                cur += c;
        }
    }
    fields.push_back(cur);
    return fields;
}

// ---- ProductRepository ----

ProductRepository::ProductRepository(const std::string& path) : filePath(path) {}

void ProductRepository::load() {
    products.clear();
    std::ifstream f(filePath);
    if (!f.is_open()) {
        // First run — seed sample data
        products.push_back({101, "Rice 5kg",        Category::Grains,    850.0, 1050.0, 40});
        products.push_back({102, "Cooking Oil 1L",  Category::Oils,      480.0, 620.0,  12});
        products.push_back({103, "Milk 1L",         Category::Dairy,     120.0, 160.0,  25});
        products.push_back({104, "Cola 500ml",      Category::Beverages,  60.0,  95.0,  60});
        products.push_back({105, "Biscuits Pack",   Category::Snacks,     45.0,  75.0,   8});
        save();
        return;
    }
    std::string line;
    bool firstLine = true;
    while (std::getline(f, line)) {
        if (line.empty()) continue;
        if (firstLine) { firstLine = false; if (line.find("id,name") != std::string::npos) continue; }
        auto f2 = splitCsv(line);
        if (f2.size() < 6) continue;
        try {
            Product p;
            p.id            = std::stoi(f2[0]);
            p.name          = f2[1];
            p.category      = stringToCategory(f2[2]);
            p.purchasePrice = std::stod(f2[3]);
            p.sellingPrice  = std::stod(f2[4]);
            p.quantity      = std::stoi(f2[5]);
            products.push_back(p);
        } catch (...) { /* skip malformed row */ }
    }
}

void ProductRepository::save() const {
    std::ofstream f(filePath);
    if (!f.is_open()) return;
    f << "id,name,category,purchase,selling,quantity\n";
    for (const auto& p : products) {
        f << p.id << ','
          << escapeCsv(p.name) << ','
          << escapeCsv(categoryToString(p.category)) << ','
          << p.purchasePrice << ','
          << p.sellingPrice  << ','
          << p.quantity      << '\n';
    }
}

std::vector<Product>&       ProductRepository::getAll()       { return products; }
const std::vector<Product>& ProductRepository::getAll() const { return products; }
size_t                      ProductRepository::count()  const { return products.size(); }

Product* ProductRepository::findById(int id) {
    for (auto& p : products) if (p.id == id) return &p;
    return nullptr;
}
const Product* ProductRepository::findById(int id) const {
    for (const auto& p : products) if (p.id == id) return &p;
    return nullptr;
}

void ProductRepository::add(const Product& p) {
    products.push_back(p);
    save();
}

bool ProductRepository::update(const Product& p) {
    for (auto& x : products) {
        if (x.id == p.id) { x = p; save(); return true; }
    }
    return false;
}

bool ProductRepository::remove(int id) {
    auto it = std::remove_if(products.begin(), products.end(),
        [id](const Product& p) { return p.id == id; });
    if (it == products.end()) return false;
    products.erase(it, products.end());
    save();
    return true;
}

// ---- SalesRepository ----

SalesRepository::SalesRepository(const std::string& path) : filePath(path) {}

void SalesRepository::load() {
    sales.clear();
    std::ifstream f(filePath);
    if (!f.is_open()) return;

    std::string line;
    Sale* current = nullptr;
    while (std::getline(f, line)) {
        if (line.empty()) continue;
        auto f2 = splitCsv(line);
        if (f2.empty()) continue;
        if (f2[0] == "SALE" && f2.size() >= 5) {
            try {
                Sale s;
                s.saleId = std::stoi(f2[1]);
                s.date   = f2[2];
                s.total  = std::stod(f2[3]);
                s.profit = std::stod(f2[4]);
                sales.push_back(s);
                current = &sales.back();
            } catch (...) { current = nullptr; }
        } else if (f2[0] == "ITEM" && f2.size() >= 6 && current) {
            try {
                SaleItem it;
                it.productId   = std::stoi(f2[1]);
                it.productName = f2[2];
                it.quantity    = std::stoi(f2[3]);
                it.unitPrice   = std::stod(f2[4]);
                it.lineTotal   = std::stod(f2[5]);
                current->items.push_back(it);
            } catch (...) { /* skip */ }
        }
    }
}

void SalesRepository::save() const {
    std::ofstream f(filePath);
    if (!f.is_open()) return;
    for (const auto& s : sales) {
        f << "SALE," << s.saleId << ',' << escapeCsv(s.date) << ','
          << s.total << ',' << s.profit << '\n';
        for (const auto& it : s.items) {
            f << "ITEM," << it.productId << ','
              << escapeCsv(it.productName) << ','
              << it.quantity << ','
              << it.unitPrice << ','
              << it.lineTotal << '\n';
        }
    }
}

void SalesRepository::append(const Sale& s) {
    sales.push_back(s);
    save();
}

std::vector<Sale>&       SalesRepository::getAll()       { return sales; }
const std::vector<Sale>& SalesRepository::getAll() const { return sales; }

int SalesRepository::nextSaleId() const {
    int m = 0;
    for (const auto& s : sales) if (s.saleId > m) m = s.saleId;
    return m + 1;
}