# Windows x64 menu regression (non-MDI BlackBox.exe)

The 64-bit backend must preserve the Alt context bit in LPARAM and dispatch
custom Alt-letter mnemonics before USER32 TranslateMessage. The shared
StdMenus traversal must stop at NIL, and Views.Omnicast must initialize the
recipient field of each view message (including fresh, uninitialized local
records). Menu navigation is not an interpreter command.

## Automatic checks

- `python Check/WindowsAmd64/check-key-flags.py` checks the real ODC backend
  and main message pump.
- With a Linux AMD64 build containing the current patched Views module,
  `python Check/WindowsAmd64/check-menu-navigation.py /path/to/linux-amd64-build`
  compiles a temporary copy of the real shared menu implementation with the
  native AMD64 compiler. It verifies 1,400 main-menu shortcut dispatches
  (Help, File, Edit, Attributes, Insert, Dev, Tools), case-independent submenu
  shortcuts, empty lists, disabled/hidden/failed items, separators, a missing
  shortcut, ordinary shortcuts after an empty menu and GC. GUI side effects
  and font initialization are replaced only in the temporary test module.
- In a **fresh headless interpreter**, compile
  `Check/WindowsAmd64/MenuBroadcastCheck.cp` with ConsCompiler.Compile and
  execute `StdMenuBroadcastCheck.RunLocal` and `StdMenuBroadcastCheck.Run`.
  These test 1,000 fresh stack records and 1,000 reused messages, respectively.
  The original Views fails both at the non-NIL target assertion; the corrected
  Views passes both. Do not execute this check inside the graphical IDE,
  because it installs a recording message hook.

## Native Windows GUI checks

1. Rebuild the Windows AMD64 version as described in the repository README.
2. Run **BlackBox.exe**, not BlackBoxMDI.exe. Open an ordinary document in
   the main workspace and compile `Check/WindowsAmd64/MenuGuiCheck.cp`.
3. With no menu open, execute `WinMenuGuiCheck.RunQueued` via a Commander
   in that workspace and keep focus there. This posts the two exact
   sequences H-F-E-A-I and H-F-E-I-D-T through the normal Windows event
   loop twenty times, checks each actual document overlay transition,
   then closes the last overlay with Escape. It reports either
   `Windows queued menu switching passed: 220 switches` or the failed step
   and expected mnemonic. It allows up to two seconds for each switch.
4. Optionally execute `WinMenuGuiCheck.Run` for direct window-message
   coverage, including WM_SYSCHAR, unmatched label and Escape.
   Look for `Windows x64 repeated menu navigation passed` in the Log.
5. Also verify real keyboard input: repeat Alt+H, Alt+F, Alt+E, Alt+A,
   Alt+I and Alt+H, Alt+F, Alt+E, Alt+I, Alt+D, Alt+T, without leaving the
   application. Press Escape, then Alt+F, release Alt, and press x. Exit
   must follow the normal close/save-confirmation path without a trap.
6. Confirm Alt+Space opens the Windows system menu, Escape closes it,
   and Alt+F4 still uses the normal close/save-confirmation path. Verify
   ordinary typing and Ctrl shortcuts as well.

The synthetic GUI checks do not substitute for the real keyboard/focus
test and assume the usual English menu mnemonics, not localized menus.
