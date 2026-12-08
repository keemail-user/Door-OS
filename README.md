# Door-OS

A Windows XP-faithful desktop environment recreation with Door-OS branding.

## Visual direction

- Recreate the Windows XP experience as faithfully as practical: Luna blue title bars, the green Start button, XP-style taskbar and Start menu, classic window controls, desktop icons, and the Bliss-inspired desktop presentation.
- Keep Door-OS branding in appropriate system details (system name, About/System information, startup/login branding) without replacing the recognizable Windows XP visual language.
- Target a nostalgic 32-bit desktop feel.

## Retro assistant (planned after the OS foundation)

- Retro is a built-in part of the Door-OS experience, not an optional add-on.
- Voice: **low-bit robotic male voice**. Implement as browser-generated speech with audio processing for a crunchy, reduced-bit-depth computer sound; no external voice hardware is required.
- First-run experience: a staged, fictional Retro download/installation sequence.
- The in-experience delete/uninstall control should trigger Retro calling the user out and creating an uneasy moment, rather than simply presenting a normal uninstall flow.
- Retro cannot be dismissed permanently from within the session; a page refresh resets the experience.
- Keep this work scheduled after the OS foundation and core apps.

## Build order

1. Windows XP-faithful desktop shell and system UI.
2. Core desktop applications and window management.
3. Virtual computer, drives, folders, and files.
4. Command Prompt integration with the user's latest PLC implementation.
5. Retro's first-run sequence, personality, animation, and low-bit robotic male voice.

## Command Prompt

The Command Prompt is intended to support the latest PLC language implementation, not a made-up substitute. Integrate the actual latest PLC source once it is available to the project. Preserve its existing syntax, arrays, arithmetic behavior, and diagnostic/error messages.

## Current status

Early desktop prototype. The current app set and visual styling are scaffolding, not the finished XP-faithful implementation.
