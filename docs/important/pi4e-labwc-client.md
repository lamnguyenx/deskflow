# pi4e (labwc) Deskflow client

**Status:** Local fork deployment; connected to the Mac server with the
native wlroots backend on 2026-12-25. Slot return hotkeys
(`Super+Ctrl+1…4` → Mac displays 1–4 via `CSW1`), server hotkey
`Cmd+Ctrl+0` → pi4e, the `Cmd+Ctrl+⌫` escape hatch, and the Wayland
keyboard-source strip were added and verified live later on 2026-12-25.

pi4e (`rpi4-sap`, Raspberry Pi 4 Model B, Debian 13 trixie aarch64, ssh
alias `pi4e` at `192.168.100.2`, Tailscale `100.101.105.61`) runs labwc
0.9.7 under LightDM. It joins the Mac server as screen `pi4e`, immediately
right of the Mac. For the shared wlroots limits (still no clipboard) and
the Mac server procedure, see the
[jackal Wayfire client guide](jackal-wayfire-client.md); this page only
records what differs on pi4e. Return hotkeys and the strip are pi4e-only
for now — see the
[2026-12-25 slot-return record](../plans/2026/12/25/2026-12-25-pi4e-slot-return-strip-escape-hatch.md).

## Topology

```text
Mac (server, Deskflow Dev.app, *:24800)
  |-- pp / VTCC-TULM7      X11 client
  |-- jackal               Wayfire/wlroots client, above the Mac
  `-- pi4e                 labwc/wlroots client, right of the Mac
```

Server grid slots: `screens\3=jackal`, `screens\7=VTCC-TULM7`,
`screens\8=lamnt45s-MacBook-Pro.local`, `screens\9=pi4e`. The generated
`deskflow-server.conf` links `lamnt45s-MacBook-Pro.local: right = pi4e`.

## Paths

| What | Where |
| --- | --- |
| Source (wlroots branch, from `git archive`) | `~/git4/deskflow-wlr`, `master-lamnt45-02-wlroots` |
| Running binary | `~/git4/deskflow-wlr/build/bin/deskflow-core` |
| Client config | `~/.config/Deskflow/Deskflow.conf` (`computerName=pi4e`) |
| Keyboard strip | `~/.local/bin/deskflow-keyboard-strip-wlr` (+ `deskflow-switch-wlr` wrapper; source in hacker-workspace-automator `tools/`) |
| Start script | `~/bin/deskflow-start` |
| Shell shortcut | `start_deskflow` in `~/.bashrc` → `~/bin/deskflow-start` |
| Client log | `~/deskflow.log` |
| labwc autostart | `~/.config/labwc/autostart` → `~/bin/deskflow-start` |

## Build on pi4e

Unlike jackal, pi4e has passwordless sudo, so build dependencies come
from apt instead of the user-local `~/opt/deskflow-deps` extraction:

```bash
sudo DEBIAN_FRONTEND=noninteractive apt-get install -y \
  cmake qt6-base-dev qt6-tools-dev qt6-wayland libxcb-cursor0 \
  libx11-dev libxext-dev libxi-dev libxtst-dev libxinerama-dev \
  libxrandr-dev libxkbfile-dev libwayland-dev libxkbcommon-dev \
  wayland-protocols libssl-dev libei-dev libportal-dev libxkbregistry-dev

cd ~/git4/deskflow-wlr
cmake -S . -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTS=OFF -DBUILD_INSTALLER=OFF \
  -DCMAKE_INSTALL_PREFIX=$HOME/.local
cmake --build build -j3   # -j4 risks OOM in the Pi's ~1.3 GB available RAM
```

Configure must print `-- wlroots backend: ON`. Verify with
`QT_QPA_PLATFORM=offscreen build/bin/deskflow-core --version`.

`qt6-wayland` is required at runtime, not just build time: without the
Qt Wayland platform plugin the core exits with `Could not find the Qt
platform plugin "wayland"` before it can start.

## Start script requirements

`~/bin/deskflow-start` finds the `wayland-*` socket under
`/run/user/$UID`, exports both `WAYLAND_DISPLAY` **and**
`XDG_SESSION_TYPE=wayland`, kills any old client, and starts the core
detached with `nohup` into `~/deskflow.log`.

`XDG_SESSION_TYPE` is load-bearing: over SSH it is unset, and
`deskflow::platform::isWayland()` checks only that variable, so without
it the client selects the X11 backend and loops on
`secondary computer unavailable: unable to open x11 display`. (In the
labwc autostart the session already provides it.)

## Client config

Same shape as jackal's, with `computerName=pi4e` and
`remoteHost=100.75.125.118:24800` (the Mac's Tailscale IP; `tlsEnabled=false`),
plus, since 2026-12-25, `[core]` enter/exit commands that drive the strip:

```ini
enableEnterCommand=true
enterCommand=/home/lamnt45/.local/bin/deskflow-switch-wlr enter
enableExitCommand=true
exitCommand=/home/lamnt45/.local/bin/deskflow-switch-wlr exit
```

Shortcuts on this setup: Mac `Cmd+Ctrl+0` → pi4e (server hotkey);
on pi4e `Super+Ctrl+1…4` → Mac display N (`CSW1` slot; server first,
then client — an old server drops unknown `CSW1`); `Cmd+Ctrl+⌫` from
anywhere → Mac (server escape hatch). Full design, trials, and the
strip's signal-mask gotcha are in the
[slot-return session record](../plans/2026/12/25/2026-12-25-pi4e-slot-return-strip-escape-hatch.md).

## Verification

```bash
# on pi4e
pgrep -af '[d]eskflow-core client'
grep -E 'using wlroots|local layouts|remote layouts' ~/deskflow.log

# on the Mac
lsof -nP -iTCP:24800 -sTCP:ESTABLISHED
```

A healthy client logs `using wlroots for wayland`, `started client`, then
`local layouts: en` / `remote layouts: en`, and the Mac shows an
ESTABLISHED socket from `100.101.105.61`.

## Troubleshooting

| Symptom | Cause / fix |
| --- | --- |
| `detected X11 platform`, looping on `unable to open x11 display` | `XDG_SESSION_TYPE` unset (SSH start). The start script exports it; check it is still there. |
| `Could not find the Qt platform plugin "wayland"` | `qt6-wayland` not installed. |
| `server refused client with name "pi4e"` | `pi4e` missing from the server grid. Add `screens\9\name=pi4e` plus a `[computer_pi4e]` section while the GUI is stopped, then relaunch. |
| Strip stays visible after returning to the Mac | Daemon inherited the core's blocked SIGTERM mask (`SigBlk` in `/proc/<pid>/status`); rebuild with the unblock fix and `SIGKILL` the stale daemon. See the session record, trial 6. |
| `Super+Ctrl+N` types into the Pi app instead of returning | Client not rebuilt/restarted after the interception change, or an old server dropped `CSW1`. Log should show `client hotkey requested switch to primary computer display N`. |

## References

- [2026-12-25 session record](../plans/2026/12/25/2026-12-25-pi4e-joins-deskflow-server.md)
- [2026-12-25 slot-return/strip/escape-hatch record](../plans/2026/12/25/2026-12-25-pi4e-slot-return-strip-escape-hatch.md)
- [Jackal Wayfire client guide](jackal-wayfire-client.md)
