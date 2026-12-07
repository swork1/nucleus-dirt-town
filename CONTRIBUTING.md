# Contributing

Bug reports, fixes, and testing on different setups are all welcome.

## Reporting a bug

Open an [issue](https://github.com/swork1/nucleus-dirt-town/issues/new/choose) and include:

- Handler version (from `handlers\Dirt Town\BUILD-INFO.txt`), Nucleus Co-op version, and the Dirt Town build
  (shown on the game's main menu).
- Number of players, layout, and the input devices used (controller models, keyboard/mouse).
- What you expected and what happened.
- Logs:
  - Game logs: `%USERPROFILE%\NucleusCoop\Player<N>\AppData\Roaming\Dirt Town\<id>\log\` (latest `run.*.log` for each player).
  - Nucleus Co-op log: turn on the debug log option in Nucleus Co-op's settings, reproduce the problem, and attach
    `debug-log.txt` from the Nucleus Co-op folder.

Logs can include your Windows user name in file paths. Remove anything you don't want to share before posting.

## Making changes

1. Fork the repo and create a branch.
2. Build and install into your Nucleus Co-op folder:

   ```powershell
   .\tools\build.ps1
   .\tools\install.ps1 -NucleusDir "C:\path\to\NucleusCoop"
   ```

3. Restart Nucleus Co-op and test at least a two-player session: host on Player 1, join on Player 2, and load into
   a site. If you change input handling, test with a controller on each player.
4. Open a pull request that describes what you changed and how you tested it.

### Rules for the handler script

- `handlers/Dirt Town.js` runs in Nucleus Co-op's Jint interpreter, which only supports **ES5**: use `var`, `function`,
  and string concatenation. No `let`/`const`, arrow functions, template literals, or classes. CI checks that the file
  parses.
- Keep `Game.GameName = "Dirt Town"` and the `handlers/Dirt Town/` folder name in sync. Nucleus Co-op uses the
  game name to pick the handler folder.
- Don't hard-code paths from your own PC. Use `Context` paths (`Context.EnvironmentPlayer`,
  `Context.NucleusEnvironmentRoot`, `Context.ScriptFolder`) and the Steam registry keys.

### Rules for the shim

- The shim must build without warnings with `-Wall -Wextra` and stay a thin layer: forward to `goldberg_api64.dll`
  and only add what the game needs.
- No network access, downloads, or telemetry.
- When you add a new override, remove its line from `shim/steam_api64.def` (lines there are plain forwards) and
  export the function from `steam_api64_shim.c`.

## Releases

1. Update `VERSION` and `CHANGELOG.md`, and commit.
2. Tag the commit `v<version>` and push the tag. GitHub Actions builds the DLL, packages `.nc` and `.zip`, and
   creates the GitHub release.
3. Upload the `.nc` to the handler's page on the [SplitScreen.Me Hub](https://hub.splitscreen.me/).
