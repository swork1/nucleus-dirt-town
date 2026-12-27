// Nucleus Co-op Handler for Dirt Town (Steam AppID: 5275590)
// Supports 2-4 players in vertical, horizontal, or 2x2 split-screen on one or more monitors.
// Source, issues, and build instructions: https://github.com/swork1/nucleus-dirt-town
// Requires the "Dirt Town" folder (shim\steam_api64.dll) next to this script.
// Note: Nucleus Co-op's interpreter (Jint) requires ES5 JavaScript syntax.

Game.ExecutableName = "dirttown.exe";
Game.StartArguments = "";
Game.SteamID = "5275590";
Game.GUID = "Dirt Town";
Game.GameName = "Dirt Town";
Game.MaxPlayers = 4;
Game.MaxPlayersOneMonitor = 4;

Game.HandlerInterval = 100;
Game.PauseBetweenStarts = 10;
Game.PauseBetweenProcessGrab = 5;
Game.Debug = false;

Game.SymlinkGame = true;
Game.SymlinkExe = false;
Game.SymlinkFolders = true;
Game.FileSymlinkExclusions = [
  "steam_api64.dll",
  "goldberg_api64.dll",
  "steam_appid.txt",
  "steam_interfaces.txt",
  "local_save.txt"
];

// Isolate %APPDATA%\Dirt Town\<AccountID>\ per player so saves, logs, and settings.machine.toml never collide.
Game.UseNucleusEnvironment = true;
Game.UserProfileConfigPath = "AppData\\Roaming\\Dirt Town";
Game.UserProfileSavePath = "AppData\\Roaming\\Dirt Town";
Game.UserProfileConfigPathNoCopy = true;
Game.UserProfileSavePathNoCopy = true;

// Steam emulation (Goldberg) + unique SteamIDs per instance.
// IMPORTANT: Keep steam_appid.txt out of the game root (GoldbergIgnoreSteamAppId = true) and place it
// inside settings\steam_appid.txt instead; otherwise dirttown.exe enters dev-home mode (<exe>\out\home).
Game.UseGoldberg = true;
Game.GoldbergNoLocalSave = true;
Game.GoldbergIgnoreSteamAppId = true;
Game.PlayerSteamIDs = [
  "76561198000000001",
  "76561198000000002",
  "76561198000000003",
  "76561198000000004"
];

// Windowing & focus management (handled via ProtoInput + Nucleus ChangeGameWindow)
Game.Hook.ForceFocus = true;
Game.Hook.ForceFocusWindowName = "Dirt Town";
Game.HasDynamicWindowTitle = true;
Game.HookFocus = false;
Game.FakeFocus = true;
Game.FakeFocusInterval = 1000;
Game.FakeFocusSendActivate = true;
Game.SetWindowHook = false;
Game.ResetWindows = true;
Game.DontResize = false;
Game.DontReposition = false;
Game.DontRemoveBorders = false;
Game.NotTopMost = true;
Game.HideTaskbar = true;
Game.ForwardWindowToProtoInput = true;

// Input: support both Gamepads and Multiple Keyboards & Mice via ProtoInput
Game.SupportsKeyboard = true;
Game.SupportsMultipleKeyboardsAndMice = true;
Game.LockInputAtStart = false;
Game.LockInputSuspendsExplorer = false;
Game.Hook.DInputEnabled = false;
Game.Hook.DInputForceDisable = false;
Game.Hook.XInputEnabled = false;
Game.Hook.XInputReroute = false;
Game.Hook.CustomDllEnabled = false;

// Explicitly disable deprecated legacy Nucleus input hooks so they do not conflict with ProtoInput
Game.HookSetCursorPos = false;
Game.HookGetCursorPos = false;
Game.HookGetKeyState = false;
Game.HookGetAsyncKeyState = false;
Game.HookGetKeyboardState = false;
Game.HookFilterRawInput = false;
Game.HookFilterMouseMessages = false;
Game.HookUseLegacyInput = false;
Game.HookDontUpdateLegacyInMouseMsg = false;
Game.HookMouseVisibility = false;
Game.SendNormalMouseInput = false;
Game.SendNormalKeyboardInput = false;
Game.SendScrollWheel = false;
Game.ForwardRawKeyboardInput = false;
Game.ForwardRawMouseInput = false;
Game.HookReRegisterRawInput = false;
Game.HookReRegisterRawInputMouse = false;
Game.HookReRegisterRawInputKeyboard = false;
Game.DrawFakeMouseCursor = false;

