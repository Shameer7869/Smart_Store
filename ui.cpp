#include "ui.h"
#include "theme.h"
#include "services.h"
#include "models.h"
#include <string>
#include <vector>
#include <stdexcept>
#include <sstream>
#include <cwchar>
#include <dwmapi.h>

#pragma comment(lib, "dwmapi.lib")
#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

// ============================================================
// Helpers
// ============================================================
static std::wstring W(const std::string& s) { return widen(s); }
static std::wstring Money(double v) { wchar_t b[64]; swprintf_s(b, L"Rs %.2f", v); return b; }
static std::wstring Num (double v) { wchar_t b[64]; swprintf_s(b, L"%.2f", v);    return b; }
static std::wstring I2W (int v)    { return std::to_wstring(v); }

static std::wstring GetText(HWND h) {
    wchar_t buf[512]; GetWindowTextW(h, buf, 512); return buf;
}
static std::wstring GetComboText(HWND cb) {
    int i = (int)SendMessageW(cb, CB_GETCURSEL, 0, 0);
    if (i < 0) return L"";
    wchar_t buf[128]; SendMessageW(cb, CB_GETLBTEXT, i, (LPARAM)buf); return buf;
}
static int ParseInt(const std::wstring& s, const wchar_t* field) {
    if (s.empty()) throw std::invalid_argument(std::string("Missing ") + narrow(field) + ".");
    try { return std::stoi(narrow(s)); }
    catch (...) { throw std::invalid_argument(std::string("Invalid ") + narrow(field) + "."); }
}
static double ParseDouble(const std::wstring& s, const wchar_t* field) {
    if (s.empty()) throw std::invalid_argument(std::string("Missing ") + narrow(field) + ".");
    try { return std::stod(narrow(s)); }
    catch (...) { throw std::invalid_argument(std::string("Invalid ") + narrow(field) + "."); }
}

// ============================================================
// App state
// ============================================================
struct AppState {
    HWND hwnd = NULL;
    HWND sidebarButtons[PAGE_COUNT] = {0};
    int  currentPage = -1;
    std::vector<std::pair<int,int>> cart;
    Sale lastBill;
    bool hasBill = false;
};
static AppState g_app;
static std::vector<HWND> g_pageControls[PAGE_COUNT];

static void Reg(int page, HWND h) { if (h) g_pageControls[page].push_back(h); }

// ============================================================
// Forward declarations
// ============================================================
static void ShowPage(int page);
static void RefreshProducts();
static void RefreshInventory();
static void RefreshCart();
static void RefreshHistory();
static void RefreshReports();
static void RefreshBill();

