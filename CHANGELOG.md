# Changelog

## 1.0.4

- Arrow keys, Home, End, Page Up/Down, Insert, and Delete now work with two or more keyboard/mouse players. The game took
  them for numpad keys.
- README: how to free **Alt+A** if your controls use Alt with WASD.

## 1.0.3

Fixes for one keyboard/mouse player with controllers:

- Clicking in a controller player's window no longer traps the mouse there.
- Pressing **End** no longer pins the mouse in a screen corner. Nothing needs locking with a single mouse, so End now
  has no effect in this setup.

## 1.0.2

Fixes for two or more keyboard/mouse players:

- Looking around with the mouse now works in every window. The game reads the captured mouse in a way Nucleus Co-op
  doesn't redirect, so the shim now passes each player's mouse on to it.
- Menus and clicks now work in every window, not only the one under the real cursor.
- Input now locks by itself a few seconds after the last window opens. Press **End** to unlock or lock it.
- While input is unlocked, one mouse no longer reaches every window.

## 1.0.1

- New option **Debug Overlay** (default *Off*): hides the game's network/debug panel in every window.

## 1.0.0

First public release.

- 2–4 player split-screen (vertical, horizontal, 2x2) with controllers and keyboard/mouse.
- Steamworks shim that adds the startup functions Dirt Town needs to Nucleus Co-op's bundled Goldberg emulator.
- Fixed joining (connection-status callbacks) and world streaming (message lanes, real-time connection status) over
  Goldberg networking.
- One XInput controller per window.
- Optional: Player 1 uses your local Steam profile and shares saves with solo play.
- Options for graphics quality, render scale, and muting Players 2–4.
