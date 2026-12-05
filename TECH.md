# BotController Developer Guide

CounterStrikeSharp and SwiftlyS2 expose the same `botcontroller:api` interface. For installation and commands, see the [README](README.md).

## Plugin integration

Reference the matching `BotControllerApi.dll`. Use the server's copy at runtime:

```xml
<Reference Include="BotControllerApi">
  <HintPath>libs/BotControllerApi.dll</HintPath>
  <Private>false</Private>
</Reference>
```

### CounterStrikeSharp

Contract: `addons/counterstrikesharp/shared/BotControllerApi/BotControllerApi.dll`.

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

Use player slots (0–63), not user IDs. See [`IBotControllerApi`](csharp/BotControllerApi/IBotControllerApi.cs) for methods and [Types.cs](csharp/BotControllerApi/Types.cs) for shared types.

| Call | Behavior |
| --- | --- |
| `Lock`, `GetWeaponLock` | `Aim` freezes aim; `All` pauses AI, not physics. Use `LockTarget.Slot1` through `Slot5` for weapon locks. |
| `InjectUsercmd` | Uses engine `IN_*` button masks. Zero duration means one command. Returns a positive token or `-1` on failure. |
| `StartUsercmdMovement`, `StartUsercmdSuppression` | Return tokens for cancellation. Movement is clamped to `[-1, 1]`. |
| `BuyPlanItemCount` | Returns `-1` for no plan, `0` to skip buying, or the item count. |
| `GetVoiceStatus` | Send encoded Opus frames only when the status is `0`. |

Replay clears injected controls and rejects new ones.

### Record and replay

Register the pawn with `SetReplayPawn` first. Each frame is one completed command.

| Call | Behavior |
| --- | --- |
| `StartRecord(slot)` | Record until stopped. |
| `StartRecord(slot, RecordStart.KeepLast(n))` | Keep the last `n` frames. Stopping discards the buffer. |
| `StartRecord(slot, RecordStart.StopAfter(n))` | Stop at `n` frames and keep the clip. |
| `StartRecord(slot, RecordStart.FromBuffer(n))` | Switch to normal recording, keeping up to `n` buffered frames. |

`GetClip(slot)` copies all completed frames; `GetClip(slot, n)` copies up to the last `n`. Neither stops recording. Both return `null` if no frame is complete.

To replay, register the target pawn, call `LoadReplay(target, clip)`, then `StartReplay(target)`. Use the recording's tickrate.

## Build from source

Run `git submodule update --init --recursive`. On Windows, run `./build.ps1 -Windows` or `./build.ps1 -Linux` (WSL). The C# providers require .NET 10; use `-SkipCsharp` for a native-only build. Packages are in `dist/`.