// ============================================================
// Button subclass (hover tracking)
// ============================================================
static LRESULT CALLBACK ButtonSubclass(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                       UINT_PTR, DWORD_PTR) {
    switch (msg) {
        case WM_MOUSEMOVE:
            if (!GetWindowLongPtrW(hwnd, GWLP_USERDATA)) {
                SetWindowLongPtrW(hwnd, GWLP_USERDATA, 1);
                TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
                TrackMouseEvent(&tme);
                InvalidateRect(hwnd, NULL, TRUE);
            }
            break;
        case WM_MOUSELEAVE:
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            InvalidateRect(hwnd, NULL, TRUE);
            break;
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
}

// ============================================================
// ListView helpers
// ============================================================
static void AddColumn(HWND lv, int idx, const wchar_t* name, int w) {
    LVCOLUMNW c = {0};
    c.mask = LVCF_TEXT | LVCF_WIDTH;
    c.pszText = (LPWSTR)name;
    c.cx = w;
    ListView_InsertColumn(lv, idx, &c);
}
static void AddRow(HWND lv, std::initializer_list<std::wstring> vals, LPARAM data = 0) {
    std::vector<std::wstring> v(vals);
    if (v.empty()) return;
    LVITEMW it = {0};
    it.mask = LVIF_TEXT | LVIF_PARAM;
    it.iItem = ListView_GetItemCount(lv);
    it.pszText = (LPWSTR)v[0].c_str();
    it.lParam = data;
    int idx = ListView_InsertItem(lv, &it);
    for (size_t i = 1; i < v.size(); ++i)
        ListView_SetItemText(lv, idx, (int)i, (LPWSTR)v[i].c_str());
}
static void ClearLV(HWND lv) { ListView_DeleteAllItems(lv); }
static LPARAM SelectedLVData(HWND lv) {
    int idx = ListView_GetNextItem(lv, -1, LVNI_SELECTED);
    if (idx < 0) return 0;
    LVITEMW it = {0}; it.mask = LVIF_PARAM; it.iItem = idx;
    ListView_GetItem(lv, &it);
    return it.lParam;
}
static HWND MakeLV(HWND parent, int id, int x, int y, int w, int h) {
    HWND lv = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
        WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
        x, y, w, h, parent, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    ListView_SetExtendedListViewStyle(lv,
        LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
    SendMessageW(lv, WM_SETFONT, (WPARAM)g_fontBody, TRUE);
    ListView_SetBkColor(lv, C_SURFACE);
    ListView_SetTextBkColor(lv, C_SURFACE);
    ListView_SetTextColor(lv, C_TEXT);
    SetWindowTheme(lv, L"DarkMode_Explorer", NULL);
    return lv;
}

// ============================================================
// Control factories
// ============================================================
static HWND MakeStatic(HWND p, const wchar_t* text, int x,int y,int w,int h) {
    HWND s = CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE | SS_LEFT,
        x, y, w, h, p, NULL, GetModuleHandleW(NULL), NULL);
    SendMessageW(s, WM_SETFONT, (WPARAM)g_fontBody, TRUE);
    return s;
}
static HWND MakeEdit(HWND p, int id, int x,int y,int w,int h, bool numOnly=false) {
    DWORD st = WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL;
    if (numOnly) st |= ES_NUMBER;
    HWND e = CreateWindowExW(0, L"EDIT", L"", st,
        x, y, w, h, p, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    SendMessageW(e, WM_SETFONT, (WPARAM)g_fontBody, TRUE);
    return e;
}
static HWND MakeButton(HWND p, int id, const wchar_t* text, int x,int y,int w,int h) {
    HWND b = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        x, y, w, h, p, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    SendMessageW(b, WM_SETFONT, (WPARAM)g_fontBody, TRUE);
    SetWindowSubclass(b, ButtonSubclass, 1, 0);
    return b;
}
static HWND MakeReadOnlyMultiline(HWND p, int id, int x,int y,int w,int h, bool mono=false) {
    HWND e = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
        x, y, w, h, p, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    SendMessageW(e, WM_SETFONT, (WPARAM)(mono ? g_fontMono : g_fontBody), TRUE);
    return e;
}

// ============================================================
// Safe call wrapper
// ============================================================
template <class F>
static bool SafeCall(F&& fn) {
    try { fn(); return true; }
    catch (const std::exception& e) {
        MessageBoxW(g_app.hwnd, widen(e.what()).c_str(), L"Error", MB_ICONERROR);
        return false;
    }
}

// ============================================================
// Sidebar
// ============================================================
static void CreateSidebar(HWND hwnd) {
    const wchar_t* labels[PAGE_COUNT] = {
        L"Dashboard", L"Products", L"Inventory",
        L"New Sale", L"Billing", L"Sales History", L"Reports"
    };
    for (int i = 0; i < PAGE_COUNT; ++i) {
        HWND b = CreateWindowExW(0, L"BUTTON", labels[i],
            WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            10, 110 + i * 58, 180, 46, hwnd,
            (HMENU)(INT_PTR)(ID_SIDEBAR_BASE + i), GetModuleHandleW(NULL), NULL);
        SendMessageW(b, WM_SETFONT, (WPARAM)g_fontHeading, TRUE);
        SetWindowSubclass(b, ButtonSubclass, 1, 0);
        g_app.sidebarButtons[i] = b;
    }
}

// ============================================================
// Page builders
// ============================================================
static void CreateProductsPage(HWND hwnd) {
    int y = 90;
    Reg(PAGE_PRODUCTS, MakeEdit  (hwnd, ID_PROD_SEARCH,     220, y, 300, 28));
    Reg(PAGE_PRODUCTS, MakeButton(hwnd, ID_PROD_SEARCH_BTN, L"Search",  530, y,  90, 28));
    Reg(PAGE_PRODUCTS, MakeButton(hwnd, ID_PROD_REFRESH,    L"Refresh", 630, y,  90, 28));

    HWND lv = MakeLV(hwnd, ID_PRODUCTS_LIST, 220, 130, 860, 300);
    AddColumn(lv, 0, L"ID",       60);
    AddColumn(lv, 1, L"Name",    260);
    AddColumn(lv, 2, L"Category",120);
    AddColumn(lv, 3, L"Purchase",110);
    AddColumn(lv, 4, L"Selling", 110);
    AddColumn(lv, 5, L"Stock",   100);
    Reg(PAGE_PRODUCTS, lv);

    int fy = 450;
    Reg(PAGE_PRODUCTS, MakeStatic(hwnd, L"ID:",      220, fy,  40, 24));
    Reg(PAGE_PRODUCTS, MakeEdit  (hwnd, ID_PROD_ID,  260, fy,  70, 26, true));
    Reg(PAGE_PRODUCTS, MakeStatic(hwnd, L"Name:",    350, fy,  50, 24));
    Reg(PAGE_PRODUCTS, MakeEdit  (hwnd, ID_PROD_NAME,400, fy, 200, 26));
    Reg(PAGE_PRODUCTS, MakeStatic(hwnd, L"Category:",620, fy,  70, 24));

    HWND cb = CreateWindowExW(0, L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
        690, fy, 140, 200, hwnd, (HMENU)ID_PROD_CAT, GetModuleHandleW(NULL), NULL);
    SendMessageW(cb, WM_SETFONT, (WPARAM)g_fontBody, TRUE);
    for (int i = 0; i < (int)Category::COUNT; ++i)
        SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)CategoryNamesW[i]);
    SendMessageW(cb, CB_SETCURSEL, 0, 0);
    Reg(PAGE_PRODUCTS, cb);

    int fy2 = 486;
    Reg(PAGE_PRODUCTS, MakeStatic(hwnd, L"Purchase:", 220, fy2,  70, 24));
    Reg(PAGE_PRODUCTS, MakeEdit  (hwnd, ID_PROD_PURCHASE, 290, fy2, 100, 26));
    Reg(PAGE_PRODUCTS, MakeStatic(hwnd, L"Selling:",  410, fy2,  60, 24));
    Reg(PAGE_PRODUCTS, MakeEdit  (hwnd, ID_PROD_SELLING, 470, fy2, 100, 26));
    Reg(PAGE_PRODUCTS, MakeStatic(hwnd, L"Qty:",      590, fy2,  40, 24));
    Reg(PAGE_PRODUCTS, MakeEdit  (hwnd, ID_PROD_QTY,  630, fy2,  80, 26, true));

    int fy3 = 526;
    Reg(PAGE_PRODUCTS, MakeButton(hwnd, ID_PROD_ADD,    L"Add",    220, fy3, 110, 32));
    Reg(PAGE_PRODUCTS, MakeButton(hwnd, ID_PROD_UPDATE, L"Update", 340, fy3, 110, 32));
    Reg(PAGE_PRODUCTS, MakeButton(hwnd, ID_PROD_DELETE, L"Delete", 460, fy3, 110, 32));
}