Game.ProtoInput.InjectStartup = true;
Game.ProtoInput.XinputHook = true;
Game.ProtoInput.UseOpenXinput = false;
Game.ProtoInput.CreateSingleHIDHook = false;
Game.ProtoInput.DinputDeviceHook = false;
Game.ProtoInput.UseDinputRedirection = false;

Game.ProtoInput.RegisterRawInputHook = true;
Game.ProtoInput.GetRawInputDataHook = true;
Game.ProtoInput.MessageFilterHook = true;
Game.ProtoInput.FocusHooks = true;
Game.ProtoInput.EnableFocusMessageLoop = true;
Game.ProtoInput.FocusLoopIntervalMilliseconds = 5;
Game.ProtoInput.FocusLoop_WM_ACTIVATE = true;
Game.ProtoInput.FocusLoop_WM_ACTIVATEAPP = false;
Game.ProtoInput.FocusLoop_WM_NCACTIVATE = false;
Game.ProtoInput.FocusLoop_WM_SETFOCUS = true;
Game.ProtoInput.FocusLoop_WM_MOUSEACTIVATE = true;

Game.ProtoInput.SendMouseWheelMessages = true;
Game.ProtoInput.SendMouseButtonMessages = true;
Game.ProtoInput.SendMouseMovementMessages = true;
Game.ProtoInput.SendKeyboardButtonMessages = true;

Game.ProtoInput.DrawFakeCursor = Nucleus.DrawFakeCursor.Fix;
Game.ProtoInput.FreezeExternalInputWhenInputNotLocked = true;
Game.ProtoInput.AutoHideTaskbar = true;

var useMultiKbmHooks = false;
var WM_MOUSELEAVE = 0x02A3;

function usesKeyboardOrMouse(player) {
  return player.IsRawKeyboard || player.IsRawMouse || player.IsKeyboardPlayer;
}

// With one keyboard/mouse there is nothing to lock: Nucleus's lock would only take the mouse and keyboard away from the
// player using them. Undo it and put that player's window back in front.
function cancelInputLock() {
  ProtoInput.LockInput(false);
  for (var i = 0; i < PlayerList.Count; i++) {
    var player = PlayerList[i];
    if (usesKeyboardOrMouse(player) && player.ProcessData && player.ProcessData.HWnd) {
      importNamespace("Nucleus.Gaming.Windows.Interop").User32Interop.SetForegroundWindow(player.ProcessData.HWnd.NativePtr);
      return;
    }
  }
}

