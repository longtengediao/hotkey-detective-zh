/**
 * \file HkdHook.cpp
 * \brief This is a DLL that keeps all hook procedures.
 * \author Krzysztof "Itachi" Bąk
 */

#include "HkdHook.h"

#include <shlwapi.h>

static constexpr auto HKD_EXE = L"hotkey detective.exe";
static constexpr auto HKD_HELPER_EXE = L"HkdHelper32.exe";

static HANDLE sharedDataMapping;
static HANDLE terminatingEvent;
static HkdHookData *sharedData;
static HINSTANCE dllHinst;
static bool injected;
static unsigned dllMessageId;

/*!
 * \brief The procedure of the terminating thread.
 *
 * @param lpParameter the unused input parameter of the thread
 * @return The thread's return code.
 */
static DWORD WINAPI terminatorThreadProc([[maybe_unused]] LPVOID lpParameter) {
  WaitForSingleObject(terminatingEvent, INFINITE);
  FreeLibraryAndExitThread(dllHinst, 0);
}

/*!
 * \brief Create the terminating thread.
 *
 * The terminating thread is responsible for freeing the injected library when
 * Hotkey Detective quits. This is done by creating a thread which waits
 * indifinitely until the global event is set.
 *
 * @return The thread's handle.
 */
static HANDLE createTerminatorThread() {
  terminatingEvent = CreateEvent(nullptr, true, false, TERMINATE_EVENT_NAME);

  if (terminatingEvent) {
    // The event should already have been created by Hotkey Detective
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
      const auto threadHandle =
          CreateThread(nullptr, 0, terminatorThreadProc, nullptr, 0, nullptr);

      return threadHandle;
    }

    // Event didn't exist and has been created here, this is unacceptable and
    // the handle must be closed
    CloseHandle(terminatingEvent);
    terminatingEvent = nullptr;
  }

  return nullptr;
}

/*!
 * \brief Check if the current process matches with the supplied name.
 *
 * @return True if process's name under which this DLL instance runs contains
 * the given string.
 */
static bool checkProcessIs(const wchar_t *processName) {
  wchar_t buffer[MAX_PATH];
  if (!GetModuleFileName(nullptr, buffer, MAX_PATH)) {
    return false;
  }
  return StrStrI(buffer, processName) != nullptr;
}

/*!
 * \brief Map the memory of the shared data.
 *
 * @return True if mapping of the shared data succeeded.
 */
static bool mapSharedData() {
  sharedDataMapping = OpenFileMappingW(FILE_MAP_ALL_ACCESS, false, MMF_NAME);
  if (!sharedDataMapping) {
    return false;
  }

  sharedData = static_cast<HkdHookData *>(MapViewOfFile(
      sharedDataMapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(HkdHookData)));
  if (!sharedData) {
    CloseHandle(sharedDataMapping);
    sharedDataMapping = nullptr;
    return false;
  }

  return true;
}

BOOL WINAPI DllMain(HINSTANCE hInst, DWORD reason, LPVOID reserved) {
  dllHinst = hInst;
  DisableThreadLibraryCalls(hInst);

  if (reason == DLL_PROCESS_ATTACH) {
    dllMessageId = RegisterWindowMessage(dllMessage);
    if (!dllMessageId) {
      return false;
    }

    // NOTE: explorer.exe must be injectable as well, because it is the
    // process that owns system-wide hotkeys like Win+Shift+S. Refusing to
    // inject it would make such hotkeys invisible to Hotkey Detective.
    if (checkProcessIs(HKD_EXE) || checkProcessIs(HKD_HELPER_EXE)) {
      return true;
    }

    if (!mapSharedData()) {
      return false;
    }

    HANDLE terminatorThread = createTerminatorThread();
    if (!terminatorThread) {
      UnmapViewOfFile(sharedData);
      sharedData = nullptr;
      if (sharedDataMapping) {
        CloseHandle(sharedDataMapping);
        sharedDataMapping = nullptr;
      }
      return false;
    }
    // The thread will keep a reference to this DLL alive until the event is
    // signaled; we don't need to keep the handle.
    CloseHandle(terminatorThread);

    InterlockedIncrement(&sharedData->injectCounter);
    injected = true;
  }

  if (reason == DLL_PROCESS_DETACH) {
    if (injected) {
      InterlockedDecrement(&sharedData->injectCounter);
    }

    if (sharedData) {
      UnmapViewOfFile(sharedData);
    }

    if (sharedDataMapping) {
      CloseHandle(sharedDataMapping);
    }

    if (terminatingEvent) {
      CloseHandle(terminatingEvent);
    }
  }

  return true;
}

/**
 * Query the hot key assigned to a window without risking a deadlock.
 *
 * @param hwnd the window to query
 * @return The low word of the WM_GETHOTKEY result, or 0 if none / timeout.
 */
static WORD getWindowHotKeyData(HWND hwnd) {
  LRESULT result = 0;
  if (!SendMessageTimeout(hwnd,
                          WM_GETHOTKEY,
                          0,
                          0,
                          SMTO_ABORTIFHUNG | SMTO_BLOCK,
                          100,
                          reinterpret_cast<PDWORD_PTR>(&result))) {
    return 0;
  }
  return static_cast<WORD>(result);
}