static void CreateInventoryPage(HWND hwnd) {
    HWND lv = MakeLV(hwnd, ID_INV_LIST, 220, 90, 860, 250);
    AddColumn(lv, 0, L"ID",       60);
    AddColumn(lv, 1, L"Name",    280);
    AddColumn(lv, 2, L"Category",140);
    AddColumn(lv, 3, L"Stock",   120);
    AddColumn(lv, 4, L"Status",  180);
    Reg(PAGE_INVENTORY, lv);

    int y = 360;
    Reg(PAGE_INVENTORY, MakeStatic(hwnd, L"Product ID:",     220, y,  90, 24));
    Reg(PAGE_INVENTORY, MakeEdit  (hwnd, ID_INV_RESTOCK_ID,  310, y,  90, 26, true));
    Reg(PAGE_INVENTORY, MakeStatic(hwnd, L"Qty:",            420, y,  40, 24));
    Reg(PAGE_INVENTORY, MakeEdit  (hwnd, ID_INV_RESTOCK_QTY, 460, y,  90, 26, true));
    Reg(PAGE_INVENTORY, MakeButton(hwnd, ID_INV_RESTOCK_BTN, L"Restock", 560, y, 130, 26));
    Reg(PAGE_INVENTORY, MakeButton(hwnd, ID_INV_REFRESH,     L"Refresh", 700, y, 110, 26));

    Reg(PAGE_INVENTORY, MakeStatic(hwnd, L"Low-Stock Products (qty <= 10):", 220, 410, 400, 24));
    HWND low = MakeLV(hwnd, ID_INV_LOW_LIST, 220, 440, 860, 240);
    AddColumn(low, 0, L"ID",       60);
    AddColumn(low, 1, L"Name",    360);
    AddColumn(low, 2, L"Category",180);
    AddColumn(low, 3, L"Stock",   180);
    Reg(PAGE_INVENTORY, low);
}

static void CreatePosPage(HWND hwnd) {
    int y = 90;
    Reg(PAGE_POS, MakeStatic(hwnd, L"Product ID:", 220, y,  90, 24));
    Reg(PAGE_POS, MakeEdit  (hwnd, ID_POS_ID,      310, y,  90, 26, true));
    Reg(PAGE_POS, MakeStatic(hwnd, L"Qty:",        420, y,  40, 24));
    Reg(PAGE_POS, MakeEdit  (hwnd, ID_POS_QTY,     460, y,  90, 26, true));
    Reg(PAGE_POS, MakeButton(hwnd, ID_POS_ADD,     L"Add to Cart", 570, y, 130, 26));
    Reg(PAGE_POS, MakeButton(hwnd, ID_POS_CLEAR,   L"Clear Cart",  710, y, 130, 26));

    HWND cart = MakeLV(hwnd, ID_POS_CART, 220, 130, 860, 380);
    AddColumn(cart, 0, L"Product",    340);
    AddColumn(cart, 1, L"Qty",        110);
    AddColumn(cart, 2, L"Unit Price", 180);
    AddColumn(cart, 3, L"Line Total", 220);
    Reg(PAGE_POS, cart);

    HWND total = MakeStatic(hwnd, L"Total: Rs 0.00", 220, 530, 500, 40);
    SendMessageW(total, WM_SETFONT, (WPARAM)g_fontTitle, TRUE);
    SetWindowLongPtrW(total, GWLP_ID, ID_POS_TOTAL);
    Reg(PAGE_POS, total);

    Reg(PAGE_POS, MakeButton(hwnd, ID_POS_COMPLETE, L"Complete Sale", 900, 528, 180, 44));
}

static void CreateBillingPage(HWND hwnd) {
    Reg(PAGE_BILLING, MakeStatic(hwnd, L"Last Completed Bill:", 220, 90, 400, 26));
    Reg(PAGE_BILLING, MakeReadOnlyMultiline(hwnd, ID_BILL_TEXT, 220, 120, 860, 560, true));
}

static void CreateHistoryPage(HWND hwnd) {
    HWND lv = MakeLV(hwnd, ID_HIS_LIST, 220, 90, 860, 250);
    AddColumn(lv, 0, L"Bill #",  90);
    AddColumn(lv, 1, L"Date",   160);
    AddColumn(lv, 2, L"Items",  100);
    AddColumn(lv, 3, L"Total",  160);
    AddColumn(lv, 4, L"Profit", 160);
    Reg(PAGE_HISTORY, lv);

    Reg(PAGE_HISTORY, MakeStatic(hwnd, L"Select a sale to view its items:", 220, 360, 400, 26));
    HWND items = MakeLV(hwnd, ID_HIS_ITEMS, 220, 390, 860, 290);
    AddColumn(items, 0, L"Product",    340);
    AddColumn(items, 1, L"Qty",        110);
    AddColumn(items, 2, L"Unit Price", 180);
    AddColumn(items, 3, L"Line Total", 220);
    Reg(PAGE_HISTORY, items);

    Reg(PAGE_HISTORY, MakeButton(hwnd, ID_HIS_REFRESH, L"Refresh", 990, 55, 90, 26));
}

