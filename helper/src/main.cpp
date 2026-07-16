/**
 * \file    main.cpp
 * \brief   32-bit helper process for Hotkey Detective.
 *
 * The helper is responsible for installing the global hooks into 32-bit
 * processes. It is spawned by the 64-bit main executable and communicates
 * through the same named shared memory and termination event.
 */

#include <windows.h>

#include <exception>

#include "HkdHook.h"

int WINAPI wWinMain(HINSTANCE hInstance,
                    HINSTANCE hPrevInstance,
                    PWSTR lpCmdLine,
                    int nShowCmd) {
  (void)hInstance;
  (void)hPrevInstance;
  (void)lpCmdLine;
  (void)nShowCmd;

  HHOOK getMessageHook = nullptr;
  HHOOK wndProcHook = nullptr;
  HHOOK sysMsgFilterHook = nullptr;

  try {
    getMessageHook = setupHook(WH_GETMESSAGE);
    if (!getMessageHook) {
      throw std::exception("Couldn't install WH_GETMESSAGE hook in helper.");
    }

    wndProcHook = setupHook(WH_CALLWNDPROC);
    if (!wndProcHook) {
      throw std::exception("Couldn't install WH_CALLWNDPROC hook in helper.");
    }

    sysMsgFilterHook = setupHook(WH_SYSMSGFILTER);
    if (!sysMsgFilterHook) {
      throw std::exception("Couldn't install WH_SYSMSGFILTER hook in helper.");
    }

    // Force lazy hook injection into already-running 32-bit GUI processes by
    // posting (not sending) a harmless broadcast message; see the detailed
    // comment in Core::setHooks().
    PostMessage(HWND_BROADCAST, WM_NULL, 0, 0);

    HANDLE terminateEvent =
        OpenEvent(SYNCHRONIZE, false, TERMINATE_EVENT_NAME);
    if (terminateEvent) {
      WaitForSingleObject(terminateEvent, INFINITE);
      CloseHandle(terminateEvent);
    }
  } catch (const std::exception &e) {
    OutputDebugStringA(e.what());
  }

  UnhookWindowsHookEx(sysMsgFilterHook);
  UnhookWindowsHookEx(wndProcHook);
  UnhookWindowsHookEx(getMessageHook);

  return 0;
}