Game.ProtoInput.OnInputLocked = function() {
  if (!useMultiKbmHooks) {
    cancelInputLock();
    return;
  }
  for (var i = 0; i < PlayerList.Count; i++) {
    var player = PlayerList[i];
    ProtoInput.InstallHook(player.ProtoInputInstanceHandle, ProtoInput.Values.GetCursorPosHookID);
    ProtoInput.InstallHook(player.ProtoInputInstanceHandle, ProtoInput.Values.SetCursorPosHookID);
    ProtoInput.InstallHook(player.ProtoInputInstanceHandle, ProtoInput.Values.GetKeyStateHookID);
    ProtoInput.InstallHook(player.ProtoInputInstanceHandle, ProtoInput.Values.GetAsyncKeyStateHookID);
    ProtoInput.InstallHook(player.ProtoInputInstanceHandle, ProtoInput.Values.GetKeyboardStateHookID);
    ProtoInput.InstallHook(player.ProtoInputInstanceHandle, ProtoInput.Values.CursorVisibilityStateHookID);
    ProtoInput.InstallHook(player.ProtoInputInstanceHandle, ProtoInput.Values.ClipCursorHookID);

    ProtoInput.EnableMessageFilter(player.ProtoInputInstanceHandle, ProtoInput.Values.RawInputFilterID);
    ProtoInput.EnableMessageFilter(player.ProtoInputInstanceHandle, ProtoInput.Values.MouseMoveFilterID);
    ProtoInput.EnableMessageFilter(player.ProtoInputInstanceHandle, ProtoInput.Values.MouseActivateFilterID);
    ProtoInput.EnableMessageFilter(player.ProtoInputInstanceHandle, ProtoInput.Values.WindowActivateFilterID);
    ProtoInput.EnableMessageFilter(player.ProtoInputInstanceHandle, ProtoInput.Values.WindowActivateAppFilterID);
    ProtoInput.EnableMessageFilter(player.ProtoInputInstanceHandle, ProtoInput.Values.MouseWheelFilterID);
    ProtoInput.EnableMessageFilter(player.ProtoInputInstanceHandle, ProtoInput.Values.MouseButtonFilterID);
    ProtoInput.EnableMessageFilter(player.ProtoInputInstanceHandle, ProtoInput.Values.KeyboardButtonFilterID);

    // The real cursor is parked in a screen corner while locked, so Windows keeps telling the other windows that the
    // mouse left them. SDL then drops hover and clicks for those players.
    ProtoInput.EnableMessageBlock(player.ProtoInputInstanceHandle, WM_MOUSELEAVE);

    ProtoInput.SetRawInputBypass(player.ProtoInputInstanceHandle, false);
    ProtoInput.SetDrawFakeCursor(player.ProtoInputInstanceHandle, true);
  }
};

Game.ProtoInput.OnInputUnlocked = function() {
  if (!useMultiKbmHooks) {
    return;
  }
  for (var i = 0; i < PlayerList.Count; i++) {
    var player = PlayerList[i];
    ProtoInput.UninstallHook(player.ProtoInputInstanceHandle, ProtoInput.Values.GetCursorPosHookID);
    ProtoInput.UninstallHook(player.ProtoInputInstanceHandle, ProtoInput.Values.SetCursorPosHookID);
    ProtoInput.UninstallHook(player.ProtoInputInstanceHandle, ProtoInput.Values.GetKeyStateHookID);
    ProtoInput.UninstallHook(player.ProtoInputInstanceHandle, ProtoInput.Values.GetAsyncKeyStateHookID);
    ProtoInput.UninstallHook(player.ProtoInputInstanceHandle, ProtoInput.Values.GetKeyboardStateHookID);
    ProtoInput.UninstallHook(player.ProtoInputInstanceHandle, ProtoInput.Values.CursorVisibilityStateHookID);
    ProtoInput.UninstallHook(player.ProtoInputInstanceHandle, ProtoInput.Values.ClipCursorHookID);

    ProtoInput.DisableMessageFilter(player.ProtoInputInstanceHandle, ProtoInput.Values.RawInputFilterID);
    ProtoInput.DisableMessageFilter(player.ProtoInputInstanceHandle, ProtoInput.Values.MouseMoveFilterID);
    ProtoInput.DisableMessageFilter(player.ProtoInputInstanceHandle, ProtoInput.Values.MouseActivateFilterID);
    ProtoInput.DisableMessageFilter(player.ProtoInputInstanceHandle, ProtoInput.Values.WindowActivateFilterID);
    ProtoInput.DisableMessageFilter(player.ProtoInputInstanceHandle, ProtoInput.Values.WindowActivateAppFilterID);
    ProtoInput.DisableMessageFilter(player.ProtoInputInstanceHandle, ProtoInput.Values.MouseWheelFilterID);
    ProtoInput.DisableMessageFilter(player.ProtoInputInstanceHandle, ProtoInput.Values.MouseButtonFilterID);
    ProtoInput.DisableMessageFilter(player.ProtoInputInstanceHandle, ProtoInput.Values.KeyboardButtonFilterID);

    ProtoInput.DisableMessageBlock(player.ProtoInputInstanceHandle, WM_MOUSELEAVE);

    // Keep the bypass off: it would send every mouse to every window and turn all cameras at once.
    ProtoInput.SetRawInputBypass(player.ProtoInputInstanceHandle, false);
    ProtoInput.SetDrawFakeCursor(player.ProtoInputInstanceHandle, false);
  }
};