static void CreateReportsPage(HWND hwnd) {
    Reg(PAGE_REPORTS, MakeReadOnlyMultiline(hwnd, ID_REP_TEXT, 220, 90, 860, 560, true));
    Reg(PAGE_REPORTS, MakeButton(hwnd, ID_REP_REFRESH, L"Refresh", 990, 55, 90, 26));
}

// ============================================================
// Page switching
// ============================================================
static void ShowPage(int page) {
    for (int i = 0; i < PAGE_COUNT; ++i) {
        int cmd = (i == page) ? SW_SHOW : SW_HIDE;
        for (HWND h : g_pageControls[i]) ShowWindow(h, cmd);
    }
    g_app.currentPage = page;
    for (int i = 0; i < PAGE_COUNT; ++i)
        InvalidateRect(g_app.sidebarButtons[i], NULL, TRUE);
    InvalidateRect(g_app.hwnd, NULL, TRUE);

    switch (page) {
        case PAGE_PRODUCTS:  RefreshProducts();  break;
        case PAGE_INVENTORY: RefreshInventory(); break;
        case PAGE_POS:       RefreshCart();      break;
        case PAGE_HISTORY:   RefreshHistory();   break;
        case PAGE_REPORTS:   RefreshReports();   break;
        case PAGE_BILLING:   RefreshBill();      break;
        default: break;
    }
}

// ============================================================
// Refreshers
// ============================================================
static void RefreshProducts() {
    HWND lv = GetDlgItem(g_app.hwnd, ID_PRODUCTS_LIST);
    if (!lv) return;
    ClearLV(lv);
    for (const auto& p : g_store->allProducts())
        AddRow(lv, { I2W(p.id), W(p.name), W(categoryToString(p.category)),
                     Num(p.purchasePrice), Num(p.sellingPrice), I2W(p.quantity) },
               (LPARAM)p.id);
}

static void RefreshInventory() {
    HWND lv  = GetDlgItem(g_app.hwnd, ID_INV_LIST);
    HWND low = GetDlgItem(g_app.hwnd, ID_INV_LOW_LIST);
    if (!lv || !low) return;
    ClearLV(lv); ClearLV(low);
    for (const auto& p : g_store->allProducts()) {
        std::wstring st = (p.quantity == 0) ? L"OUT OF STOCK"
                        : (p.quantity <= 10) ? L"LOW" : L"OK";
        AddRow(lv, { I2W(p.id), W(p.name), W(categoryToString(p.category)),
                     I2W(p.quantity), st }, (LPARAM)p.id);
    }
    for (const auto& p : g_store->lowStock(10))
        AddRow(low, { I2W(p.id), W(p.name), W(categoryToString(p.category)),
                      I2W(p.quantity) }, (LPARAM)p.id);
}

static void RefreshCart() {
    HWND lv = GetDlgItem(g_app.hwnd, ID_POS_CART);
    if (!lv) return;
    ClearLV(lv);
    double total = 0.0;
    for (const auto& c : g_app.cart) {
        const Product* p = g_store->findProduct(c.first);
        if (!p) continue;
        double line = c.second * p->sellingPrice;
        total += line;
        AddRow(lv, { W(p->name), I2W(c.second), Num(p->sellingPrice), Num(line) },
               (LPARAM)p->id);
    }
    HWND tot = GetDlgItem(g_app.hwnd, ID_POS_TOTAL);
    if (tot) {
        std::wstring s = L"Total: " + Money(total);
        SetWindowTextW(tot, s.c_str());
    }
}

static void RefreshHistory() {
    HWND lv    = GetDlgItem(g_app.hwnd, ID_HIS_LIST);
    HWND items = GetDlgItem(g_app.hwnd, ID_HIS_ITEMS);
    if (!lv || !items) return;
    ClearLV(lv); ClearLV(items);
    for (const auto& s : g_store->sales())
        AddRow(lv, { I2W(s.saleId), W(s.date), I2W((int)s.items.size()),
                     Num(s.total), Num(s.profit) }, (LPARAM)s.saleId);
}

static void RefreshReports() {
    HWND e = GetDlgItem(g_app.hwnd, ID_REP_TEXT);
    if (!e) return;
    std::wstringstream ss;
    ss << L"=========== SMARTSTORE REPORTS ===========\r\n\r\n";
    ss << L"Total Products:       " << g_store->totalProducts()   << L"\r\n";
    ss << L"Total Stock Units:    " << g_store->totalStockUnits() << L"\r\n";
    ss << L"Total Sales:          " << g_store->totalSaleCount()  << L"\r\n\r\n";
    ss << L"Total Revenue:        " << Money(g_store->totalRevenue()) << L"\r\n";
    ss << L"Today's Revenue:      " << Money(g_store->todayRevenue()) << L"\r\n";
    ss << L"Estimated Profit:     " << Money(g_store->totalProfit())  << L"\r\n";
    ss << L"Low-Stock Products:   " << g_store->lowStockCount(10)     << L"\r\n\r\n";

    ss << L"---- Best Selling Products ----\r\n";
    auto bs = g_store->bestSellers(5);
    if (bs.empty()) ss << L"(no sales yet)\r\n";
    else { int i = 1; for (const auto& p : bs)
        ss << i++ << L". " << W(p.first) << L"  -  " << p.second << L" units\r\n"; }

    ss << L"\r\n---- Low-Stock Products ----\r\n";
    auto ls = g_store->lowStock(10);
    if (ls.empty()) ss << L"(none)\r\n";
    else for (const auto& p : ls)
        ss << L"- " << W(p.name) << L"  (id " << p.id << L", qty " << p.quantity << L")\r\n";

    SetWindowTextW(e, ss.str().c_str());
}

