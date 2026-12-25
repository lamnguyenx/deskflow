# pi4e as a third Deskflow client (labwc/wlroots)

**Date:** 2026-12-25
**Status:** Implemented, built, deployed and connected. The client runs
the native wlroots backend under labwc and holds an ESTABLISHED socket to
the Mac server. Clipboard and the `Super+Ctrl` return hotkeys are not
available on this backend (same wlroots code as jackal; both features
are X11-only). Physical cursor crossing onto pi4e's screen is still to be
confirmed at the desk.
**Code changes:** none. The client was built from the existing
`master-lamnt45-02-wlroots` branch (tip `5a4dc56db` at the time of the
build) transferred with `git archive`. This session's repo changes are
docs only: this record, the
[pi4e client guide](../../../important/pi4e-labwc-client.md), and
[Readme](../../../Readme.md) links. The Mac server remains on
`master-lamnt45-02`.

## Problem

The request was: "`ssh db` joined our deskflow server — now `ssh pi4e` →
I want this to join too." A follow-up asked that pi4e also get the
`start_deskflow` shell shortcut that pp has, so the client can be
restarted from any SSH shell the same way.

## First finding: db never joined

Before copying "the db setup" to pi4e, db was inspected as the supposed
template. It has no setup to copy:

- `ssh db` is `kalama` (Tailscale name `devboard`, `100.106.55.86`),
  Ubuntu 22.04 aarch64 with a root Weston session. There is no Deskflow
  binary, config (`~/.config/Deskflow/`), start script, systemd unit, or
  log anywhere under its home, and its shell history contains no
  deskflow invocation.
- The Mac server config and every `Deskflow.conf` backup
  (`20261116-*`, `20261124-*`) contain only `VTCC-TULM7` and `jackal` as
  client screens — never db/kalama/devboard under any name.
- The one ESTABLISHED client socket on the Mac at the start of the
  session (`100.118.47.39`) is jackal, not db.

