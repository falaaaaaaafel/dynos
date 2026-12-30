# The apps of dynOS

| Folder | App | What it is |
|---|---|---|
| `common` | | `Desk`: colours, physics and window actions of the desktop, for all of them |
| `sigma` | Sigma | calculator |
| `vault` | Vault | files |
| `quantum` | Quantum | terminal |

An app has `main.cpp`, `qml/Main.qml` (an `AppWindow`), one view that does not know its window, `org.dynos.NAME.desktop`,
`org.dynos.NAME.svg` (made by `icon.py`) and `tests/`. Its QML is installed to `/usr/share/dynos/apps/NAME` and takes the
shared parts from `../../shell/kit`, `look` and `physics`. `dynos-NAME --qml FOLDER --check` starts it, looks for mistakes
in the QML and ends.
