# pi4e slot return, Wayland keyboard strip, and the Cmd+Ctrl+Backspace escape hatch

**Date:** 2026-12-25
**Status:** Implemented, built, signed, deployed and verified live:
`Cmd+Ctrl+0` Mac→pi4e, pi4e `Cmd+Ctrl+1…4`→Mac screens 1–4, the pi4e
Wayland keyboard-source strip (enter/exit hooks), and the
`Cmd+Ctrl+⌫` escape hatch back to the Mac — all pressed and confirmed at
the desk on 2026-12-25.
**Code changes (this fork):** `src/lib/deskflow/ProtocolTypes.{h,cpp}`
(new `CSW1` message), `src/lib/client/ServerProxy.{h,cpp}`
(slot-aware `switchToPrimary(int)`), `src/lib/client/Client.cpp`
(platform-neutral hotkey registration, slot-aware handler),
`src/lib/server/ClientProxy1_4.cpp` (`CSW1` parse),
`src/lib/server/Server.{h,cpp}` (slot warp on macOS), and a wire-format
case in `src/unittests/client/ServerProxyTests.*`.
**Same patches, other trees:** the pi4e source snapshot
(`~/git4/deskflow-wlr` on the Pi, no `.git`) received the identical
shared-file patches plus `WlrComputer` key-swallow overrides — applied
there by an asserted patch script, built with Ninja, restarted via
`~/bin/deskflow-start`. The strip binary, its wrapper, and the
layer-shell XML live in hacker-workspace-automator (`tools/`); that
repo's plan doc cross-links here. Live config edited on the Mac:
`~/Library/Deskflow/Deskflow.conf` `[internalConfig]` hotkeys 2 and 3
(backups `Deskflow.conf.bak.*` beside it).

## Problem

Existing behaviour, found by inspection before touching anything:

- Mac `Cmd+Ctrl+1…4` are **HWA cursor warps** (hacker-workspace-automator
  `hotkeys.yaml` `cursorSlots:`), not Deskflow. `Cmd+Ctrl+Alt+0…9` move
  windows. `Cmd+Ctrl+0` was unclaimed.
- ``Cmd+Ctrl+` `` → pp is a **Deskflow server hotkey** stored in
  `Deskflow.conf` `[internalConfig]` (`keystroke(Control+Alt+`)`) and
  regenerated into `deskflow-server.conf` as `switchToScreen(VTCC-TULM7)`.
  Internal `Control+Alt` is physical `Cmd+Ctrl` on macOS.
- pp→Mac return is a **client-side fork patch**: on X11 only
  (`#if WINAPI_XWINDOWS`), the client grabs `Super+Ctrl+1…4` and sends the
  parameterless `CSWP`; the server jumps to primary at the *saved* jump
  position. All four keys identical.
- pi4e (wlroots/labwc client) had **none of it**: the `#if` compiled the
  registration out, and `WlrComputer` only consulted its hotkey table on
  the local-capture path (`onKeyboardKey`), never for keys forwarded from
  the server.

Request: `Cmd+Ctrl+0` Mac→pi4e, and — bidirectionally — pi4e
`Cmd+Ctrl+1` should put the cursor on **Mac screen 1** (not merely
"back to the Mac somewhere"). Plus pp-parity keyboard-source strip on
pi4e, plus an escape hatch (`Cmd+Ctrl+⌫` → Mac) for when a client stops
releasing the keyboard.

## Design

### Slot return: `CSW1` (protocol addition, backwards compatible)

Bare `CSWP` carries no target, and the wire is a byte stream: a server
that expects an extra byte after `CSWP` could not tell whether an old
client sent one. So the slot form is a **new message code** instead of a
`CSWP` parameter:

- `kMsgCSwitchToPrimarySlot = "CSW1%1i"` (1-based slot byte).
- Client: `ServerProxy::switchToPrimary(int slot)` writes `CSW1`+slot
  for slot ≥ 1, bare `CSWP` otherwise. `Client::handleClientHotkey` send
  the matched hotkey's index+1.
- Server: `ClientProxy1_4` gains a `CSW1` branch next to `CSWP`
  (parameter read with `ProtocolUtil::readf(getStream(), code + 4, …)`,
  the `recvGrabClipboard` pattern). `Server::switchToPrimary(slot)`
  warps to the centre of the primary's slot-th display on macOS —
  `CGDisplayBounds` sorted left→right, which matches the HWA numbering
  today (1=EINK-left … 4=LG) — after recording pi4e's jump position the
  way `jumpToComputer` does. Unresolvable slot / non-macOS → existing
  saved-position jump. Old pp binary keeps sending `CSWP` and keeps
  working unchanged.

### Client hotkeys on Wayland

- `registerClientHotkeys()` lost its `#if WINAPI_XWINDOWS` guard: every
  platform computer implements `registerHotKey` (X11 grab, wlroots table,
  Ei portal shortcuts, Carbon, Win32).
