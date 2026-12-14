#pragma once
#include <string>
#include <vector>

// Enum — demonstrates enum class
enum class Category {
    Grains = 0,
    Oils,
    Dairy,
    Beverages,
    Snacks,
    Household,
    Other,
    COUNT
};

inline const wchar_t* CategoryNamesW[] = {
    L"Grains", L"Oils", L"Dairy", L"Beverages",
    L"Snacks", L"Household", L"Other"
};

std::string  categoryToString(Category c);
Category     stringToCategory(const std::string& s);

// Structures — demonstrates struct
struct Product {
    int          id            = 0;
    std::string  name;
    Category     category      = Category::Other;
    double       purchasePrice = 0.0;
    double       sellingPrice  = 0.0;
    int          quantity      = 0;
};

struct SaleItem {
    int         productId   = 0;
    std::string productName;      // snapshot at time of sale
    int         quantity    = 0;
    double      unitPrice   = 0.0;
    double      lineTotal   = 0.0;
};

struct Sale {
    int                  saleId = 0;
    std::string          date;    // YYYY-MM-DD
    std::vector<SaleItem> items;  // dynamic array — multiple products per sale
    double               total  = 0.0;
    double               profit = 0.0;
};