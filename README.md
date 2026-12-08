# Door-OS

A Windows XP-faithful desktop environment recreation with Door-OS branding.

## Visual direction

- Recreate the Windows XP experience as faithfully as practical: Luna blue title bars, the green Start button, XP-style taskbar and Start menu, classic window controls, desktop icons, and the Bliss-inspired desktop presentation.
- Keep Door-OS branding in appropriate system details (system name, About/System information, startup/login branding) without replacing the recognizable Windows XP visual language.
- Target a nostalgic 32-bit desktop feel.

## Retro assistant (planned after the OS foundation)

- Retro is a built-in part of the Door-OS experience, not an optional add-on.
- Normal voice: **low-bit robotic male voice**.
- Glitch/call-out voice: **deep, distorted computer voice**, used when Retro glitches or calls the user out.
- Both voices should be implemented in-browser (for example, browser speech synthesis with audio processing); no external voice hardware is required.
- First-run experience: a staged, fictional Retro download/installation sequence.
- Include a clearly fictional **Delete Retro** prank button. It does not uninstall, disable, or remove Retro. Clicking it triggers Retro calling the user out and creating an uneasy moment.
- The prank must not interfere with normal website navigation or browser controls. Visitors remain free to close or leave the website whenever they want. Refreshing the page resets the in-session experience.
- Keep Retro's implementation scheduled after the OS foundation and core apps.

## Build order

1. Windows XP-faithful desktop shell and system UI.
2. Core desktop applications and window management.
3. Virtual computer, drives, folders, and files.
4. Command Prompt integration with the user's latest PLC implementation.
5. Retro's first-run sequence, personality, animation, and two voice modes.

## Command Prompt

The Command Prompt is intended to support the latest PLC language implementation, not a made-up substitute. Integrate the actual latest PLC source once it is available to the project. Preserve its existing syntax, arrays, arithmetic behavior, and diagnostic/error messages.

## Current status

Early desktop prototype. The current app set and visual styling are scaffolding, not the finished XP-faithful implementation.
