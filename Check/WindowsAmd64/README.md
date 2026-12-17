# Windows x64 menu regression (non-MDI BlackBox.exe)

The 64-bit backend must preserve the Alt context bit in LPARAM and must not
hand custom menu shortcuts (or the translated WM_SYSCHAR) to USER32 again.
The shared StdMenus traversal must stop at NIL, including when every item
is disabled or the shortcut is not present.

## Automatic checks

- `python Check/WindowsAmd64/check-key-flags.py` checks the real ODC backend.
- `python Check/WindowsAmd64/check-menu-navigation.py /path/to/linux-amd64-build`
  compiles a temporary copy of the real shared menu implementation with the
  native AMD64 compiler. It tests 1,000 main-menu shortcuts, case-independent
  submenu shortcuts, empty lists, disabled/hidden/failed items, separators,
  a missing shortcut, ordinary shortcuts after an empty menu and GC.
  GUI side effects and font initialization are replaced only in the temporary
  test module.

## Native Windows GUI check

1. Rebuild the Windows AMD64 version as described in the repository README.
2. Run **BlackBox.exe**, not BlackBoxMDI.exe. Open an ordinary document in
   the main workspace and compile `Check/WindowsAmd64/MenuGuiCheck.cp`.
3. Execute `WinMenuGuiCheck.Run` via a Commander in that workspace.
   This sends the Alt key, WM_SYSKEYDOWN, WM_SYSCHAR and key-up messages to
   the real document window. It switches among Help, File, Edit, Insert
   and Dev twenty times, checks that the actual document overlay changes,
   tests an unknown label and closes the overlay with Escape.
   Look for `Windows x64 repeated menu navigation passed` in the Log.
   This witness assumes the usual English menu mnemonics H, F, E, I, D.
4. Also verify real keyboard input: repeat Alt+H, Alt+F, Alt+E, Alt+I,
   Alt+D twenty times without leaving the application; press Escape.
   Then press Alt+F, release Alt, and press x. Exit must follow the normal
   close/save-confirmation path without a trap.
5. Confirm that Alt+Space opens the Windows system menu, Escape closes it,
   and Alt+F4 still uses the normal close/save-confirmation path. Verify
   ordinary typing and Ctrl shortcuts as well.

The synthetic GUI test does not substitute for the real keyboard/focus
test. It is not intended for the MDI executable or localized menus.
