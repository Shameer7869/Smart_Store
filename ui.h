#pragma once
#include <windows.h>
#include <commctrl.h>

enum PageId {
    PAGE_DASHBOARD = 0,
    PAGE_PRODUCTS,
    PAGE_INVENTORY,
    PAGE_POS,
    PAGE_BILLING,
    PAGE_HISTORY,
    PAGE_REPORTS,
    PAGE_COUNT
};

#define ID_SIDEBAR_BASE     1000
#define ID_PRODUCTS_LIST    2000
#define ID_PROD_ID          2001
#define ID_PROD_NAME        2002
#define ID_PROD_CAT         2003
#define ID_PROD_PURCHASE    2004
#define ID_PROD_SELLING     2005
#define ID_PROD_QTY         2006
#define ID_PROD_ADD         2007
#define ID_PROD_UPDATE      2008
#define ID_PROD_DELETE      2009
#define ID_PROD_SEARCH      2010
#define ID_PROD_SEARCH_BTN  2011
#define ID_PROD_REFRESH     2012

#define ID_INV_LIST         3000
#define ID_INV_RESTOCK_ID   3001
#define ID_INV_RESTOCK_QTY  3002
#define ID_INV_RESTOCK_BTN  3003
#define ID_INV_LOW_LIST     3004
#define ID_INV_REFRESH      3005

#define ID_POS_ID           4000
#define ID_POS_QTY          4001
#define ID_POS_ADD          4002
#define ID_POS_CART         4003
#define ID_POS_TOTAL        4004
#define ID_POS_CLEAR        4005
#define ID_POS_COMPLETE     4006

#define ID_BILL_TEXT        4500

#define ID_HIS_LIST         5000
#define ID_HIS_ITEMS        5001
#define ID_HIS_REFRESH      5002

#define ID_REP_TEXT         6000
#define ID_REP_REFRESH      6001

void RegisterUI();
LRESULT CALLBACK MainWndProc(HWND, UINT, WPARAM, LPARAM);