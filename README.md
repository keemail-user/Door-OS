# Door-OS

A browser-based, Windows XP-faithful desktop recreation with Door-OS branding.

## Product direction

- XP Luna visual language: blue title bars, green Start button, XP-style taskbar, desktop icons, and the supplied wallpaper image.
- Door-OS branding stays in system details; it should not replace the recognizable XP visual language.
- The desktop loads directly. Retro is installed later by opening the **Install Retro** desktop icon.
- Retro is a built-in assistant after installation. The fake Delete Retro flow is a prank only; it never removes him or blocks normal browser exit.

## Applications

The desktop includes My Computer, My Documents, Notepad, Paint, Command Prompt, Internet Explorer (fictional Door-OS pages), Calculator, WordPad, Solitaire, Minesweeper, Control Panel, Recycle Bin, Sound Recorder, Help, and About.

Several applications now have working interactions: Klondike Solitaire, Minesweeper, Paint, Notepad, WordPad, Calculator, and microphone-based Sound Recorder. Control Panel and the virtual file system still need deeper implementation. The pretend browser intentionally stays inside the fictional Door-OS network.

## PLC

- `plc.c` is the preserved native PLC 0.2.0 source that was previously uploaded.
- `plc.js` is the browser-side PLC 0.3.0 interpreter used by Command Prompt. It implements the recovered 0.3.0 language rules: 1-based arrays, variables, arithmetic, logic values, INPUT?, OUT?, BUT? choices, IF?/ELSE IF?/ELSE?/THEN?, LOOP?/?LOOP, and WHY/TRY diagnostics.
- Open Command Prompt and type `PLC` to enter the interpreter. Type `EXIT` to return to the DOS prompt, or `RESET` while in PLC mode to clear variables and arrays.
- The browser interpreter is a JavaScript implementation of the language specification; it is not a WebAssembly build of the C source.

## Checks

GitHub Actions runs the PLC regression suite with Node's built-in test runner.

## Current status

This is an active recreation, not a finished Windows XP clone. The shell and app collection still need a visual and functional polish pass; see the repository issues / subsequent commits for ongoing work.
