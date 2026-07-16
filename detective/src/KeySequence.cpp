#include "KeySequence.h"

#include <commctrl.h>

#include <cwchar>

bool Key::isModifier(unsigned int virtualKeyCode) {
  // MapVirtualKey() reports the Windows keys as VK_LWIN / VK_RWIN, so they
  // must be checked explicitly alongside the generic modifiers.
  return virtualKeyCode == VK_SHIFT || virtualKeyCode == VK_CONTROL ||
         virtualKeyCode == VK_MENU || virtualKeyCode == VK_LWIN ||
         virtualKeyCode == VK_RWIN;
}

namespace {

/*!
 * \brief Check if the virtual key is an extended key.
 *
 * Extended keys require the extended-key flag (bit 24) to be set in the
 * lParam passed to GetKeyNameText(), otherwise no name is returned.
 *
 * @param virtualKeyCode the virtual key code to check
 * @return "true" when the key is an extended key.
 */
bool isExtendedKey(const unsigned virtualKeyCode) {
  switch (virtualKeyCode) {
    case VK_RMENU:
    case VK_RCONTROL:
    case VK_LWIN:
    case VK_RWIN:
    case VK_APPS:
    case VK_SNAPSHOT:
    case VK_INSERT:
    case VK_DELETE:
    case VK_HOME:
    case VK_END:
    case VK_PRIOR:
    case VK_NEXT:
    case VK_LEFT:
    case VK_RIGHT:
    case VK_UP:
    case VK_DOWN:
    case VK_DIVIDE:
    case VK_NUMLOCK:
    case VK_VOLUME_MUTE:
    case VK_VOLUME_DOWN:
    case VK_VOLUME_UP:
    case VK_MEDIA_NEXT_TRACK:
    case VK_MEDIA_PREV_TRACK:
    case VK_MEDIA_STOP:
    case VK_MEDIA_PLAY_PAUSE:
    case VK_BROWSER_BACK:
    case VK_BROWSER_FORWARD:
    case VK_BROWSER_REFRESH:
    case VK_BROWSER_STOP:
    case VK_BROWSER_SEARCH:
    case VK_BROWSER_FAVORITES:
    case VK_BROWSER_HOME:
      return true;
    default:
      return false;
  }
}

}  // namespace

Key Key::fromWindowMessage(LPARAM lParam) {
  wchar_t buffer[nameMaxLen] = {};

  const uint32_t value = static_cast<uint32_t>(lParam);
  const uint8_t scanCode = (value >> 16) & 0xFF;
  const bool extendedKey = (value >> 24) & 1;
  const bool released = (value >> 31) & 1;

  // ORing with (1 << 25) to make GetKeyNameText don't care about whether this
  // is right or left modifier key.
  const long keyCode = static_cast<long>(scanCode << 16) |
                       (static_cast<long>(extendedKey) << 24) |
                       (1 << 25);
  GetKeyNameText(keyCode, buffer, nameMaxLen);

  // Extended scan codes (e.g. the Windows keys) must be mapped with
  // MAPVK_VSC_TO_VK_EX, otherwise the virtual key code comes back as 0.
  const unsigned virtualKey = MapVirtualKey(
      scanCode, extendedKey ? MAPVK_VSC_TO_VK_EX : MAPVK_VSC_TO_VK);

  return {buffer, virtualKey, !released};
}

Key Key::fromVirtualKeyCode(const unsigned virtualKeyCode) {
  wchar_t buffer[nameMaxLen] = {};

  const long scanCode = MapVirtualKey(virtualKeyCode, MAPVK_VK_TO_VSC);
  const long keyCode = (scanCode << 16) |
                       (isExtendedKey(virtualKeyCode) ? (1L << 24) : 0L) |
                       (1L << 25);
  GetKeyNameText(keyCode, buffer, nameMaxLen);

  // The Windows keys have no retrievable name on some systems; fall back to
  // a hardcoded one so the combination never shows an empty modifier.
  if (buffer[0] == L'\0' &&
      (virtualKeyCode == VK_LWIN || virtualKeyCode == VK_RWIN)) {
    wcscpy_s(buffer, nameMaxLen, L"Win");
  }

  return {buffer, virtualKeyCode, true};
}

void KeySequence::addKeyStroke(Key& key) {
  if (key.isModifier()) {
    if (key.isPressed()) {
      modifiers.insert(std::move(key));
    } else {
      modifiers.erase(key);
    }
  } else {
    if (key.isPressed()) {
      normalKey = std::move(key);
    }
    normalKeyPressed = key.isPressed();
  }
}

bool KeySequence::isCombination() const {
  return !modifiers.empty() && normalKeyPressed;
}

std::wstring KeySequence::getCombinationString() const {
  std::wstring output;

  for (const auto& key : modifiers) {
    output += key.getName() + L" + ";
  }
  output += normalKey.getName();

  return output;
}

KeySequence KeySequence::fromGlobalHotKey(LPARAM lParam) {
  KeySequence sequence;
  const WORD modifiers = LOWORD(lParam);
  const WORD vk = HIWORD(lParam);

  if (modifiers & MOD_ALT) {
    sequence.modifiers.insert(Key::fromVirtualKeyCode(VK_MENU));
  }

  if (modifiers & MOD_CONTROL) {
    sequence.modifiers.insert(Key::fromVirtualKeyCode(VK_CONTROL));
  }

  if (modifiers & MOD_SHIFT) {
    sequence.modifiers.insert(Key::fromVirtualKeyCode(VK_SHIFT));
  }

  if (modifiers & MOD_WIN) {
    sequence.modifiers.insert(Key::fromVirtualKeyCode(VK_LWIN));
  }

  sequence.normalKey = Key::fromVirtualKeyCode(vk);
  sequence.normalKeyPressed = true;
  return sequence;
}

KeySequence KeySequence::fromWmGetHotKey(const WORD keyData) {
  const BYTE virtualKeyCode = LOBYTE(keyData);
  const BYTE modifiers = HIBYTE(keyData);
  KeySequence sequence;

  if (modifiers & HOTKEYF_SHIFT) {
    sequence.modifiers.insert(Key::fromVirtualKeyCode(VK_SHIFT));
  }

  if (modifiers & HOTKEYF_CONTROL) {
    sequence.modifiers.insert(Key::fromVirtualKeyCode(VK_CONTROL));
  }

  if (modifiers & HOTKEYF_ALT) {
    sequence.modifiers.insert(Key::fromVirtualKeyCode(VK_MENU));
  }

  // HOTKEYF_EXT only indicates an extended key; it is not a modifier and
  // should not be displayed as one.

  sequence.normalKey = Key::fromVirtualKeyCode(virtualKeyCode);
  sequence.normalKeyPressed = true;
  return sequence;
}

KeySequence KeySequence::decode(const LPARAM lParam) {
  if (HIWORD(lParam)) {
    // WM_HOTKEY encodes virtual key code on the high word
    return fromGlobalHotKey(lParam);
  }

  // WM_GETHOTKEY encodes both modifier and the key on low word only
  return fromWmGetHotKey(LOWORD(lParam));
}

void KeySequence::clear() {
  modifiers.clear();
  normalKeyPressed = false;
}
