# BotController Developer Guide

CounterStrikeSharp and SwiftlyS2 plugins share the `botcontroller:api` interface. See the [README](README.md) for installation and server commands.

## Plugin integration

Reference `BotControllerApi.dll` from the same release as the native plugin and provider. Set `Private` to `false` so your plugin uses the server's copy.

```xml
<Reference Include="BotControllerApi">
  <HintPath>libs/BotControllerApi.dll</HintPath>
  <Private>false</Private>
</Reference>
```

### CounterStrikeSharp

Contract: `addons/counterstrikesharp/shared/BotControllerApi/BotControllerApi.dll`.

In your `BasePlugin`:

```csharp
using System.Collections.Generic;
using BotControllerApi;
using CounterStrikeSharp.API.Core.Capabilities;

private static readonly PluginCapability<IBotControllerApi> Bots = new("botcontroller:api");
private IBotControllerApi? _bots;

public override void OnAllPluginsLoaded(bool hotReload)
{
    try { _bots = Bots.Get(); }
    catch (KeyNotFoundException) { _bots = null; }
}
```

### SwiftlyS2

Contract: `addons/swiftlys2/plugins/BotControllerImplSW2/resources/exports/BotControllerApi.dll`.

In your SwiftlyS2 plugin:

```csharp
using BotControllerApi;
using SwiftlyS2.Shared;

private IBotControllerApi? _bots;

public override void UseSharedInterface(IInterfaceManager interfaceManager)
{
    _bots = interfaceManager.TryGetSharedInterface<IBotControllerApi>(
        "botcontroller:api", out var api) ? api : null;
}
```

Check `_bots` before use and release it on provider unload.

## API reference

[`IBotControllerApi`](csharp/BotControllerApi/IBotControllerApi.cs) defines the methods; [Types.cs](csharp/BotControllerApi/Types.cs) defines the shared types. Slots are player slots (0–63), not user IDs.

- **Locks:** `Aim` freezes aim; `All` pauses bot AI, not physics. For a weapon lock, pass a `LockTarget` (`Slot1`–`Slot5`) and query it with `GetWeaponLock`.
- **Input:** Button masks use engine `IN_*` values. `InjectUsercmd` returns a positive token or `-1` on failure. A zero duration presses for one command. Persistent movement and suppression use cancellation tokens; movement is clamped to `[-1, 1]`. Replay clears injected controls and rejects new ones.
- **Buy plans:** `BuyPlanItemCount` returns `-1` for no plan, `0` to skip buying, or the number of items.
- **Voice:** Send encoded Opus frames only when `GetVoiceStatus()` returns `0`.

### Record and replay

Register the pawn with `SetReplayPawn` first. Each frame is one completed command.

| Start | Behavior |
| --- | --- |
| `StartRecord(slot)` | Record until stopped. |
| `StartRecord(slot, RecordStart.KeepLast(n))` | Keep the latest `n` frames. Stopping discards the window. |
| `StartRecord(slot, RecordStart.StopAfter(n))` | Stop after `n` frames and keep the recording. |
| `StartRecord(slot, RecordStart.FromBuffer(n))` | Continue an active window as a normal recording with up to `n` prior frames. |

`GetClip(slot, n)` copies the latest frames without stopping. Omit `n` for all frames. No frames returns `null`. Register the target pawn, then call `LoadReplay(target, clip)` and `StartReplay(target)`. Use the same tickrate.

**Upgrade:** Rebuild callers and deploy matching native and managed binaries together. C# `StartRecord(slot)` still works; the native signature changed. Use `GetClip` and `LoadReplay(slot, clip)` for recordings, and `GetVoiceStatus() == 0` for voice availability.

## Build from source

Initialize submodules with `git submodule update --init --recursive`. On Windows, use `./build.ps1 -Windows` or `./build.ps1 -Linux` (WSL). Both build the C# providers with .NET 10; add `-SkipCsharp` for a native-only build. Packages are in `dist/windows/`, `dist/linux/`, `dist/CounterStrikeSharp/` and `dist/SwiftlyS2/`.
