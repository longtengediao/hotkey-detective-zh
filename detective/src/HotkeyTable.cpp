/**
 * \file    HotkeyTable.cpp
 * \brief   Implementation of the main table.
 * \author  Itachi
 * \date    2020-12-01
 */

#include "HotkeyTable.h"

#include <commctrl.h>

#include <exception>
#include <utility>

#include "KeySequence.h"
#include "WindowsUtils.h"
#include "resource.h"

const int COLUMN_WIDTHS[] = {150, 400};

void HotkeyTable::addEntry(std::wstring keySequence,
                           std::wstring processPath,
                           bool unassigned) {
  TableEntry entry(std::move(keySequence), std::move(processPath), unassigned);

  LVITEM lvi = {};
  lvi.pszText = LPWSTR(entry.hotkey.c_str());
  lvi.mask = LVIF_TEXT | LVIF_STATE;
  lvi.stateMask = 0;
  lvi.iSubItem = 0;
  lvi.state = 0;
  lvi.iItem = static_cast<int>(entries.size());

  ListView_InsertItem(tableHwnd, &lvi);

  entries.push_back(std::move(entry));
}

void HotkeyTable::handleWmNotify(LPARAM lParam) {
  NMLVDISPINFOW* displayInfo;

  switch (((LPNMHDR)lParam)->code) {
    case LVN_GETDISPINFOW:
      displayInfo = (NMLVDISPINFOW*)lParam;

      switch (displayInfo->item.iSubItem) {
        case 0:
          displayInfo->item.pszText =
              LPWSTR(entries[displayInfo->item.iItem].hotkey.c_str());
          break;
        case 1:
          displayInfo->item.pszText =
              LPWSTR(entries[displayInfo->item.iItem].processPath.c_str());
          break;
        default:
          break;
      }
  }
}

void HotkeyTable::addToWindow(HWND parentWindow, HINSTANCE hInstance) {
  RECT rcClient;
  GetClientRect(parentWindow, &rcClient);

  tableHwnd = CreateWindowExW(0L,
                              WC_LISTVIEWW,
                              L"",
                              WS_VISIBLE | WS_CHILD | LVS_REPORT,
                              0,
                              0,
                              rcClient.right - rcClient.left,
                              rcClient.bottom - rcClient.top,
                              parentWindow,
                              (HMENU)IDC_MAIN_TABLE,
                              hInstance,
                              NULL);

  updateColumnTitles();

  ListView_SetExtendedListViewStyle(tableHwnd,
                                    LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
}

void HotkeyTable::updateColumnTitles() {
  static constexpr int columnResources[TABLE_COLUMNS] = {
      IDS_HOTKEY_COLUMN, IDS_PROCESS_PATH_COLUMN};

  // NOTE: do not probe column existence with ListView_GetColumn + LVCF_TEXT.
  // That call writes the column text back into pszText, and with
  // cchTextMax == 0 it truncates the buffer to an empty string, which would
  // then be applied by ListView_SetColumn, erasing the column titles.
  const int existingColumns =
      Header_GetItemCount(ListView_GetHeader(tableHwnd));

  for (int i = 0; i < TABLE_COLUMNS; i++) {
    std::wstring title = WindowsUtils::loadString(columnResources[i]);
    if (title.empty()) {
      title = (i == 0) ? L"Hotkey" : L"Process path";
    }

    LVCOLUMNW lvc = {};
    lvc.mask = LVCF_TEXT | LVCF_WIDTH;
    lvc.pszText = title.data();
    lvc.cx = COLUMN_WIDTHS[i];

    if (i < existingColumns) {
      ListView_SetColumn(tableHwnd, i, &lvc);
    } else {
      ListView_InsertColumn(tableHwnd, i, &lvc);
    }
  }
}

void HotkeyTable::refreshUnassignedText(std::wstring unassignedText) {
  if (unassignedText.empty()) {
    unassignedText = L"[Unassigned]";
  }

  for (auto& entry : entries) {
    if (entry.unassigned) {
      entry.processPath = unassignedText;
    }
  }

  if (tableHwnd && !entries.empty()) {
    ListView_RedrawItems(tableHwnd, 0, static_cast<int>(entries.size()) - 1);
  }
}

void HotkeyTable::resizeToParent(HWND parentWindow) {
  RECT rcClient;
  if (!GetClientRect(parentWindow, &rcClient)) {
    return;
  }

  SetWindowPos(tableHwnd,
               nullptr,
               0,
               0,
               rcClient.right - rcClient.left,
               rcClient.bottom - rcClient.top,
               SWP_NOZORDER | SWP_NOMOVE | SWP_NOACTIVATE);
}