Only pp and jackal have ever joined this server. The work therefore
followed the documented jackal deployment as the template instead, and
the db discrepancy was reported back to the user (unresolved: no record
of db joining exists in either repo's docs or in the server backups).

## Environment

| Host | Role | Details |
| --- | --- | --- |
| Mac (`lamnt45s-MacBook-Pro.local`) | server | `/Applications/Deskflow Dev.app` → `build-mac2/bin/Deskflow.app`; `*:24800`, Tailscale `100.75.125.118` |
| pp (`VTCC-TULM7`) | client, X11 | left of the Mac |
| jackal (`jk`) | client, Wayfire/wlroots | above the Mac (`screens\3`) |
| pi4e (`rpi4-sap`) | client, labwc/wlroots | Raspberry Pi 4 Model B Rev 1.1, Debian 13 (trixie) aarch64, kernel `6.18.34+rpt-rpi-v8`; labwc 0.9.7 (+xwayland) under LightDM; LAN `192.168.100.2`, Tailscale `100.101.105.61`; passwordless sudo; one display on HDMI-A-2 |

pi4e differs from jackal in ways that simplified the setup: it has
passwordless sudo, so dependencies come from apt rather than the
user-local `~/opt/deskflow-deps` extraction jackal needed, and labwc is
a wlroots compositor exposing the virtual-pointer/virtual-keyboard
protocols the wlroots backend requires (no Wayfire-style output-gap
surgery was needed for the single connected output).

## What was done

On pi4e:

1. Installed build dependencies with apt: `cmake qt6-base-dev
   qt6-tools-dev qt6-wayland libxcb-cursor0` and the X11/Wayland/OpenSSL
   `-dev` packages (`libx11-dev libxext-dev libxi-dev libxtst-dev
   libxinerama-dev libxrandr-dev libxkbfile-dev libwayland-dev
   libxkbcommon-dev wayland-protocols libssl-dev libei-dev libportal-dev
   libxkbregistry-dev`).
2. Copied the source with `git archive master-lamnt45-02-wlroots` from
   the Mac checkout into `~/git4/deskflow-wlr` (same path jackal uses),
   configured with Ninja/Release/`BUILD_TESTS=OFF`/`BUILD_INSTALLER=OFF`
   — configure printed `-- wlroots backend: ON` — and built with `-j3`.
   `build/bin/deskflow-core --version` reports `v1.27.0, protocol v1.8`,
   matching the server.
3. Wrote `~/.config/Deskflow/Deskflow.conf` mirroring jackal's:
   `computerName=pi4e`, `remoteHost=100.75.125.118:24800`,
   `yScrollScale=0.1`, `[security] tlsEnabled=false`.
4. Wrote `~/bin/deskflow-start`: locate the `wayland-*` socket under
   `/run/user/$UID`, export `WAYLAND_DISPLAY` and
   `XDG_SESSION_TYPE=wayland`, `pkill` any old client, start
   `deskflow-core client` detached via `nohup` into `~/deskflow.log`.
   Added `~/.config/labwc/autostart` invoking the script at login.
5. Added the `start_deskflow` shell function to `~/.bashrc` delegating
   to the script (jackal's form; pp's version inlines X11 env vars and
   cannot be copied to a Wayland host).

On the Mac server (following the
[jackal guide](../../../important/jackal-wayfire-client.md) procedure):

6. Backed up `~/Library/Deskflow/Deskflow.conf` to
   `Deskflow.conf.bak.20261225-082716`, stopped the GUI and core
   (`pkill -9 -x Deskflow`, `pkill -9 -x deskflow-core`), set
   `screens\9\name=pi4e`, and added a `[computer_pi4e]` section copied
   from jackal's defaults. Relaunched the GUI from
   `/Applications/Deskflow Dev.app`; the regenerated
   `deskflow-server.conf` now links Mac `right = pi4e` and
   `pi4e: left = lamnt45s-MacBook-Pro.local`. jackal reconnected by
   itself within seconds.

## Trials and errors

1. **The agent's sandbox blocked SSH and process listing.** `ssh db`
   failed with `Operation not permitted`, and `pgrep` on the Mac
   returned `sysmon request failed`. Escalated (unsandboxed) shell
   calls worked for both. Lesson: probe remote hosts and Mac process
   state from the start with the escalated path; on the Mac, `lsof` was
   the reliable way to identify the listener and its peers.
2. **`open -a "Deskflow Dev"` failed** with `Unable to find application
   named 'Deskflow Dev'`, even though `/Applications/Deskflow Dev.app`
   exists as the documented symlink. Opening the bundle by path
   (`open "/Applications/Deskflow Dev.app"`) worked. Lesson: the app
   bundle's registered name is not the symlink's display name; launch
   by path.
3. **Qt Wayland platform plugin missing (runtime).** First start died
   with `Could not find the Qt platform plugin "wayland"`. The
   wlroots backend is Deskflow's own Wayland code, but the
   `QGuiApplication` underneath still needs a platform plugin.
   `apt-get install qt6-wayland libxcb-cursor0` fixed it
   (`libqwayland-generic.so` appeared). Debian splits this plugin into
   its own package; jackal's Ubuntu image already had it.
4. **X11 fallback loop despite a valid Wayland socket.** With
   `WAYLAND_DISPLAY=wayland-0` exported, the client still logged
   `detected X11 platform` and looped on
   `secondary computer unavailable: unable to open x11 display`. Cause:
   `deskflow::platform::isWayland()` (`PlatformInfo.h`) checks only
   `XDG_SESSION_TYPE == "wayland"`, which SSH sessions don't set. The
   jackal guide's phrase "exports the Wayland session variables"
   (plural) was the hint. Exporting `XDG_SESSION_TYPE=wayland` in the
   start script switched it to `using wlroots for wayland`. Inside the
   labwc autostart the session already provides the variable, so this
   only bites SSH-started clients.
5. **Harmless `bind [127.0.0.1]:9125: Address already in use` warnings**
   on every `ssh pi4e`: the alias's `LocalForward` collides with an
   already-open forwarding session. SSH still works; noted so it isn't
   mistaken for a Deskflow fault.
6. **Pi 4 memory headroom.** pi4e had ~1.3 GB available RAM while the
   desktop ran, so the build used `-j3` instead of jackal's
   `-j$(nproc)`. It completed without OOM.

## Lessons learnt

- Verify the presumed template before copying it: db turned out never
  to have joined, and the real template was jackal's documented setup.
  Server config backups are a reliable history of which screens have
  ever existed.
- `isWayland()` is an `XDG_SESSION_TYPE` check, nothing else. Any
  headless/SSH launch of a Wayland client must export it alongside
  `WAYLAND_DISPLAY` and `XDG_RUNTIME_DIR`, or the client silently picks
  the X11 backend and loops.
- `qt6-wayland` is a runtime dependency of the core binary on Debian,
  separate from build dependencies; `-- wlroots backend: ON` at
  configure time says nothing about the Qt platform plugin.
- Passwordless sudo changes the dependency strategy entirely: apt
  system packages on pi4e versus jackal's user-local `dpkg -x`
  extraction and `.pc` prefix surgery.
- Launch helpers should delegate: pp's `start_deskflow` inlines X11
  env and a hardcoded build path, while jackal's and now pi4e's call a
  single start script that owns the environment. The function is then
  identical across hosts even when the backends differ.
- The Mac GUI must be stopped before editing `Deskflow.conf`, and it
  regenerates `deskflow-server.conf` from the grid on start — never
  hand-edit the generated file. Clients reconnect on their own after
  the restart.

## Verification

On pi4e, after `start_deskflow`:

```text
INFO: using wlroots for wayland
INFO: started client
INFO: local layouts: en
INFO: remote layouts: en
```

On the Mac:

```text
deskflow- 29664 TCP 100.75.125.118:24800->100.101.105.61:60800 (ESTABLISHED)
deskflow- 29664 TCP 100.75.125.118:24800->100.118.47.39:41434 (ESTABLISHED)   (jackal)
```

Running `start_deskflow` a second time restarted the client (new PID)
and it reconnected (new source port), confirming the shortcut works
end to end.

## Unverified

- Physical cursor entry/exit at pi4e's screen edges, and keyboard flow
  — needs someone at the desk; the connection and backend selection
  are verified, the geometry is not. pi4e has a single connected output
  (HDMI-A-2), so no multi-output edge gap is expected.
- Clipboard transfer (no clipboard lines in pi4e's log; the wlroots
  backend provides none on jackal either).
- labwc autostart on next graphical login (script start is verified;
  the login path is not yet exercised).
- What `ssh db` joining meant — no trace was found on db, on the
  server, or in either repo's docs.

## References

- [Pi4e labwc client guide](../../../important/pi4e-labwc-client.md)
- [Jackal Wayfire client guide](../../../important/jackal-wayfire-client.md)
- [2026-11-24 jackal session record](../../../11/24/2026-11-24-jackal-wayfire-client.md)
- [Deskflow Readme](../../../Readme.md)