static void RefreshBill() {
    HWND e = GetDlgItem(g_app.hwnd, ID_BILL_TEXT);
    if (!e) return;
    if (!g_app.hasBill) {
        SetWindowTextW(e, L"No bill to display yet. Complete a sale first.");
        return;
    }
    std::wstringstream ss;
    ss << L"========== SMARTSTORE BILL ==========\r\n";
    ss << L"Bill #  : " << g_app.lastBill.saleId  << L"\r\n";
    ss << L"Date    : " << W(g_app.lastBill.date) << L"\r\n";
    ss << L"------------------------------------\r\n";
    for (const auto& it : g_app.lastBill.items) {
        ss << W(it.productName) << L"\r\n";
        ss << L"   Qty " << it.quantity << L" x " << Num(it.unitPrice)
           << L"  =  " << Num(it.lineTotal) << L"\r\n";
    }
    ss << L"------------------------------------\r\n";
    ss << L"TOTAL   : " << Money(g_app.lastBill.total) << L"\r\n";
    ss << L"====================================\r\n";
    ss << L"     Thank you for your purchase!\r\n";
    SetWindowTextW(e, ss.str().c_str());
}

// ============================================================
// WM_CREATE
// ============================================================
static void OnCreate(HWND hwnd) {
    g_app.hwnd = hwnd;
    g_app.currentPage = -1;
    g_app.hasBill = false;

    // Dark title bar (Windows 10 1903+ / Windows 11)
    BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark));

    CreateSidebar(hwnd);
    CreateProductsPage(hwnd);
    CreateInventoryPage(hwnd);
    CreatePosPage(hwnd);
    CreateBillingPage(hwnd);
    CreateHistoryPage(hwnd);
    CreateReportsPage(hwnd);
    ShowPage(PAGE_DASHBOARD);
}

// ============================================================
// WM_COMMAND
// ============================================================
static void OnCommand(HWND hwnd, int id, int code) {
    if (code != BN_CLICKED) return;

    if (id >= ID_SIDEBAR_BASE && id < ID_SIDEBAR_BASE + PAGE_COUNT) {
        ShowPage(id - ID_SIDEBAR_BASE);
        return;
    }

    if (id == ID_PROD_ADD || id == ID_PROD_UPDATE) {
        SafeCall([&]{
            int pid       = ParseInt   (GetText(GetDlgItem(hwnd, ID_PROD_ID)),       L"ID");
            std::string n = narrow(GetText(GetDlgItem(hwnd, ID_PROD_NAME)));
            Category  cat = stringToCategory(narrow(GetComboText(GetDlgItem(hwnd, ID_PROD_CAT))));
            double pu     = ParseDouble(GetText(GetDlgItem(hwnd, ID_PROD_PURCHASE)), L"Purchase");
            double se     = ParseDouble(GetText(GetDlgItem(hwnd, ID_PROD_SELLING)),  L"Selling");
            int qty       = ParseInt   (GetText(GetDlgItem(hwnd, ID_PROD_QTY)),      L"Qty");
            if (id == ID_PROD_ADD) g_store->addProduct(pid, n, cat, pu, se, qty);
            else                   g_store->updateProduct(pid, n, cat, pu, se, qty);
            RefreshProducts(); RefreshInventory();
            MessageBoxW(hwnd, L"Saved successfully.", L"Success", MB_ICONINFORMATION);
        });
        return;
    }
    if (id == ID_PROD_DELETE) {
        SafeCall([&]{
            int pid = ParseInt(GetText(GetDlgItem(hwnd, ID_PROD_ID)), L"ID");
            if (MessageBoxW(hwnd, L"Delete this product?", L"Confirm",
                            MB_YESNO | MB_ICONQUESTION) != IDYES) return;
            g_store->deleteProduct(pid);
            RefreshProducts(); RefreshInventory();
        });
        return;
    }
    if (id == ID_PROD_SEARCH_BTN) {
        HWND lv = GetDlgItem(hwnd, ID_PRODUCTS_LIST);
        ClearLV(lv);
        std::string q = narrow(GetText(GetDlgItem(hwnd, ID_PROD_SEARCH)));
        for (const auto& p : g_store->searchProducts(q))
            AddRow(lv, { I2W(p.id), W(p.name), W(categoryToString(p.category)),
                         Num(p.purchasePrice), Num(p.sellingPrice), I2W(p.quantity) },
                   (LPARAM)p.id);
        return;
    }
    if (id == ID_PROD_REFRESH) { RefreshProducts(); return; }

    if (id == ID_INV_RESTOCK_BTN) {
        SafeCall([&]{
            int pid = ParseInt(GetText(GetDlgItem(hwnd, ID_INV_RESTOCK_ID)),  L"ID");
            int qty = ParseInt(GetText(GetDlgItem(hwnd, ID_INV_RESTOCK_QTY)), L"Qty");
            g_store->restock(pid, qty);
            RefreshInventory(); RefreshProducts();
            MessageBoxW(hwnd, L"Restocked successfully.", L"Success", MB_ICONINFORMATION);
        });
        return;
    }
    if (id == ID_INV_REFRESH) { RefreshInventory(); return; }

    if (id == ID_POS_ADD) {
        SafeCall([&]{
            int pid = ParseInt(GetText(GetDlgItem(hwnd, ID_POS_ID)),  L"ID");
            int qty = ParseInt(GetText(GetDlgItem(hwnd, ID_POS_QTY)), L"Qty");
            if (qty <= 0) throw std::invalid_argument("Quantity must be positive.");
            const Product* p = g_store->findProduct(pid);
            if (!p) throw std::runtime_error("Product not found.");
            if (qty > p->quantity) throw std::runtime_error("Not enough stock.");
            bool merged = false;
            for (auto& c : g_app.cart) {
                if (c.first == pid) {
                    if (c.second + qty > p->quantity)
                        throw std::runtime_error("Not enough stock for total requested quantity.");
                    c.second += qty; merged = true; break;
                }
            }
            if (!merged) g_app.cart.push_back({pid, qty});
            SetWindowTextW(GetDlgItem(hwnd, ID_POS_ID),  L"");
            SetWindowTextW(GetDlgItem(hwnd, ID_POS_QTY), L"");
            RefreshCart();
        });
        return;
    }
    if (id == ID_POS_CLEAR) { g_app.cart.clear(); RefreshCart(); return; }
    if (id == ID_POS_COMPLETE) {
        SafeCall([&]{
            if (g_app.cart.empty()) throw std::runtime_error("Cart is empty.");
            std::vector<SaleItem> items;
            for (const auto& c : g_app.cart) {
                SaleItem it; it.productId = c.first; it.quantity = c.second;
                items.push_back(it);
            }
            Sale s = g_store->completeSale(items);
            g_app.cart.clear();
            g_app.lastBill = s;
            g_app.hasBill = true;
            RefreshCart(); RefreshProducts(); RefreshInventory();
            ShowPage(PAGE_BILLING);
        });
        return;
    }

    if (id == ID_HIS_REFRESH) { RefreshHistory(); return; }
    if (id == ID_REP_REFRESH) { RefreshReports(); return; }
}

