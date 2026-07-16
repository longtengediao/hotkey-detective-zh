/*!
 * \file    HotkeyTable.h
 * \brief   Contains stuff and definitions related to the UI hotkey table.
 * \author  Itachi
 * \date    2020-12-01
 *
 * The key part of the Hotkey Detective is the table presenting hotkeys and
 * associated processes. All stuff related to this UI component are included in
 * this header file.
 */

#ifndef HOTKEY_DETECTIVE__HOTKEYTABLE_H_
#define HOTKEY_DETECTIVE__HOTKEYTABLE_H_

#include <windows.h>

#include <vector>

#include "KeySequence.h"

#define HOTKEY_LENGTH 32
#define TABLE_COLUMNS 2

/*!
 * \brief This is a helper structure containing entries appearing in the main
 *        table.
 */
struct TableEntry final {
  std::wstring hotkey;       //!< A string with a key combination
  std::wstring processPath;  //!< A string with a path to the process
  bool unassigned;           //!< True when the hotkey has no owning process

  TableEntry(std::wstring sequence, std::wstring processPath, bool isUnassigned = false)
      : hotkey(std::move(sequence)),
        processPath(std::move(processPath)),
        unassigned(isUnassigned) {}
};

/*!
 * \brief A class representing the main table on the GUI.
 *
 * This class should enclose all table related operations, especially: creation
 * and modification.
 */
class HotkeyTable {
  HWND tableHwnd;  //!< A windowHandle to the table

  std::vector<TableEntry> entries;  //!< A vector of entries displayed on the
                                    //!< list
 public:
  /*!
   * \brief Adds a new entry to the table.
   *
   * This method adds a new entry both to the table and to the backing vector.
   *
   * \param[in] keySequence a string containing the key combination
   * \param[in] processPath a string containing the path to the process
   */
  void addEntry(std::wstring keySequence,
                std::wstring processPath,
                bool unassigned = false);

  /*!
   * \brief A WM_NOTIFY handler.
   *
   * This handler should be called at each WM_NOTIFY message received by the
   * parent window.
   *
   * When the parent window requires more data while rendering the table (i.e.
   * when the table has more than one column) it sends WM_NOTIFY message with an
   * LVN_GETDISPINFOW command.
   *
   * \param[in] lParam an lParam of the WM_NOTIFY message
   */
  void handleWmNotify(LPARAM lParam);

  /*!
   * \brief Adds the table to the specified window.
   *
   * This method add the table to the window and initializes its columns.
   *
   * \param[in] parentWindow    a parent to window to add the table to
   * \param[in] hInstance       an HINSTANCE of the process owning the window
   */
  void addToWindow(HWND parentWindow, HINSTANCE hInstance);

  /*!
   * \brief Resize the table to fill the parent window's client area.
   *
   * \param[in] parentWindow the parent window whose client area is used
   */
  void resizeToParent(HWND parentWindow);

  /*!
   * \brief Update the column titles from the current string resources.
   */
  void updateColumnTitles();

  /*!
   * \brief Update the display text of all unassigned entries.
   *
   * \param[in] unassignedText the text to show for unassigned hotkeys
   */
  void refreshUnassignedText(std::wstring unassignedText);
};

#endif  // HOTKEY_DETECTIVE__HOTKEYTABLE_H_