- Server-forwarded keys reach `PlatformComputer::fakeKeyDown` →
  `KeyState::fakeKeyDown` → `WlrComputer::fakeKey`. New `WlrComputer`
  overrides intercept at the top: `fakeKeyDown` checks
  `onHotkey(id, true, mask)` and, on match, records the button in
  `m_swallowedKeys` and returns without injecting;
  `fakeKeyRepeat`/`fakeKeyUp` drop repeats/key-ups for swallowed buttons
  (bypassing `KeyState` entirely for that button also avoids its
  synthetic-key bookkeeping). Exact-mask match (`Super|Control`) mirrors
  the X11 grab. The `Client::handleClientHotkey` `m_active` guard and
  `HotkeyDown`-only handling are unchanged.

### Mac server hotkeys: `Cmd+Ctrl+0` and the escape hatch

Both are plain `internalConfig` entries (action `type=3`,
`switchScreenName=…`), edited **while the app is quit** (the GUI rewrites
`Deskflow.conf` from memory on quit) and verified in the regenerated
`deskflow-server.conf`:

```text
keystroke(Control+Alt+0) = switchToScreen(pi4e)
keystroke(Control+Alt+\uef08) = switchToScreen(lamnt45s-MacBook-Pro.local)
```

The hatch is deliberately server-side: the server sees physical keys
before forwarding, so it fires even if the active client is wedged and
never reads its socket (`switchComputer`'s leave is a buffered write;
the Mac side never waits on the client). No client changes needed for
the hatch — a client-side copy would be redundant because a matched
server hotkey action suppresses forwarding. If Deskflow itself is down,
input is local to the Mac anyway, so no hatch is needed there either.

### pi4e keyboard-source strip

pp shows its strip via X11 helpers on the client's enter/exit commands.
pi4e is Wayland, so `tools/deskflow-keyboard-strip-wlr.c` (in
hacker-workspace-automator) is a small C/cairo wlr-layer-shell client
modelled on hacker-pi4's `dimmer.c`: OVERLAY layer, top-centre anchored,
empty input region, exclusive zone 0, rounded dark bar capped at ⅓
output width, Roboto Condensed text. Lifecycle mirrors pp:
`show|hide|status`, flock'd pidfile in the XDG state dir (pid published
by the `show` parent before it returns, stderr redirected to a state-dir
log so the daemon never holds the invoker's pipe), wrapper
`deskflow-switch-wlr enter|exit` wired as the pi4e client's
`[core] enterCommand/exitCommand`. Details and build commands live in
the HWA important doc; the signal-mask bug below is the part that belongs
to this fork's behaviour.

## Trials, errors, and lessons

1. **First Mac build failed on `CGRect` accessors.** `rect.minX` etc. do
   not exist in C geometry; the errors cascade through `<algorithm/sort.h>`
   and only the tail is visible in the build log. Fix: `CGRectGetMinX/…`
   functions. Lesson: grep the *first* `error:` lines
   (`cmake --build … | grep "error:" | head`), not the tail.

2. **Signing was cancelled mid-run.** The bundle was left with the core
   re-signed but the bundle signature stale
   (`code has no resources but signature indicates they must be present`).
   Re-running `macos-dev-signing.sh sign` is idempotent; always verify
   with `status` (should print the documented `H"16c5…"` requirements)
   plus `codesign --verify` before relaunching.

3. **Unit tests are off in this build tree** (`BUILD_TESTS=OFF` in
   `build-mac2`). Flipping it on, building only `ServerProxyTests`,
   running it (6 passed, incl. the new `CSW1\x02` wire-format case), and
   flipping it back off worked and reused all cached objects. Lesson: a
   disabled test config in the daily build tree is not a reason to skip
   the test — reconfigure narrowly and restore.

4. **Strip link error: `undefined reference to xdg_popup_interface`.**
   The wlr-layer-shell protocol references xdg-shell, which must be
   generated and linked too (hacker-pi4's `build-dimmer.sh` already does
   this; copied the pattern). Also: `cairo` dev headers were missing on
   the Pi (`pkg-config cairo` empty) while the runtime was present;
   `apt-get install -y libcairo2-dev` (passwordless sudo) fixed it.

5. **Strip `show` hung the invoking ssh session.** The daemon inherited
   stderr; ssh waits for pipe EOF, which never comes while the daemon
   lives. Fix: daemon redirects stderr to its state-dir log. Same trap
   would bite any `QProcess` parent that reads pipes — a daemonising
   child must not keep *any* inherited stdio fd.