// ============================================================
// WM_NOTIFY — alternating row colours + selection handling
// ============================================================
static LRESULT OnNotify(HWND hwnd, NMHDR* nh) {
    if (nh->code == NM_CUSTOMDRAW) {
        wchar_t cls[32];
        GetClassNameW(nh->hwndFrom, cls, 32);
        if (wcscmp(cls, WC_LISTVIEWW) == 0) {
            LPNMLVCUSTOMDRAW nm = (LPNMLVCUSTOMDRAW)nh;
            switch (nm->nmcd.dwDrawStage) {
                case CDDS_PREPAINT: return CDRF_NOTIFYITEMDRAW;
                case CDDS_ITEMPREPAINT:
                    nm->clrText   = C_TEXT;
                    nm->clrTextBk = (nm->nmcd.dwItemSpec % 2 == 0) ? C_SURFACE : C_SURFACE_ALT;
                    return CDRF_NEWFONT;
            }
            return CDRF_DODEFAULT;
        }
        return CDRF_DODEFAULT;
    }

    if (nh->code != LVN_ITEMCHANGED) return 0;
    NMLISTVIEW* nv = (NMLISTVIEW*)nh;
    if (!(nv->uNewState & LVIS_SELECTED) || (nv->uOldState & LVIS_SELECTED)) return 0;

    if (nv->hdr.idFrom == ID_PRODUCTS_LIST) {
        int pid = (int)SelectedLVData(nh->hwndFrom);
        const Product* p = g_store->findProduct(pid);
        if (!p) return 0;
        SetWindowTextW(GetDlgItem(hwnd, ID_PROD_ID),       std::to_wstring(p->id).c_str());
        SetWindowTextW(GetDlgItem(hwnd, ID_PROD_NAME),     widen(p->name).c_str());
        SetWindowTextW(GetDlgItem(hwnd, ID_PROD_PURCHASE), Num(p->purchasePrice).c_str());
        SetWindowTextW(GetDlgItem(hwnd, ID_PROD_SELLING),  Num(p->sellingPrice).c_str());
        SetWindowTextW(GetDlgItem(hwnd, ID_PROD_QTY),      std::to_wstring(p->quantity).c_str());
        SendMessageW(GetDlgItem(hwnd, ID_PROD_CAT), CB_SETCURSEL, (WPARAM)(int)p->category, 0);
    }
    else if (nv->hdr.idFrom == ID_HIS_LIST) {
        int sid = (int)SelectedLVData(nh->hwndFrom);
        HWND items = GetDlgItem(hwnd, ID_HIS_ITEMS);
        ClearLV(items);
        for (const auto& s : g_store->sales()) {
            if (s.saleId == sid) {
                for (const auto& it : s.items)
                    AddRow(items, { W(it.productName), I2W(it.quantity),
                                    Num(it.unitPrice), Num(it.lineTotal) });
                break;
            }
        }
    }
    return 0;
}

