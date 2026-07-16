/**
 * \\file    MainWindow.cpp
 * \\brief   Implementation of the main window.
 * \\author  Itachi
 * \\date    2021-01-03
 */
#include "MainWindow.h"

#include <commctrl.h>

#include <exception>
#include <string>

#include "CloseDialog.hpp"
#include "KeySequence.h"
#include "WindowsUtils.h"
#include "resource.h"

static constexpr wchar_t CLASS_NAME[] = APP_TITLE;
static constexpr UINT IDM_LANGUAGE_ENGLISH = 0x100;
static constexpr UINT IDM_LANGUAGE_CHINESE = 0x101;

static void appendLanguageMenuItems(HWND hwnd) {
  HMENU hSysMenu = GetSystemMenu(hwnd, false);
  if (!hSysMenu) {
    return;
  }

  AppendMenuW(hSysMenu, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(hSysMenu,
              MF_STRING,
              IDM_LANGUAGE_ENGLISH,
              WindowsUtils::loadString(IDS_LANGUAGE_ENGLISH).c_str());
  AppendMenuW(hSysMenu,
              MF_STRING,
              IDM_LANGUAGE_CHINESE,
              WindowsUtils::loadString(IDS_LANGUAGE_CHINESE).c_str());
}

static void updateLanguageMenuItems(HWND hwnd) {
  HMENU hSysMenu = GetSystemMenu(hwnd, false);
  if (!hSysMenu) {
    return;
  }

  ModifyMenuW(hSysMenu,
              IDM_LANGUAGE_ENGLISH,
              MF_BYCOMMAND | MF_STRING,
              IDM_LANGUAGE_ENGLISH,
              WindowsUtils::loadString(IDS_LANGUAGE_ENGLISH).c_str());
  ModifyMenuW(hSysMenu,
              IDM_LANGUAGE_CHINESE,
              MF_BYCOMMAND | MF_STRING,
              IDM_LANGUAGE_CHINESE,
              WindowsUtils::loadString(IDS_LANGUAGE_CHINESE).c_str());

  const LANGID currentLang = GetThreadUILanguage();
  CheckMenuItem(hSysMenu,
                IDM_LANGUAGE_ENGLISH,
                MF_BYCOMMAND | (PRIMARYLANGID(currentLang) == LANG_ENGLISH
                                    ? MF_CHECKED
                                    : MF_UNCHECKED));
  CheckMenuItem(hSysMenu,
                IDM_LANGUAGE_CHINESE,
                MF_BYCOMMAND | (PRIMARYLANGID(currentLang) == LANG_CHINESE
                                    ? MF_CHECKED
                                    : MF_UNCHECKED));
}

/*!
 * \brief Refreshes the texts and check marks of the menu bar's Language menu.
 *
 * @param hwnd the main window's handle
 */
static void updateLanguageMenuBar(HWND hwnd) {
  HMENU hMenuBar = GetMenu(hwnd);
  if (!hMenuBar) {
    return;
  }
  HMENU hLangMenu = GetSubMenu(hMenuBar, 0);
  if (!hLangMenu) {
    return;
  }

  ModifyMenuW(hLangMenu,
              IDM_LANGUAGE_ENGLISH,
              MF_BYCOMMAND | MF_STRING,
              IDM_LANGUAGE_ENGLISH,
              WindowsUtils::loadString(IDS_LANGUAGE_ENGLISH).c_str());
  ModifyMenuW(hLangMenu,
              IDM_LANGUAGE_CHINESE,
              MF_BYCOMMAND | MF_STRING,
              IDM_LANGUAGE_CHINESE,
              WindowsUtils::loadString(IDS_LANGUAGE_CHINESE).c_str());
  ModifyMenuW(hMenuBar,
              0,
              MF_BYPOSITION | MF_STRING | MF_POPUP,
              reinterpret_cast<UINT_PTR>(hLangMenu),
              WindowsUtils::loadString(IDS_MENU_LANGUAGE).c_str());

  const LANGID currentLang = GetThreadUILanguage();
  CheckMenuItem(hLangMenu,
                IDM_LANGUAGE_ENGLISH,
                MF_BYCOMMAND | (PRIMARYLANGID(currentLang) == LANG_ENGLISH
                                    ? MF_CHECKED
                                    : MF_UNCHECKED));
  CheckMenuItem(hLangMenu,
                IDM_LANGUAGE_CHINESE,
                MF_BYCOMMAND | (PRIMARYLANGID(currentLang) == LANG_CHINESE
                                    ? MF_CHECKED
                                    : MF_UNCHECKED));
  DrawMenuBar(hwnd);
}

MainWindow::MainWindow(const HINSTANCE hInstance)
    : windowInstance(hInstance),
      windowHandle(nullptr),
      mainIcon(nullptr),
      hotkeyTable(),
      core(),
      sequencer() {
  INITCOMMONCONTROLSEX icex = {};
  icex.dwICC = ICC_LISTVIEW_CLASSES;
  InitCommonControlsEx(&icex);

  WNDCLASSW wc = {};
  wc.lpfnWndProc = windowProcDispatcher;
  wc.hInstance = hInstance;
  wc.lpszClassName = CLASS_NAME;
  wc.hbrBackground = reinterpret_cast<HBRUSH>((COLOR_WINDOW + 1));
  if (!RegisterClass(&wc)) {
    throw std::exception("Couldn't register the main window class.");
  }

  windowHandle = CreateWindow(CLASS_NAME,
                              WindowsUtils::loadString(IDS_APP_TITLE).c_str(),
                              WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU |
                                  WS_THICKFRAME | WS_MINIMIZEBOX,
                              CW_USEDEFAULT,
                              CW_USEDEFAULT,
                              600,
                              300,
                              nullptr,
                              nullptr,
                              windowInstance,
                              this);

  if (!windowHandle) {
    UnregisterClass(CLASS_NAME, windowInstance);
    throw std::exception("Couldn't create the main window.");
  }

  appendLanguageMenuItems(windowHandle);

  // A proper menu bar with a visible Language menu, so the feature is easy
  // to discover. The system-menu items above are kept for convenience.
  HMENU hMenuBar = CreateMenu();
  HMENU hLangMenu = CreatePopupMenu();
  AppendMenuW(hLangMenu,
              MF_STRING,
              IDM_LANGUAGE_ENGLISH,
              WindowsUtils::loadString(IDS_LANGUAGE_ENGLISH).c_str());
  AppendMenuW(hLangMenu,
              MF_STRING,
              IDM_LANGUAGE_CHINESE,
              WindowsUtils::loadString(IDS_LANGUAGE_CHINESE).c_str());
  AppendMenuW(hMenuBar,
              MF_STRING | MF_POPUP,
              reinterpret_cast<UINT_PTR>(hLangMenu),
              WindowsUtils::loadString(IDS_MENU_LANGUAGE).c_str());
  SetMenu(windowHandle, hMenuBar);
  updateLanguageMenuBar(windowHandle);

  if ((mainIcon = LoadIconW(hInstance, MAKEINTRESOURCE(IDI_MAIN))) != nullptr) {
    SendMessage(
        windowHandle, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(mainIcon));
  }

  core.setMainWindowHandle(windowHandle);
  core.setHooks();

  // Keep the MainWindow's instance in the window's extra data, so it can be
  // later received in the window procedure.
  SetWindowLongPtr(
      windowHandle, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));

  // The hook DLL runs inside processes with a lower integrity level (e.g.
  // explorer.exe, QQ Music), while this window usually runs elevated. UIPI
  // silently drops posted messages from lower-IL processes unless the
  // message is explicitly allowed, so without this call no hotkeys from
  // other applications would ever show up in the table.
  ChangeWindowMessageFilterEx(
      windowHandle, core.getDllMessageId(), MSGFLT_ALLOW, nullptr);
}

