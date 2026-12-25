# macOS core refused Accessibility; one `Deskflow.app` instead of two

**Date:** 2026-12-25
**Status:** Fixed. The core starts, listens on `*:24800`, and two clients
reconnected; confirmed working at the desk.
**Changes (this repo):** `tools/macos-dev-signing.sh` (default app path) and
docs. No C++ changes.
**Changes (this Mac, not in git):** build bundle re-signed,
`/Applications/Deskflow.app` now the symlink to the build, stock 1.27.0 app
moved to the Trash, launchd job `deskflow-dev-manual` removed.

## Problem

The GUI opened, but every server start died:

```text
INFO: starting core
FATAL: a runtime error occurred: assistive devices does not trust this process, allow it in system settings.
ERROR: core stopped with error code: 1
```

Turning Accessibility off and on for Deskflow in System Settings did not help.
The message comes from the `AXIsProcessTrusted()` check in
`src/lib/platform/OSXComputer.mm`, which runs only for the primary (server).

## Findings

1. **The bundle's seal was broken.** `codesign --verify` reported
   `invalid Info.plist (plist or signature have been modified)`. The bundle was
   signed at 12:37:34; `Info.plist` was rewritten at 12:41:35, seconds before
   `CMakeCache.txt` and the `Makefile` (12:41:47). A CMake re-configure is the
   likely writer: the unit-test work that day toggled `BUILD_TESTS` in this
   build tree.

2. **TCC treated the GUI and the core differently.** From the `tccd` log:

   | Process | TCC subject | Result |
   | --- | --- | --- |
   | GUI | `org.deskflow.deskflow` | Allowed |
   | Core, before | path `…/Contents/MacOS/Deskflow` (`attributed bundle: (null)`) | Unknown (None) |
   | Core, after | `org.deskflow.deskflow` | Allowed |

   The core was not attributed to the bundle, so the app's grant did not
   cover it.

3. **Two apps shared one bundle ID.** The stock notarized
   `/Applications/Deskflow.app` (1.27.0.0) and the fork build behind
   `/Applications/Deskflow Dev.app` (1.27.0.38) were both
   `org.deskflow.deskflow`. When the switch was toggled, `tccd` resolved the
   ID to the stock app.

4. **A leftover launchd job kept reopening the GUI.** `deskflow-dev-manual`,
   created with `launchctl submit`, had 224 runs. Submitted jobs are kept
   alive, so Deskflow came back about a second after each quit.

## Fix

1. Removed the job: `launchctl remove deskflow-dev-manual`.
2. With Deskflow closed, re-signed the build:
   `tools/macos-dev-signing.sh sign build-mac2/bin/Deskflow.app`.
3. Moved the stock app to the Trash and renamed the `Deskflow Dev.app` symlink
   to `/Applications/Deskflow.app`.
4. Changed the signing script's default path and the current docs to the new
   name. Older session records keep the old name.
5. Opened `/Applications/Deskflow.app`.

No `tccutil reset`, re-grant or sudo was needed: the existing grant applied as
soon as the core was attributed to the app again.

The re-sign and the app swap both happened before the next core start, so
their effects were not tested separately. The broken seal is the likely direct
cause; the duplicate ID is a confirmed ambiguity, not a proven cause.

## Trials, errors, and lessons

1. **Toggling the Accessibility switch did nothing.** The GUI was already
   allowed; the core was the refused process. Lesson: run
   `codesign --verify --deep --strict` before touching TCC grants.

2. **`codesign -d` looked healthy.** It still printed the right
   `Deskflow Local` authority and requirement on the broken bundle. So does
   `macos-dev-signing.sh status`, which only displays requirements. Lesson:
   only `--verify` checks the seal.

3. **Quitting did not stick.** Three PIDs in a row were replaced, and one
   re-sign overlapped a relaunch, leaving a GUI that had started a second
   before signing finished. Lesson: if a quit app returns with parent PID 1,
   check `launchctl list | grep -i deskflow` before killing it again.

4. **The earlier `launchctl submit` "no-op" was wrong.** The
   [slot-return record](2026-12-25-pi4e-slot-return-strip-escape-hatch.md)
   (trial 8) said it had done nothing, but a job from `launchctl submit` was
   still loaded. That record is now corrected. Lesson: do not use
   `launchctl submit` to launch a GUI app; if it was used, remove the job.

5. **The first app move was blocked by a command guard.** The script built its
   paths from shell variables. After explicit approval it was run with literal
   paths and `mv -n`. Lesson: use literal paths when moving apps.

## Verification

```bash
codesign --verify --deep --strict build-mac2/bin/Deskflow.app   # silent = valid
launchctl list | grep -i deskflow     # no deskflow-dev-manual entry
pgrep -il deskflow                    # GUI and deskflow-core
lsof -nP -iTCP:24800                  # LISTEN plus client connections
```

To see TCC's decision for each process:

```bash
/usr/bin/log show --last 2m --info --style compact --predicate \
  'process == "tccd" AND eventMessage CONTAINS "Handling access request to kTCCServiceAccessibility" AND eventMessage CONTAINS[c] "deskflow"'
```

## Follow-ups

- Re-sign after a CMake **configure** as well as a build.
- The stock app is in the Trash as `Deskflow 1.27.0 stock.app`. Reinstalling
  it to `/Applications` would bring back the duplicate ID.
- hacker-workspace-automator docs still mention `Deskflow Dev.app`; that repo
  was not changed in this session.
