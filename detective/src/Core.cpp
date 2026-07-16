/**
 * \file    Core.cpp
 * \brief   An implementation of the Core module.
 * \author  Itachi
 * \date    2021-01-06
 */

#include "Core.h"

#include <shlwapi.h>

#include <exception>

#include "HkdHook.h"

namespace {

constexpr wchar_t INSTANCE_MUTEX_NAME[] = L"Local\\HkdInstanceMutex";

}  // namespace

Core::Core()
    : mappedFileHandle(nullptr),
      instanceMutex(nullptr),
      sharedData(nullptr),
      getMessageHookHandle(nullptr),
      wndProcHookHandle(nullptr),
      sysMsgFilterHandle(nullptr),
      terminatingEventHandle(nullptr),
      helperProcess(nullptr),
      dllMessageId(0) {
  dllMessageId = RegisterWindowMessage(dllMessage);
  if (!dllMessageId) {
    throw std::exception("Couldn't register the DLL message");
  }

  instanceMutex = CreateMutex(nullptr, false, INSTANCE_MUTEX_NAME);
  if (!instanceMutex) {
    throw std::exception("Couldn't create instance mutex.");
  }
  if (GetLastError() == ERROR_ALREADY_EXISTS) {
    CloseHandle(instanceMutex);
    instanceMutex = nullptr;
    throw std::exception("Another instance of Hotkey Detective is already running.");
  }

  mappedFileHandle = CreateFileMapping(
      INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof(HkdHookData), MMF_NAME);
  if (!mappedFileHandle) {
    CloseHandle(instanceMutex);
    instanceMutex = nullptr;
    throw std::exception("Couldn't create a memory mapped file.");
  }

  sharedData = static_cast<HkdHookData *>(MapViewOfFile(
      mappedFileHandle, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(HkdHookData)));
  if (!sharedData) {
    CloseHandle(mappedFileHandle);
    mappedFileHandle = nullptr;
    CloseHandle(instanceMutex);
    instanceMutex = nullptr;
    throw std::exception("Couldn't create a view of the mapped file.");
  }

  // Always zero the shared memory so that injectCounter and the window handle
  // start from a known state.
  ZeroMemory(sharedData, sizeof(HkdHookData));

  terminatingEventHandle = CreateEvent(nullptr, true, false, TERMINATE_EVENT_NAME);
  if (!terminatingEventHandle) {
    UnmapViewOfFile(sharedData);
    sharedData = nullptr;
    CloseHandle(mappedFileHandle);
    mappedFileHandle = nullptr;
    CloseHandle(instanceMutex);
    instanceMutex = nullptr;
    throw std::exception("Couldn't create the terminating event.");
  }
}

Core::~Core() {
  removeHooks();
  stopHelperProcess();

  if (sharedData) {
    UnmapViewOfFile(sharedData);
  }
  if (mappedFileHandle) {
    CloseHandle(mappedFileHandle);
  }
  if (terminatingEventHandle) {
    CloseHandle(terminatingEventHandle);
  }
  if (instanceMutex) {
    CloseHandle(instanceMutex);
  }
}

void Core::removeHooks() {
  if (getMessageHookHandle) {
    UnhookWindowsHookEx(getMessageHookHandle);
    getMessageHookHandle = nullptr;
  }
  if (wndProcHookHandle) {
    UnhookWindowsHookEx(wndProcHookHandle);
    wndProcHookHandle = nullptr;
  }
  if (sysMsgFilterHandle) {
    UnhookWindowsHookEx(sysMsgFilterHandle);
    sysMsgFilterHandle = nullptr;
  }
}

void Core::setHooks() {
  getMessageHookHandle = setupHook(WH_GETMESSAGE);
  if (!getMessageHookHandle) {
    throw std::exception("Couldn't hook WM_GETMESSAGE.");
  }

  wndProcHookHandle = setupHook(WH_CALLWNDPROC);
  if (!wndProcHookHandle) {
    removeHooks();
    throw std::exception("Couldn't hook WH_CALLWNDPROC.");
  }

  sysMsgFilterHandle = setupHook(WH_SYSMSGFILTER);
  if (!sysMsgFilterHandle) {
    removeHooks();
    throw std::exception("Couldn't hook WH_SYSMSGFILTER.");
  }

  if (!startHelperProcess()) {
    // 32-bit helper is optional: log/ignore but keep 64-bit hooks running.
    OutputDebugStringW(L"Hotkey Detective: failed to start x86 helper.\n");
  }

  // Global hooks are injected lazily: the system loads the hook DLL into a
  // process only when one of its threads processes a message (WH_GETMESSAGE
  // hooks execute in the receiving process, so SendMessage would inject into
  // *our* process instead of the target). Idle background apps (e.g.
  // DingTalk sitting in the tray) would otherwise stay unhooked for a very
  // long time. Post a harmless message to every top-level window's queue so
  // that each GUI process loads the DLL as soon as it pumps the message.
  PostMessage(HWND_BROADCAST, WM_NULL, 0, 0);
}

std::wstring Core::getProcessPath(const DWORD processId) {
  HANDLE process = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, processId);
  if (!process) {
    process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId);
  }
  if (!process) {
    return {};
  }

  wchar_t buffer[MAX_PATH] = {};
  DWORD written = MAX_PATH;

  if (!QueryFullProcessImageName(process, 0, buffer, &written)) {
    CloseHandle(process);
    return {};
  }

  CloseHandle(process);
  return {buffer};
}

std::wstring Core::getModuleDirectory() {
  wchar_t path[MAX_PATH] = {};
  if (!GetModuleFileName(nullptr, path, MAX_PATH)) {
    return {};
  }
  if (PathRemoveFileSpec(path)) {
    return {path};
  }
  return {};
}

bool Core::startHelperProcess() {
#if defined(_WIN64)
  const std::wstring dir = getModuleDirectory();
  if (dir.empty()) {
    return false;
  }

  const std::wstring helperPath = dir + L"\\x86\\HkdHelper32.exe";

  STARTUPINFO startupInfo = {};
  startupInfo.cb = sizeof(startupInfo);
  PROCESS_INFORMATION processInfo = {};

  if (!CreateProcessW(helperPath.c_str(),
                      nullptr,
                      nullptr,
                      nullptr,
                      false,
                      0,
                      nullptr,
                      nullptr,
                      &startupInfo,
                      &processInfo)) {
    return false;
  }

  CloseHandle(processInfo.hThread);
  helperProcess = processInfo.hProcess;
  return true;
#else
  // On 32-bit Windows there is no need for a helper.
  return true;
#endif
}

void Core::stopHelperProcess() {
  if (!helperProcess) {
    return;
  }

  WaitForSingleObject(helperProcess, 5000);
  CloseHandle(helperProcess);
  helperProcess = nullptr;
}