// ============================================================
// WM_DRAWITEM — coloured buttons with hover
// ============================================================
static void OnDrawItem(LPDRAWITEMSTRUCT dis) {
    if (dis->CtlType != ODT_BUTTON) return;
    int id = (int)dis->CtlID;
    bool isSidebar = (id >= ID_SIDEBAR_BASE && id < ID_SIDEBAR_BASE + PAGE_COUNT);
    bool isActive  = isSidebar && ((id - ID_SIDEBAR_BASE) == g_app.currentPage);
    bool pressed   = (dis->itemState & ODS_SELECTED) != 0;
    bool hover     = GetWindowLongPtrW(dis->hwndItem, GWLP_USERDATA) != 0;

    COLORREF bg, fg, accent = 0;

    if (isSidebar) {
        if (isActive)               { bg = C_SIDEBAR_ACTIVE; fg = C_ACCENT; accent = C_ACCENT; }
        else if (pressed || hover)  { bg = C_SIDEBAR_HOVER;  fg = C_TEXT; }
        else                        { bg = C_SIDEBAR;        fg = C_TEXT_DIM; }
    }
    else if (id == ID_PROD_DELETE) {
        bg = pressed ? C_BTN_DANGER_H : C_BTN_DANGER;
        fg = RGB(255, 140, 150);
        accent = pressed ? C_ERROR : RGB(180, 50, 65);
    }
    else if (id == ID_POS_COMPLETE) {
        bg = pressed ? C_BTN_SUCCESS_H : C_BTN_SUCCESS;
        fg = C_SUCCESS;
        accent = C_SUCCESS;
    }
    else if (id == ID_PROD_ADD || id == ID_INV_RESTOCK_BTN) {
        bg = pressed ? C_BTN_PRIMARY_H : C_BTN_PRIMARY;
        fg = C_ACCENT;
        accent = C_ACCENT;
    }
    else {
        bg = (pressed || hover) ? C_BTN_NEUTRAL_H : C_BTN_NEUTRAL;
        fg = (pressed || hover) ? C_TEXT : C_TEXT_DIM;
        if (pressed || hover) accent = C_CARD_BORDER;
    }

    HBRUSH br = CreateSolidBrush(bg);
    FillRect(dis->hDC, &dis->rcItem, br);
    DeleteObject(br);

    if (isActive) {
        RECT r = dis->rcItem; r.right = r.left + 4;
        HBRUSH a = CreateSolidBrush(C_ACCENT);
        FillRect(dis->hDC, &r, a);
        DeleteObject(a);
    }
    if (accent) {
        HPEN pen = CreatePen(PS_SOLID, 1, accent);
        HPEN oldP = (HPEN)SelectObject(dis->hDC, pen);
        HBRUSH oldB = (HBRUSH)SelectObject(dis->hDC, GetStockObject(NULL_BRUSH));
        Rectangle(dis->hDC, dis->rcItem.left, dis->rcItem.top,
                  dis->rcItem.right, dis->rcItem.bottom);
        SelectObject(dis->hDC, oldP);
        SelectObject(dis->hDC, oldB);
        DeleteObject(pen);
    }

    wchar_t text[256];
    GetWindowTextW(dis->hwndItem, text, 256);
    SetBkMode(dis->hDC, TRANSPARENT);
    SetTextColor(dis->hDC, fg);
    HFONT font = isSidebar ? g_fontHeading : g_fontBody;
    HFONT oldF = (HFONT)SelectObject(dis->hDC, font);
    RECT tr = dis->rcItem;
    if (isSidebar) {
        tr.left += 20;
        DrawTextW(dis->hDC, text, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    } else {
        DrawTextW(dis->hDC, text, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
    SelectObject(dis->hDC, oldF);
}

// ============================================================
// WM_PAINT — brand, page title + subtitle, dashboard cards
// ============================================================
static void DrawCard(HDC hdc, int x, int y, int w, int h,
                     const wchar_t* label, const wchar_t* value, COLORREF accent) {
    RECT r = {x, y, x+w, y+h};
    FillRect(hdc, &r, g_brushCard);

    RECT top = {x, y, x+w, y+3};
    HBRUSH ab = CreateSolidBrush(accent);
    FillRect(hdc, &top, ab);
    DeleteObject(ab);

    HPEN pen = CreatePen(PS_SOLID, 1, C_CARD_BORDER);
    HPEN oldP = (HPEN)SelectObject(hdc, pen);
    HBRUSH oldB = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, x, y, x+w, y+h);
    SelectObject(hdc, oldP);
    SelectObject(hdc, oldB);
    DeleteObject(pen);

    SetBkMode(hdc, TRANSPARENT);
    HFONT oldF = (HFONT)SelectObject(hdc, g_fontSmall);
    SetTextColor(hdc, C_TEXT_DIM);
    RECT rl = {x+18, y+20, x+w-18, y+44};
    DrawTextW(hdc, label, -1, &rl, DT_LEFT | DT_SINGLELINE);

    SelectObject(hdc, g_fontCardValue);
    SetTextColor(hdc, C_TEXT);
    RECT rv = {x+18, y+50, x+w-18, y+h-16};
    DrawTextW(hdc, value, -1, &rv, DT_LEFT | DT_SINGLELINE);
    SelectObject(hdc, oldF);
}

static void OnPaint(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);
    RECT rc; GetClientRect(hwnd, &rc);

    RECT sidebar = {0, 0, 200, rc.bottom};
    FillRect(hdc, &sidebar, g_brushSidebar);
    RECT content = {200, 0, rc.right, rc.bottom};
    FillRect(hdc, &content, g_brushBg);

    // Sidebar right-edge divider
    RECT div = {200-1, 0, 200, rc.bottom};
    HBRUSH db = CreateSolidBrush(C_CARD_BORDER);
    FillRect(hdc, &div, db);
    DeleteObject(db);

    SetBkMode(hdc, TRANSPARENT);

    // Brand
    HFONT oldF = (HFONT)SelectObject(hdc, g_fontTitle);
    SetTextColor(hdc, C_TEXT);
    RECT br = {20, 26, 190, 66};
    DrawTextW(hdc, L"SMARTSTORE", -1, &br, DT_LEFT | DT_SINGLELINE);

    SelectObject(hdc, g_fontSmall);
    SetTextColor(hdc, C_ACCENT);
    RECT br2 = {20, 66, 190, 88};
    DrawTextW(hdc, L"INVENTORY - SALES", -1, &br2, DT_LEFT | DT_SINGLELINE);

    // Sidebar footer
    SelectObject(hdc, g_fontSmall);
    SetTextColor(hdc, C_TEXT_FAINT);
    RECT fr = {20, rc.bottom - 42, 190, rc.bottom - 14};
    DrawTextW(hdc, L"CSC-113  |  v1.0", -1, &fr, DT_LEFT | DT_SINGLELINE);

    // Page title + subtitle
    const wchar_t* titles[PAGE_COUNT] = {
        L"Dashboard", L"Products", L"Inventory",
        L"New Sale (POS)", L"Billing", L"Sales History", L"Reports"
    };
    const wchar_t* subs[PAGE_COUNT] = {
        L"Store overview at a glance",
        L"Add, edit, search and delete products",
        L"Monitor stock levels and restock",
        L"Select products and complete a sale",
        L"Last completed bill",
        L"Browse previous transactions",
        L"Revenue, profit and best sellers"
    };

    if (g_app.currentPage >= 0 && g_app.currentPage < PAGE_COUNT) {
        SelectObject(hdc, g_fontTitle);
        SetTextColor(hdc, C_TEXT);
        RECT tr = {220, 14, 950, 52};
        DrawTextW(hdc, titles[g_app.currentPage], -1, &tr, DT_LEFT | DT_SINGLELINE);

        SelectObject(hdc, g_fontSmall);
        SetTextColor(hdc, C_TEXT_DIM);
        RECT sr = {220, 52, 950, 76};
        DrawTextW(hdc, subs[g_app.currentPage], -1, &sr, DT_LEFT | DT_SINGLELINE);
    }

    // Dashboard
    if (g_app.currentPage == PAGE_DASHBOARD) {
        int cardW = 195, cardH = 120, gap = 15;
        int x0 = 220, y0 = 90;

        DrawCard(hdc, x0,                 y0, cardW, cardH,
                 L"TOTAL PRODUCTS", std::to_wstring(g_store->totalProducts()).c_str(),
                 C_ACCENT);
        DrawCard(hdc, x0 + (cardW+gap),   y0, cardW, cardH,
                 L"STOCK UNITS",    std::to_wstring(g_store->totalStockUnits()).c_str(),
                 C_SUCCESS);
        DrawCard(hdc, x0 + 2*(cardW+gap), y0, cardW, cardH,
                 L"TODAY'S SALES",  Money(g_store->todayRevenue()).c_str(),
                 C_WARNING);
        DrawCard(hdc, x0 + 3*(cardW+gap), y0, cardW, cardH,
                 L"LOW STOCK",      std::to_wstring(g_store->lowStockCount(10)).c_str(),
                 C_ERROR);

        SelectObject(hdc, g_fontHeading);
        SetTextColor(hdc, C_TEXT);
        RECT qr = {220, 240, 900, 276};
        DrawTextW(hdc, L"Quick Info", -1, &qr, DT_LEFT | DT_SINGLELINE);

        SelectObject(hdc, g_fontBody);
        SetTextColor(hdc, C_TEXT_DIM);
        std::wstringstream ss;
        ss << L"Total Sales: " << g_store->totalSaleCount()
           << L"      Total Revenue: " << Money(g_store->totalRevenue())
           << L"      Estimated Profit: " << Money(g_store->totalProfit());
        RECT ir = {220, 280, 1080, 310};
        DrawTextW(hdc, ss.str().c_str(), -1, &ir, DT_LEFT | DT_SINGLELINE);
    }

    SelectObject(hdc, oldF);
    EndPaint(hwnd, &ps);
}

// ============================================================
// WM_CTLCOLOR
// ============================================================
static LRESULT OnCtlColor(UINT msg, WPARAM wParam, LPARAM lParam) {
    HDC hdc = (HDC)wParam;
    HWND ctl = (HWND)lParam;
    int id = GetDlgCtrlID(ctl);

    if (msg == WM_CTLCOLOREDIT) {
        SetTextColor(hdc, C_TEXT);
        SetBkColor(hdc, C_INPUT_BG);
        return (LRESULT)g_brushInput;
    }
    if (id == ID_POS_TOTAL) {
        SetTextColor(hdc, C_SUCCESS);
        SetBkColor(hdc, C_BG);
        return (LRESULT)g_brushBg;
    }
    SetTextColor(hdc, C_TEXT);
    SetBkColor(hdc, C_BG);
    return (LRESULT)g_brushBg;
}

// ============================================================
// Window class + procedure
// ============================================================
void RegisterUI() {
    WNDCLASSEXW wc = {0};
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = MainWndProc;
    wc.hInstance     = GetModuleHandleW(NULL);
    wc.hCursor       = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = NULL;
    wc.lpszClassName = L"SmartStoreWnd";
    wc.hIcon         = LoadIcon(NULL, IDI_APPLICATION);
    RegisterClassExW(&wc);
}

LRESULT CALLBACK MainWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:          OnCreate(hwnd); return 0;
        case WM_COMMAND:         OnCommand(hwnd, LOWORD(wParam), HIWORD(wParam)); return 0;
        case WM_NOTIFY:          return OnNotify(hwnd, (NMHDR*)lParam);
        case WM_DRAWITEM:        OnDrawItem((LPDRAWITEMSTRUCT)lParam); return TRUE;
        case WM_PAINT:           OnPaint(hwnd); return 0;
        case WM_CTLCOLOREDIT:    return OnCtlColor(WM_CTLCOLOREDIT,    wParam, lParam);
        case WM_CTLCOLORSTATIC:  return OnCtlColor(WM_CTLCOLORSTATIC,  wParam, lParam);
        case WM_CTLCOLORLISTBOX: return OnCtlColor(WM_CTLCOLORLISTBOX, wParam, lParam);
        case WM_ERASEBKGND:      return 1;
        case WM_DESTROY:         PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}