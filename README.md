# desktop

Leven Desktop, running over KWin.

![Desktop](docs/screenshot.png)

![Menu](docs/menu.png)

![Settings](docs/settings.png)

| Folder | Contents |
|---|---|
| `shell/` | panel, menu, side panel, notifications, widgets |
| `decoration/` | window frames |
| `lockscreen/` | lock screen |
| `greeter/` | sign-in |
| `authprompt/` | administrator password |
| `session/` | session start |
| `settings/` | Settings |

Specifications: [2](https://github.com/Leven-OS/docs/blob/main/docs/specification/02-behaviour.md), 10, 19, 21, 26. Depends on `design` and `platform`.

Part of [Leven OS](https://github.com/Leven-OS). GPL-3.0-or-later.

## Install
Ubuntu 26.04. Download `leven-desktop` from [Releases](https://github.com/Leven-OS/desktop/releases) and `leven-design` from [design](https://github.com/Leven-OS/design/releases), then:

```bash
sudo apt install ./leven-design_*.deb ./leven-desktop_*.deb
```
