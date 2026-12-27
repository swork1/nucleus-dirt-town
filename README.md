# Dirt Town: Nucleus Co-op Handler

Play [Dirt Town](https://store.steampowered.com/app/5275590/) split-screen on one PC with
[Nucleus Co-op](https://github.com/SplitScreen-Me/splitscreenme-nucleus): **2–4 players**, side by side, stacked,
or in a 2x2 grid, with controllers or keyboard and mouse.

![Four players in the same Dirt Town site, in a 2x2 grid](docs/screenshot-4-players.jpg)

<details>
<summary>Two players, one window above the other</summary>

![Two players in the same Dirt Town site, one window above the other](docs/screenshot-2-players.jpg)

</details>

Dirt Town's co-op is online-only. This handler starts one copy of the game per player, gives each copy its own
emulated Steam account, and connects them to each other on your PC. Player 1 can keep using your normal Steam
profile and save files.

## Requirements

- Windows 10 or 11 (64-bit)
- Dirt Town installed through Steam
- [Nucleus Co-op](https://github.com/SplitScreen-Me/splitscreenme-nucleus/releases) **v2.4.2 or newer**
- One input device per player:
  - **XInput controllers** (Xbox 360, Xbox One, Xbox Series, and most PC gamepads) work out of the box.
  - **PlayStation / Switch controllers** need [DS4Windows](https://github.com/schmaldeo/DS4Windows) (or DSX) with
    [HidHide](https://github.com/nefarius/HidHide) so they show up as XInput controllers. See the
    [Nucleus FAQ](https://www.splitscreen.me/docs/faq).
  - One keyboard and mouse can be one of the players. More than one keyboard/mouse pair is supported too.

## Install

1. Download `DirtTown-Nucleus-v<version>.nc` from [Releases](https://github.com/swork1/nucleus-dirt-town/releases).
2. Open Nucleus Co-op, click **Extract Handler**, and pick the `.nc` file.
3. Click **Search Game** (or **Add Game** and pick `dirttown.exe`, usually in
   `C:\Program Files (x86)\Steam\steamapps\common\Dirt Town`).

**Manual install:** download the `.zip` from Releases instead and extract it into Nucleus Co-op's `handlers` folder,
so that `handlers\Dirt Town.js` and `handlers\Dirt Town\shim\steam_api64.dll` both exist.

## Play

1. In Nucleus Co-op, select **Dirt Town** and pick a layout.
2. Press a button on each controller (or a key on the keyboard) so it appears, then drag each device onto a screen.
   Players are numbered in the order you place them, so place Player 1's device first.
3. Click **Play**. Each window opens after the previous one, about 10 seconds apart.
4. **Player 1:** start or host a site (not the editor), press **Esc**, and click **Copy join link**.
5. **Players 2–4:** click **Join a game** on the main menu and paste the join link.

**Ctrl+Q** closes every window and brings the taskbar back.

**Two or more keyboard/mouse players:** drag each keyboard *and* its mouse onto the same screen. Input locks by itself a
few seconds after the last window opens, and from then on each mouse has its own cursor and only controls its own window.
Press **End** to unlock (to use your PC normally) and again to lock. Mouse look only works while input is locked.

**One keyboard/mouse player with controllers:** no locking needed. The mouse can click in any window, so use it to paste
the join link for controller players, then click your own window to play. Press **Esc** in the game to free the cursor.

## Options

These appear in Nucleus Co-op before you press Play.

| Option | Default | What it does |
| --- | --- | --- |
| Player 1 Profile | Local Steam + Saves | Player 1 uses your Steam name and ID, and reads/writes the same save folders as when you play solo. Choose *Isolated* to give Player 1 a separate profile. |
| Graphics Quality | medium | Graphics preset for every window. `keep` leaves the game's setting alone. |
| Render Scale (%) | 100 | Resolution scale for every window. Lower it if the game runs slowly with several windows. |
| Mute Player 2+ Audio | No | Mutes the game in windows 2–4 so audio doesn't double up. |
| Debug Overlay | Off | Hides the game's network/debug panel in the top-left corner of each window. Choose *Keep* to leave the game's own setting alone. |

## Saves

- **Player 1 (default):** progress (`player`, `saves`, `sites`, `workshop`, `backup`) is shared both ways with your
  normal Steam save folder at `%APPDATA%\Dirt Town\<your account id>\`. Display settings and logs stay separate, so the
  split-screen window size never replaces your solo fullscreen settings. Don't run solo Dirt Town at the same time.
- **Players 2–4:** each has its own profile and saves under `%USERPROFILE%\NucleusCoop\Player<N>\`.

Back up `%APPDATA%\Dirt Town` before your first session if you want to be safe.

## Game updates

Nucleus Co-op links to the game files in your Steam folder, so Steam updates apply automatically. If an update
ever changes the Steamworks version the game uses, the handler may need an update too. Open an issue if the game
stops launching after a patch.

## How it works

Nucleus Co-op ships an older Goldberg Steam emulator that is missing parts of the Steamworks API Dirt Town uses.
Instead of replacing Nucleus' emulator, this handler places a small shim DLL as `steam_api64.dll` in each game
copy. The shim forwards every Steam call to Nucleus' emulator (renamed to `goldberg_api64.dll`), and adds or fixes
only what Dirt Town needs:

- **Startup:** provides `SteamInternal_SteamAPI_Init` and `SteamAPI_SteamUGC_v018`, which the emulator lacks.
- **Joining:** delivers connection-status events to the callback the game registers, so the host accepts players.
- **Loading the world:** keeps each message's lane number intact and reports a clean connection status, so the host
  streams the whole site to joining players without stalling.
- **Controllers:** tells the game's input library (SDL) to read gamepads through XInput only, so Nucleus can give each
  window its own controller.
- **Several mice:** the game reads the captured mouse with `GetRawInputBuffer`, which Nucleus' ProtoInput doesn't
  redirect. The shim hands each window the input of its own mouse there.
- **Arrow keys with several keyboards:** Nucleus' ProtoInput passes them on as numpad keys. The shim corrects that.
- **Player 1 saves:** when *Player 1 Profile* is on, links Player 1's progress folders to your real save folder.

The shim talks only to the local emulator and your local files. It downloads nothing and contacts no servers.
The source is [`shim/steam_api64_shim.c`](shim/steam_api64_shim.c), and every release is built from source by
[GitHub Actions](.github/workflows/build.yml). `BUILD-INFO.txt` inside each package names the exact commit and the
DLL's SHA-256.

## Troubleshooting

- **A controller doesn't do anything in its window.** Make sure it's an XInput controller (see Requirements), wake it
  up, and press a button on it in Nucleus Co-op before dragging it onto a screen.
- **A second mouse doesn't click or look around.** Update to v1.0.2 or newer, and make sure input is locked (press
  **End**).
- **The mouse gets stuck in a controller player's window or a screen corner.** Update to v1.0.3 or newer. To get back to
  your own window, click it.
- **Arrow keys don't work with several keyboards.** Update to v1.0.4 or newer.
- **Alt+A or Alt+R does nothing in the game.** Nucleus Co-op uses these as its own shortcuts, so the game never sees
  them. In Nucleus Co-op's settings, open the **Layout** tab and change *Change Childs Foreground Window* from Alt+A to
  something you don't use. Alt+R is *Hotkeys Reminder* on the **Settings** tab.
- **A PlayStation controller controls two windows at once.** Turn on *Hide DS4 Controller* in DS4Windows (needs
  HidHide).
- **The taskbar covers the bottom window.** The handler hides the taskbar during play. If it reappears, press Ctrl+Q
  and start again.
- **"Could not join" or joining hangs.** Make sure Player 1 is hosting a site (not in the editor), then copy a fresh
  join link.
- **Player 1 doesn't save.** Check that `%APPDATA%\Dirt Town\<account id>\` exists (play Dirt Town solo once first),
  and that solo Dirt Town isn't running.

Game logs for each player are in `%USERPROFILE%\NucleusCoop\Player<N>\AppData\Roaming\Dirt Town\<id>\log\`.
Please attach them when you [open an issue](https://github.com/swork1/nucleus-dirt-town/issues).

## Build from source

You need Windows, PowerShell, and a 64-bit MinGW-w64 `gcc` on PATH (for example from
[MSYS2](https://www.msys2.org/): `pacman -S mingw-w64-ucrt-x86_64-gcc`).

```powershell
git clone https://github.com/swork1/nucleus-dirt-town.git
cd nucleus-dirt-town
.\tools\build.ps1                                  # builds handlers\Dirt Town\shim\steam_api64.dll
.\tools\install.ps1 -NucleusDir "C:\NucleusCoop"   # copies the handler into your Nucleus Co-op folder
.\tools\package.ps1                                # builds dist\*.nc and dist\*.zip for a release
```

See [CONTRIBUTING.md](CONTRIBUTING.md) for how to test changes.

## Credits

- [SplitScreen.Me / Nucleus Co-op](https://github.com/SplitScreen-Me/splitscreenme-nucleus) for Nucleus Co-op,
  ProtoInput, and the bundled Goldberg Steam emulator.
- [Goldberg Steam Emulator](https://gitlab.com/Mr_Goldberg/goldberg_emulator) for Steam emulation.

## License

[MIT](LICENSE). Not affiliated with the developers of Dirt Town, Valve, or SplitScreen.Me. You need to own Dirt Town
on Steam to use this handler.