void MainWindow::applyLanguage() {
  SetWindowTextW(windowHandle, WindowsUtils::loadString(IDS_APP_TITLE).c_str());
  hotkeyTable.updateColumnTitles();
  updateLanguageMenuItems(windowHandle);
  updateLanguageMenuBar(windowHandle);
  hotkeyTable.refreshUnassignedText(WindowsUtils::loadString(IDS_UNASSIGNED));
}

void MainWindow::switchLanguage(LANGID langId) {
  WindowsUtils::saveLanguagePreference(langId);
  SetThreadUILanguage(langId);
  applyLanguage();
}

bool MainWindow::processWmKeyDownUp(const UINT message, const LPARAM lParam) {
  const bool isRepeat = (lParam & (1 << 30)) != 0;
  Key k = Key::fromWindowMessage(lParam);
  sequencer.addKeyStroke(k);

  if (message == WM_KEYDOWN || message == WM_SYSKEYDOWN) {
    if (sequencer.isCombination() && !isRepeat) {
      // If we get this far, that means nothing blocked the key combination, so
      // it can be added to the table as "Unassigned".
      std::wstring unassigned = WindowsUtils::loadString(IDS_UNASSIGNED);
      if (unassigned.empty()) {
        unassigned = L"[Unassigned]";
      }
      hotkeyTable.addEntry(sequencer.getCombinationString(), std::move(unassigned), true);
      return true;
    }
  }

  return false;
}

