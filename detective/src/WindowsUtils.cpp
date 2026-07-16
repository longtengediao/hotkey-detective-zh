#include "WindowsUtils.h"

#include <securitybaseapi.h>
#include <winreg.h>

#include <string>

BOOL WindowsUtils::isUserAdmin() {
  SID_IDENTIFIER_AUTHORITY authority = SECURITY_NT_AUTHORITY;
  PSID administratorsGroup;

  BOOL result = AllocateAndInitializeSid(&authority, 2,
                                           SECURITY_BUILTIN_DOMAIN_RID,
                                           DOMAIN_ALIAS_RID_ADMINS,
                                           0, 0, 0, 0, 0, 0,
                                           &administratorsGroup);

  if (result) {
    // If this call fails, that means an error, so we can as well assume
    // the user has no admin rights.
    if (!CheckTokenMembership(nullptr, administratorsGroup, &result)) {
      result = FALSE;
    }

    FreeSid(administratorsGroup);
  }

  return result;
}

LANGID WindowsUtils::loadLanguagePreference() {
  LANGID langId = MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US);
  HKEY hKey;
  if (RegOpenKeyExW(HKEY_CURRENT_USER,
                    L"Software\\HotkeyDetective",
                    0,
                    KEY_READ,
                    &hKey) == ERROR_SUCCESS) {
    DWORD value = 0;
    DWORD size = sizeof(value);
    if (RegQueryValueExW(hKey,
                         L"Language",
                         nullptr,
                         nullptr,
                         reinterpret_cast<LPBYTE>(&value),
                         &size) == ERROR_SUCCESS) {
      langId = static_cast<LANGID>(value);
    }
    RegCloseKey(hKey);
  }
  return langId;
}

void WindowsUtils::saveLanguagePreference(LANGID langId) {
  HKEY hKey;
  if (RegCreateKeyExW(HKEY_CURRENT_USER,
                      L"Software\\HotkeyDetective",
                      0,
                      nullptr,
                      0,
                      KEY_WRITE,
                      nullptr,
                      &hKey,
                      nullptr) == ERROR_SUCCESS) {
    DWORD value = langId;
    RegSetValueExW(hKey,
                   L"Language",
                   0,
                   REG_DWORD,
                   reinterpret_cast<const BYTE *>(&value),
                   sizeof(value));
    RegCloseKey(hKey);
  }
}

const wchar_t *WindowsUtils::resStr(int strResource) {
  HINSTANCE hInstance = GetModuleHandleW(nullptr);

  const wchar_t* strPtr = nullptr;
  LoadStringW(hInstance, strResource, (LPWSTR) &strPtr, 0);

  return strPtr;
}

std::wstring WindowsUtils::loadString(int strResource) {
  if (const wchar_t *strPtr = resStr(strResource)) {
    return {strPtr};
  }
  return {};
}