/**
 * Handle normal messages intercepted by `WH_GETMESSAGE` and `WH_CALLWNDPROC`
 * hooks.
 *
 * @param messageType the type of the message
 * @param wParam      the WPARAM of the message
 * @param lParam      the LPARAM of the message
 * @param hwnd        the handle of the window which received the message
 */
static void handleNormalMessage(WORD messageType, WPARAM wParam, LPARAM lParam,
                                HWND hwnd) {
  if (!sharedData) {
    return;
  }

  if (messageType == WM_HOTKEY) {
    PostMessage(reinterpret_cast<HWND>(static_cast<ULONG_PTR>(
                    sharedData->hkdWindowHandle)),
                dllMessageId,
                reinterpret_cast<WPARAM>(hwnd),
                lParam);
  } else if (messageType == WM_ACTIVATE && wParam == WA_ACTIVE) {
    if (const WORD hotkeyData = getWindowHotKeyData(hwnd)) {
      PostMessage(reinterpret_cast<HWND>(static_cast<ULONG_PTR>(
                      sharedData->hkdWindowHandle)),
                  dllMessageId,
                  reinterpret_cast<WPARAM>(hwnd),
                  MAKELPARAM(hotkeyData, 0));
    }
  }
}

/**
 * This is a hook procedure for monitoring messages posted to message queue.
 *
 * This hook is called for each message posted to the message queue of the
 * injected process. This allows Hotkey Detective to detect programs waiting for
 * `WM_HOTKEY` messages.
 *
 * @see https://docs.microsoft.com/en-us/previous-versions/windows/desktop/legacy/ms644981(v=vs.85)
 *
 * @param code   specifies whether the hook procedure must process the message
 * @param wParam specifies whether the message has been removed from the queue
 * @param lParam a pointer to an MSG structure that contains details about the
 *               message
 * @return The result of invoking CallNextHookEx with the same parameters.
 */
static LRESULT CALLBACK hookGetMessage(int code, WPARAM wParam, LPARAM lParam) {
  if (code >= 0 && !checkProcessIs(HKD_EXE)) {
    const MSG *msg = reinterpret_cast<MSG *>(lParam);
    const WORD messageType = LOWORD(msg->message);

    handleNormalMessage(messageType, msg->wParam, msg->lParam, msg->hwnd);
  }

  return CallNextHookEx(nullptr, code, wParam, lParam);
}

/**
 * This is a hook procedure for monitoring messages right before they are posted
 * to the message queue.
 *
 * @see https://docs.microsoft.com/en-us/previous-versions/windows/desktop/legacy/ms644975(v=vs.85)
 *
 * @param code   specifies whether the hook procedure must process the message
 * @param wParam specifies whether the message was sent by the current thread
 * @param lParam a pointer to a Win32::CWPSTRUCT structure that contains details
 *               about the message
 * @return The result of invoking CallNextHookEx with the same parameters.
 */
static LRESULT CALLBACK hookWndProc(int code, WPARAM wParam, LPARAM lParam) {
  if (code >= 0 && !checkProcessIs(HKD_EXE)) {
    const CWPSTRUCT *cwp = reinterpret_cast<CWPSTRUCT *>(lParam);
    const WORD messageType = LOWORD(cwp->message);

    handleNormalMessage(messageType, cwp->wParam, cwp->lParam, cwp->hwnd);
  }

  return CallNextHookEx(nullptr, code, wParam, lParam);
}

/**
 * The system calls this function after an input event occurs in a dialog box,
 * message box, menu, or scroll bar, but before the message generated by the
 * input event is processed.
 *
 * @param code   the type of input event that generated the message
 * @param wParam this parameter is not used
 * @param lParam a pointer to an MSG message structure
 * @return If nCode is less than zero, the hook procedure must return the value
 *         returned by CallNextHookEx.

 *         If nCode is greater than or equal to zero, and the hook procedure did
 *         not process the message, it is highly recommended that you call
 *         CallNextHookEx and return the value it returns; otherwise, other
 *         applications that have installed WH_SYSMSGFILTER hooks will not
 *         receive hook notifications and may behave incorrectly as a result.

 *         If the hook procedure processed the message, it may return a nonzero
 *         value to prevent the system from passing the message to the target
 *         window procedure.
 */
LRESULT CALLBACK SysMsgProc(int code, WPARAM wParam, LPARAM lParam) {
  if (code >= 0 && !checkProcessIs(HKD_EXE) && sharedData) {
    const MSG *msg = reinterpret_cast<MSG *>(lParam);

    if ((msg->wParam & 0xFFF0) == SC_HOTKEY) {
      if (const WORD hotkeyData = getWindowHotKeyData(msg->hwnd)) {
        PostMessage(
            reinterpret_cast<HWND>(
                static_cast<ULONG_PTR>(sharedData->hkdWindowHandle)),
            dllMessageId,
            reinterpret_cast<WPARAM>(msg->hwnd),
            MAKELPARAM(hotkeyData, 0));
      }
    }
  }

  return CallNextHookEx(nullptr, code, wParam, lParam);
}

HHOOK setupHook(int hookType) {
  HOOKPROC hookProc;

  if (hookType == WH_GETMESSAGE) {
    hookProc = hookGetMessage;
  } else if (hookType == WH_CALLWNDPROC) {
    hookProc = hookWndProc;
  } else if (hookType == WH_SYSMSGFILTER) {
    hookProc = SysMsgProc;
  } else {
    return nullptr;
  }

  return SetWindowsHookEx(hookType, hookProc, dllHinst, 0);
}