LRESULT MainWindow::windowProc(const HWND hwnd, const UINT uMsg,
                               const WPARAM wParam, const LPARAM lParam) {
  if (uMsg == core.getDllMessageId()) {
    DWORD proc_id;
    GetWindowThreadProcessId(reinterpret_cast<HWND>(wParam), &proc_id);

    hotkeyTable.addEntry(
        KeySequence::decode(lParam).getCombinationString(),
        Core::getProcessPath(proc_id), false);

    return 0;
  }

  switch (uMsg) {
    case WM_KILLFOCUS:
      sequencer.clear();
      break;
    case WM_CREATE:
      hotkeyTable.addToWindow(hwnd, windowInstance);
      return 0;
    case WM_SIZE:
      hotkeyTable.resizeToParent(hwnd);
      return 0;
    case WM_NOTIFY:
      hotkeyTable.handleWmNotify(lParam);
      return 0;
    case WM_COMMAND:
      if (LOWORD(wParam) == IDM_LANGUAGE_ENGLISH) {
        switchLanguage(MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US));
        return 0;
      }
      if (LOWORD(wParam) == IDM_LANGUAGE_CHINESE) {
        switchLanguage(MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_SIMPLIFIED));
        return 0;
      }
      break;
    case WM_SYSCOMMAND:
      if (wParam == IDM_LANGUAGE_ENGLISH) {
        switchLanguage(MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US));
        return 0;
      }
      if (wParam == IDM_LANGUAGE_CHINESE) {
        switchLanguage(MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_SIMPLIFIED));
        return 0;
      }
      break;
    case WM_PAINT: {
      PAINTSTRUCT ps;
      HDC hdc = BeginPaint(hwnd, &ps);

      // All painting occurs here, between BeginPaint and EndPaint.
      FillRect(hdc, &ps.rcPaint, reinterpret_cast<HBRUSH>((COLOR_WINDOW + 1)));
      EndPaint(hwnd, &ps);
      return 0;
    }
    case WM_CLOSE: {
      CloseDialog::ProcData procData{&core, 0};
      core.removeHooks();
      core.setTerminatingEvent();

      DialogBoxParam(windowInstance,
                     MAKEINTRESOURCE(IDD_ON_CLOSE),
                     hwnd,
                     CloseDialog::dialogProc,
                     LPARAM(&procData));

      DestroyWindow(hwnd);
      return 0;
    }
    case WM_DESTROY:
      PostQuitMessage(0);
      return 0;
    default:
      break;
  }

  return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

LRESULT MainWindow::windowProcDispatcher(const HWND hwnd, const UINT uMsg,
                                         const WPARAM wParam,
                                         const LPARAM lParam) {
  MainWindow *mainWindow;

  // WM_NCCREATE is sent to the window before WM_CREATE, making it the ideal
  // place to store the pointer to the class instance in the window extra data.
  if (uMsg == WM_NCCREATE) {
    const auto cs = reinterpret_cast<LPCREATESTRUCT>(lParam);
    mainWindow = reinterpret_cast<MainWindow *>(cs->lpCreateParams);
    mainWindow->windowHandle = hwnd;

    SetWindowLongPtr(
        hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(mainWindow));
  } else {
    mainWindow =
        reinterpret_cast<MainWindow *>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
  }

  if (mainWindow) {
    return mainWindow->windowProc(hwnd, uMsg, wParam, lParam);
  }

  return DefWindowProc(hwnd, uMsg, wParam, lParam);
}

MainWindow::~MainWindow() {
  if (mainIcon != nullptr) {
    DestroyIcon(mainIcon);
  }
  if (windowHandle) {
    DestroyWindow(windowHandle);
  }
  UnregisterClass(CLASS_NAME, windowInstance);
}