Game.AddOption(
  "Graphics Quality",
  "Graphics preset written to each split-screen instance's settings.machine.toml.",
  "graphics",
  ["keep", "low", "medium", "high"],
  "medium"
);

Game.AddOption(
  "Render Scale (%)",
  "Resolution scale percentage for each split-screen window.",
  "render_scale",
  ["keep", "50", "75", "100"],
  "100"
);

Game.AddOption(
  "Mute Player 2+ Audio",
  "Mutes Players 2-4 in settings.machine.toml so audio does not stack across windows.",
  "mute_extra",
  ["No", "Yes"],
  "No"
);

Game.AddOption(
  "Debug Overlay",
  "Shows or hides the game's network/debug panel in the top-left corner of every window.",
  "debug_overlay",
  ["Off", "Keep"],
  "Off"
);

Game.AddOption(
  "Player 1 Profile",
  "Use your local Steam name & saves (two-way sync) for Player 1, or keep Player 1 isolated.",
  "p1_real_steam",
  ["Yes (Local Steam + Saves)", "No (Isolated Player1)"],
  "Yes (Local Steam + Saves)"
);

Game.Description =
  "Split-screen Dirt Town for 2-4 players (vertical, horizontal, or 2x2).\n\n" +
  "HOW TO CONNECT:\n" +
  "1. Player 1 starts or hosts a site (not in the editor), opens Esc, and clicks 'Copy join link'.\n" +
  "2. Players 2-4 click 'Join a game' on the main menu and paste the join link (or Player 1's Steam64 ID).\n" +
  "3. Press Ctrl+Q anytime to close all split-screen windows and restore the taskbar. With 2+ keyboards/mice, input locks by itself a few seconds after the last window opens; press END to unlock/lock it.";

// Exact decimal string subtraction: steamId64 - 76561197960265728 (avoids IEEE-754 53-bit precision loss).
function steamId64ToAccountId(steamIdStr) {
  var base = "76561197960265728";
  var a = String(steamIdStr || "");
  if (a.length < base.length || (a.length === base.length && a < base)) {
    return "0";
  }
  var borrow = 0;
  var digits = [];
  var i = a.length - 1;
  var j = base.length - 1;
  while (i >= 0) {
    var da = a.charCodeAt(i) - 48 - borrow;
    var db = j >= 0 ? base.charCodeAt(j) - 48 : 0;
    if (da < db) {
      da += 10;
      borrow = 1;
    } else {
      borrow = 0;
    }
    digits.push(String(da - db));
    i--;
    j--;
  }
  digits.reverse();
  var res = digits.join("").replace(/^0+/, "");
  return res.length > 0 ? res : "0";
}

function safeReadRegKey(rootKey, subKey, valueName) {
  try {
    var val = Context.ReadRegKey(rootKey, subKey, valueName);
    return val ? String(val) : "";
  } catch (e) {
    return "";
  }
}

