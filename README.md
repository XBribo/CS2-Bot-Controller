<div align="center">

# BotController

**Make Bot Mimic Again**

<p>
  <a href="https://github.com/XBribo/CS2-Bot-Controller/releases/latest"><img src="https://img.shields.io/github/v/release/XBribo/CS2-Bot-Controller?style=flat-square" alt="Release"></a>
  <a href="https://github.com/XBribo/CS2-Bot-Controller/releases/latest"><img src="https://img.shields.io/badge/platforms-Windows%20%7C%20Linux-0078D4?style=flat-square" alt="Platforms"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-AGPL--3.0-blue?style=flat-square" alt="License"></a>
</p>

[Docs](https://xbribo.github.io/docs/controller/) · [Plugin API](https://xbribo.github.io/docs/controller/#plugin-integration) · [Quick Start](#quick-start) · [Commands](#commands) · [Record and Replay](#record-and-replay)

</div>

Replay player movement on CS2 bots, lock their aim or weapons, pause their AI, and set buy plans.

<details>
<summary>Signature Status</summary>

[![Signature Status](https://raw.githubusercontent.com/XBribo/cs2-bot-signatures/main/.github/docs/summary.svg)](https://github.com/XBribo/cs2-bot-signatures)

</details>

## Quick Start

1. Install Metamod:Source and either CounterStrikeSharp (CSS) or SwiftlyS2 (SW2).
2. Download the Metamod package for your OS and the CSS or SW2 package for your framework from [Releases](https://github.com/XBribo/CS2-Bot-Controller/releases/latest).
3. Copy both `addons/` folders into `game/csgo/` and restart the server.
4. Run `bc_status` to check bot locks and replay status.

## Commands

Use player slots (`0–63`). For weapon locks, `slot1` through `slot5` are weapon slots.

| Command | Description |
| --- | --- |
| `bc_status` | Show bot locks and replay status |
| `bc_lock <all\|aim\|weapon> <slot> [slot1..slot5]` | Pause bot AI, lock aim, or lock weapon selection |
| `bc_unlock <all\|aim\|weapon> <slot>` | Remove a shared lock |
| `bc_unlock_all <all\|aim\|weapon>` | Remove shared locks of one kind from all bots |
| `bc_buy <slot> <alias> [alias...]` | Set a per-round buy plan |
| `bc_buy_skip <slot>` | Skip buying each round |
| `bc_unbuy <slot>` | Remove a shared buy plan |
| `bc_unbuy_all` | Remove all shared buy plans |
| `bc_profile <slot>` | Show profile and weapon preferences |

## Record and Replay

Use `!replay` in chat to list bots. To record a route and replay it on slot 1:

```text
!record route
!stoprecord
!replay 1 route
!stopreplay 1
```

Omit the recording name to use your SteamID. Record and replay at the same tickrate.

## Credits

Created by [XBribo](https://github.com/XBribo), with thanks to [un1](https://github.com/unicbm), [御坂17032号](https://github.com/Misaka17032), [Miksen](https://github.com/mrc4tt), [nicedayzhu](https://github.com/nicedayzhu), and all contributors.

[![BotController contributors](https://contrib.rocks/image?repo=XBribo/CS2-Bot-Controller)](https://github.com/XBribo/CS2-Bot-Controller/graphs/contributors)

## License

[GNU Affero General Public License v3.0](LICENSE).