6. **Live strip would not hide — blocked signal mask (the big one).**
   Enter worked, exit didn't: the clue was that `hide` ran, sent SIGTERM,
   and nothing happened. `/proc/<pid>/status` showed
   `SigBlk 0000000000005803` (SIGHUP/SIGINT/SIGTERM blocked): the Deskflow
   core blocks those signals and `QProcess::startDetached` children
   inherit the mask across exec; blocked masks survive exec and shells
   don't clear them. Manual `show`/`hide` from ssh had worked all along,
   which masked the bug. Fix: the daemon unblocks SIGTERM/SIGINT
   (`sigprocmask`) before installing its handler. Verified by spawning
   the strip under an artificially blocked mask (daemon `SigBlk` then 0,
   hide succeeds) and by the live round-trip. Lesson: when a signal
   "doesn't work", check `SigBlk` in `/proc/<pid>/status` before
   questioning the handler — and remember signal *dispositions* reset on
   exec but the *mask* does not.

7. **Escape hatch generated the wrong key.** `Deskflow.conf` value
   `61256` is `0xEF48`, not `kKeyBackSpace` (`0xEF08` = **61192**); the
   regenerated server config contained `\uef48`, which matches no key.
   Caught only because the regenerated line was read before declaring
   done. Lesson: after any `[internalConfig]` edit, read the generated
   `deskflow-server.conf` line before relaunching; do the decimal
   conversion from the header constant, not by mental hex math.

8. **Relaunching the dev app from an agent session became unreliable.**
   `launchctl asuser … open "/Applications/Deskflow Dev.app"` worked at
   12:37, then silently no-oped after the GUI had been killed directly
   (no processes, no crash report, stale generated config), and
   `launchctl submit` no-oped too. Direct binary launch
   (`launchctl asuser … /…/MacOS/Deskflow`) worked every time. Two
   traps compounded the debugging: `pgrep -fl deskflow` (lowercase)
   misses the GUI when launched by path (`…/Deskflow` with capital D —
   use `pgrep -il`), and a directly-launched instance is tied to its
   launching session. Lesson: prefer Dock/Finder relaunch from the GUI
   session; treat agent-session LaunchServices as best-effort. Recorded
   in the pi4e guide's troubleshooting table.

   **Correction (same day):** `launchctl submit` did not no-op. A submitted
   keep-alive job, `deskflow-dev-manual`, was still loaded and reopened the
   GUI after every quit. It was removed with `launchctl remove`; do not use
   `launchctl submit` for GUI apps. The app is now
   `/Applications/Deskflow.app`. See the
   [Accessibility record](2026-12-25-macos-core-accessibility-and-single-app-name.md).

9. **`WlrComputer` hotkey check lived on the wrong path.** The table was
   consulted in `onKeyboardKey` (the Pi's own captured keyboard) but
   server-forwarded keys flow `fakeKeyDown → PlatformComputer →
   KeyState → fakeKey`, bypassing it. Grepping the *callers* of
   `onHotkey` (one site) exposed this; the interception belongs in the
   `fakeKey*` overrides, with repeat/key-up swallowed via a remembered
   button set (bypassing `KeyState` for that button means its
   synthetic-key tracking never sees it, which is exactly what we want).

10. **Deploy order is load-bearing.** An old server treats unknown
    `CSW1` as a protocol error and drops the client. Server first
    (handles both codes), then pi4e client. The pi4e snapshot was patched
    with an asserted replacement script (every hunk required exactly one
    match) because it has no git safety net.

## Verification (observed, not assumed)

```text
# wire format (Mac fork unit test, BUILD_TESTS flipped on then back off)
PASS   : ServerProxyTests::switchToPrimary_slot_encodesSlotCode()
Totals: 6 passed, 0 failed

# regenerated server config after both hotkey edits
keystroke(Control+Alt+`) = switchToScreen(VTCC-TULM7)
keystroke(Control+Alt+0) = switchToScreen(pi4e)
keystroke(Control+Alt+\uef08) = switchToScreen(lamnt45s-MacBook-Pro.local)

# pi4e log during live tests
INFO: client hotkey requested switch to primary computer display 1
INFO: entering computer            (Cmd+Ctrl+0)
INFO: leaving computer             (escape hatch: no client-hotkey line)

# pi4e switch log (strip wrapper), masked-birth and live tests
13:52:23 enter pidfile=none
13:52:24 exit pidfile=35066
13:52:24 exit hide rc=0

# signing (must match the documented requirements)
designated => identifier "deskflow-core" and certificate leaf = H"16c5…"
designated => identifier "org.deskflow.deskflow" and certificate leaf = H"16c5…"
```

Plus a `grim` screenshot of the strip rendering on labwc (dark bar under
the panel, keyboard glyph + text legible) before the hooks were wired.

## Open items

- pp's running client still sends bare `CSWP` (saved-position return).
  Rebuilding pp from this fork gives it slot warps for free; the server
  handles both codes indefinitely.
- jackal (Ei client) now also registers the client hotkeys via the
  portal path (guard removed); untested there — portal global shortcuts
  need a compositor prompt on first use.
- The strip's appearance is compiled in (no config file like pp's
  `keyboard-strip.conf`); change constants in the source if needed.
- Deskflow dev app must be relaunched from the GUI session (Dock) if the
  agent-launched instance dies with its session; see trial 8.