// Parse %SteamPath%\config\loginusers.vdf and resolve the active/most-recent local Steam user.
function resolveLocalSteamProfile() {
  var candidates = [];
  var regPath = safeReadRegKey("HKEY_CURRENT_USER", "Software\\Valve\\Steam", "SteamPath");
  if (regPath) candidates.push(regPath);
  var regWow = safeReadRegKey("HKEY_LOCAL_MACHINE", "SOFTWARE\\WOW6432Node\\Valve\\Steam", "InstallPath");
  if (regWow) candidates.push(regWow);
  candidates.push("C:\\Program Files (x86)\\Steam");
  candidates.push("C:\\Program Files\\Steam");

  var vdfPath = "";
  for (var c = 0; c < candidates.length; c++) {
    var probe = candidates[c].replace(/\//g, "\\").replace(/\\+$/, "") + "\\config\\loginusers.vdf";
    if (System.IO.File.Exists(probe)) {
      vdfPath = probe;
      break;
    }
  }
  if (!vdfPath) {
    return null;
  }

  var activeUser = safeReadRegKey("HKEY_CURRENT_USER", "Software\\Valve\\Steam\\ActiveProcess", "ActiveUser");
  var lastName = safeReadRegKey("HKEY_CURRENT_USER", "Software\\Valve\\Steam", "LastGameNameUsed");
  var lines = System.IO.File.ReadAllText(vdfPath).replace(/\r\n/g, "\n").split("\n");

  var users = [];
  var current = null;
  var depth = 0;
  var pendingId = "";
  var reId = /^\s*"(7656119[0-9]{10})"\s*$/;
  var reKv = /^\s*"([^"]+)"\s+"([^"]*)"\s*$/;

  for (var i = 0; i < lines.length; i++) {
    var ln = lines[i];
    if (depth === 1 && !current) {
      var mId = reId.exec(ln);
      if (mId) {
        pendingId = mId[1];
        continue;
      }
    }
    if (ln.indexOf("{") !== -1) {
      depth++;
      if (depth === 2 && pendingId) {
        current = { steamId: pendingId, personaName: "", mostRecent: false, autoLogin: false, ts: 0 };
        pendingId = "";
      }
      continue;
    }
    if (ln.indexOf("}") !== -1) {
      if (depth === 2 && current) {
        users.push(current);
        current = null;
      }
      depth--;
      continue;
    }
    if (depth === 2 && current) {
      var mKv = reKv.exec(ln);
      if (mKv) {
        var k = mKv[1].toLowerCase();
        var v = mKv[2];
        if (k === "personaname") current.personaName = v;
        else if (k === "mostrecent" && v === "1") current.mostRecent = true;
        else if (k === "autologin" && v === "1") current.autoLogin = true;
        else if (k === "timestamp") current.ts = parseInt(v, 10) || 0;
      }
    }
  }

  if (users.length === 0) {
    return null;
  }

  var chosen = null;
  if (activeUser && activeUser !== "0") {
    for (var u = 0; u < users.length; u++) {
      if (steamId64ToAccountId(users[u].steamId) === activeUser) {
        chosen = users[u];
        break;
      }
    }
  }
  if (!chosen) {
    for (var u2 = 0; u2 < users.length; u2++) {
      if (users[u2].mostRecent || users[u2].autoLogin) {
        if (!chosen || users[u2].ts > chosen.ts) {
          chosen = users[u2];
        }
      }
    }
  }
  if (!chosen) {
    chosen = users[0];
    for (var u3 = 1; u3 < users.length; u3++) {
      if (users[u3].ts > chosen.ts) {
        chosen = users[u3];
      }
    }
  }

  if (!chosen.personaName && lastName) {
    chosen.personaName = lastName;
  }
  return chosen;
}

function upsertTopLevelTomlKey(lines, key, formattedValue) {
  var reKey = new RegExp("^\\s*" + key + "\\s*=");
  var firstSectionIdx = lines.length;
  for (var i = 0; i < lines.length; i++) {
    var trimmed = lines[i].replace(/^\s+|\s+$/g, "");
    if (trimmed.length > 0 && trimmed.charAt(0) === "[") {
      firstSectionIdx = i;
      break;
    }
    if (reKey.test(lines[i])) {
      lines[i] = key + " = " + formattedValue;
      return lines;
    }
  }
  lines.splice(firstSectionIdx, 0, key + " = " + formattedValue);
  return lines;
}

Game.Play = function() {
  // Ensure StartArguments is never null when ProtoInput.InjectStartup calls EasyHookInjectStartup.
  if (!Context.StartArguments) {
    Context.StartArguments = "";
  }

  if (Context.PlayerID === 0) {
    var kbmPlayers = 0;
    for (var pIdx = 0; pIdx < PlayerList.Count; pIdx++) {
      var pl = PlayerList[pIdx];
      if (pl.ScreenIndex !== -1 && usesKeyboardOrMouse(pl)) {
        kbmPlayers++;
      }
    }
    // Only intercept RawInput when 2+ players use keyboard/mouse; with 1 KB+M + controllers,
    // keeping RawInput unhooked lets normal clicking, typing, and Ctrl+V pasting work in any window.
    useMultiKbmHooks = kbmPlayers > 1;
    Game.ProtoInput.RegisterRawInputHook = useMultiKbmHooks;
    Game.ProtoInput.GetRawInputDataHook = useMultiKbmHooks;
    Game.ProtoInput.MessageFilterHook = useMultiKbmHooks;
    Game.ProtoInput.FreezeExternalInputWhenInputNotLocked = useMultiKbmHooks;
    // Each mouse only controls its own window while input is locked, so lock it once every window is up.
    Game.LockInputAtStart = useMultiKbmHooks;
    // Keep UseOpenXinput=false during SetupScreen (avoids 32-slot UI bug), then enable it for launch
    // because ProtoInputHooks64's xinput1_4 hook returns ERROR_DEVICE_NOT_CONNECTED for idx >= 2 otherwise.
    Game.ProtoInput.UseOpenXinput = true;

    Context.Log("Dirt Town: multiKbm=" + useMultiKbmHooks + ", UseOpenXinput=true");
  }

  // The mouse can click in a controller player's window (to paste a join link, for example), and the game would then trap
  // the cursor there. Don't let those windows confine it.
  Game.ProtoInput.ClipCursorHook = !useMultiKbmHooks && !usesKeyboardOrMouse(Player);

  var instFolder = Context.GetFolder(Nucleus.Folder.InstancedGameFolder);
  var shimDllSource = Context.ScriptFolder + "\\shim\\steam_api64.dll";
  var instSteamDll = instFolder + "\\steam_api64.dll";
  var instGoldbergDll = instFolder + "\\goldberg_api64.dll";

  var useLocalSteamP1 = (Context.PlayerID === 0 && Context.Options["p1_real_steam"] !== "No (Isolated Player1)");
  var localProfile = useLocalSteamP1 ? resolveLocalSteamProfile() : null;

  var steamId = Context.PlayerSteamID;
  if (localProfile && localProfile.steamId) {
    steamId = localProfile.steamId;
    var gbSettingsDir = Context.EnvironmentPlayer + "\\AppData\\Roaming\\Goldberg SteamEmu Saves\\settings";
    System.IO.Directory.CreateDirectory(gbSettingsDir);
    System.IO.File.WriteAllText(gbSettingsDir + "\\user_steam_id.txt", steamId);
    if (localProfile.personaName) {
      System.IO.File.WriteAllText(gbSettingsDir + "\\account_name.txt", localProfile.personaName);
    }
    Context.Log("Dirt Town: Player 1 mapped to local Steam profile '" + (localProfile.personaName || "Player1") + "' (" + steamId + ")");
  } else if (!steamId || steamId === "0") {
    var fallbackIds = [
      "76561198000000001",
      "76561198000000002",
      "76561198000000003",
      "76561198000000004"
    ];
    steamId = fallbackIds[Context.PlayerID % fallbackIds.length];
  }

  // Wrap Nucleus's bundled Goldberg DLL as goldberg_api64.dll and install our v1.59 shim as steam_api64.dll.
  if (System.IO.File.Exists(shimDllSource)) {
    var origGoldberg = Context.NucleusFolder + "\\utils\\GoldbergEmu\\steam_api64.dll";
    if (!System.IO.File.Exists(instGoldbergDll)) {
      if (System.IO.File.Exists(instSteamDll) && new System.IO.FileInfo(instSteamDll).Length > 500000) {
        System.IO.File.Copy(instSteamDll, instGoldbergDll, true);
      } else if (System.IO.File.Exists(origGoldberg)) {
        System.IO.File.Copy(origGoldberg, instGoldbergDll, true);
      }
    }
    if (System.IO.File.Exists(instGoldbergDll)) {
      System.IO.File.Copy(shimDllSource, instSteamDll, true);
      Context.Log("Dirt Town: Installed Steamworks v1.59 Goldberg shim for " + Context.Nickname + " (" + steamId + ")");
    } else {
      Context.Log("WARNING: Could not locate Goldberg DLL for " + instGoldbergDll);
    }
  } else {
    Context.Log("WARNING: Missing shim DLL at " + shimDllSource);
  }

  // Ensure steam_appid.txt is inside settings\ (not root), so dirttown.exe uses %APPDATA%\Dirt Town\<AccountID>\.
  var rootAppId = instFolder + "\\steam_appid.txt";
  if (System.IO.File.Exists(rootAppId)) {
    System.IO.File.Delete(rootAppId);
  }
  var settingsDir = instFolder + "\\settings";
  System.IO.Directory.CreateDirectory(settingsDir);
  System.IO.File.WriteAllText(settingsDir + "\\steam_appid.txt", "5275590");

  // Configure windowed resolution & split-screen settings in %APPDATA%\Dirt Town\<AccountID>\settings.machine.toml
  var accountId = steamId64ToAccountId(steamId);
  var envPlayer = String(Context.EnvironmentPlayer || "").replace(/[\\/]+$/, "");
  var dataHome = envPlayer + "\\AppData\\Roaming\\Dirt Town\\" + accountId;
  System.IO.Directory.CreateDirectory(dataHome);

  var junctionMarker = dataHome + "\\.junction_target.txt";
  var realUserRoot = String(Context.NucleusEnvironmentRoot || Context.NucleusUserRoot || "").replace(/[\\/]+$/, "");
  if (localProfile && localProfile.steamId && realUserRoot) {
    var realDataHome = realUserRoot + "\\AppData\\Roaming\\Dirt Town\\" + accountId;
    System.IO.Directory.CreateDirectory(realDataHome);
    System.IO.File.WriteAllText(junctionMarker, realDataHome);
    Context.Log("Dirt Town: Linked Player 1 save folders -> " + realDataHome);
  } else if (System.IO.File.Exists(junctionMarker)) {
    System.IO.File.Delete(junctionMarker);
  }

  var settingsPath = dataHome + "\\settings.machine.toml";
  var lines = [];
  if (System.IO.File.Exists(settingsPath)) {
    var existing = System.IO.File.ReadAllText(settingsPath);
    lines = existing.replace(/\r\n/g, "\n").split("\n");
    while (lines.length > 0 && lines[lines.length - 1] === "") {
      lines.pop();
    }
  }

  lines = upsertTopLevelTomlKey(lines, "width", String(Context.Width));
  lines = upsertTopLevelTomlKey(lines, "height", String(Context.Height));
  lines = upsertTopLevelTomlKey(lines, "fullscreen", "false");

  var optGraphics = Context.Options["graphics"];
  if (optGraphics && optGraphics !== "keep") {
    lines = upsertTopLevelTomlKey(lines, "graphics", '"' + optGraphics + '"');
  }

  var optRenderScale = Context.Options["render_scale"];
  if (optRenderScale && optRenderScale !== "keep") {
    lines = upsertTopLevelTomlKey(lines, "render_scale", String(optRenderScale));
  }

  if (Context.Options["debug_overlay"] !== "Keep") {
    lines = upsertTopLevelTomlKey(lines, "debug_overlay", "false");
  }

  var optMuteExtra = Context.Options["mute_extra"];
  if (Context.PlayerID > 0) {
    if (optMuteExtra === "Yes") {
      lines = upsertTopLevelTomlKey(lines, "volume", "0.000");
    } else {
      for (var vIdx = 0; vIdx < lines.length; vIdx++) {
        if (/^\s*volume\s*=\s*0(?:\.0+)?\s*$/.test(lines[vIdx])) {
          lines[vIdx] = "volume = 0.700";
          break;
        }
      }
    }
  }

  Context.WriteTextFile(settingsPath, lines);
  Context.Log("Dirt Town: Wrote " + settingsPath + " (" + Context.Width + "x" + Context.Height + ", fullscreen=false)");
};
