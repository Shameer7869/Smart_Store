#pragma once
#include "models.h"
#include <vector>
#include <string>

class ProductRepository {
public:
    explicit ProductRepository(const std::string& path);
    void load();
    void save() const;
    std::vector<Product>&       getAll();
    const std::vector<Product>& getAll() const;
    Product*       findById(int id);         // pointer return
    const Product* findById(int id) const;
    void add(const Product& p);
    bool update(const Product& p);
    bool remove(int id);
    size_t count() const;

private:
    std::vector<Product> products;
    std::string          filePath;
};

class SalesRepository {
public:
    explicit SalesRepository(const std::string& path);
    void load();
    void save() const;
    void append(const Sale& s);
    std::vector<Sale>&       getAll();
    const std::vector<Sale>& getAll() const;
    int  nextSaleId() const;

private:
    std::vector<Sale> sales;
    std::string       filePath;
};