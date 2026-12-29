# Architecture

## 1. Scope and ownership

This repository provides desktop controls for the existing Getac MPMD userspace
rotation daemon. It does not implement sensor handling or automatic rotation.

The `getac-mpmd-userspace` repository remains authoritative for:

- accelerometer and posture input;
- orientation filtering and rotation policy;
- automatic, manual and hold-to-rotate behavior;
- applying display rotation;
- daemon runtime state and the Unix-socket control endpoint.

This repository owns the desktop-facing client, shared application state and
the user interfaces.

## 2. Process model

The GUI is an unprivileged client process. It communicates with the already
running daemon over its Unix-domain socket. It must not read sensor devices,
invoke `xrandr`, or reproduce the daemon's rotation policy.

The default socket location is:

`$XDG_RUNTIME_DIR/getac-mpmd.sock`

The client should resolve `XDG_RUNTIME_DIR` at runtime. It must not assume a
fixed UID, hard-code `/run/user/1000`, or fall back to a world-writable
temporary directory.

The currently established control requests are:

- `STATUS`
- `SET_MODE automatic`
- `SET_MODE manual`
- `SET_MODE hold_to_rotate`

The three mode names are protocol values and should be represented by a
shared enum in the core, not duplicated as arbitrary strings in each UI.

The daemon protocol's complete response schema, framing, error vocabulary and
reconnection behavior must be confirmed against the daemon implementation
before the socket client is finalized. Do not infer these details from the
request names.

## 3. Shared core

The `core/` directory contains toolkit-independent C++ code. It must not
include Qt, TQt, TDE, QWidget or frontend-specific headers.

Initial responsibilities:

- **DaemonClient**: connect to the configured Unix socket, send supported
  requests, parse daemon replies and report transport/protocol errors.
- **RotationController**: expose application-level operations and current
  daemon state without depending on a GUI toolkit.
- **Settings**: hold client preferences such as the socket override, if one is
  needed. Daemon-owned mode and posture state must not be persisted as if it
  were authoritative local state.

Prefer small value types and explicit result/error types. Keep socket I/O
separate from presentation state so it can be tested without a desktop
session.

The core is built as a static library and linked into each frontend. It is not
a separately installed shared library in the initial design.

## 4. Frontends

### TDE frontend

`frontends/tde/` contains the native TDE application using the TDE Qt 3
stack. It owns its widgets, TDE integration and frontend-specific startup
behavior. It calls the shared core API and contains no daemon protocol logic.

The TDE build must be tested in a Devuan Excalibur-compatible environment
with the actual TDE development packages. A generic Ubuntu runner must not
be assumed to provide this toolchain.

### Qt 6 frontend

`frontends/qt6/` contains an independent Qt 6 application for desktop
environments where Qt 6 is available. It uses the same shared core but does
not depend on the TDE frontend or its widgets.

Do not create a common widget abstraction between Qt 3 and Qt 6. Share
application behavior only.

## 5. Build structure

CMake is the project build-system entry point and GNU Make is the selected
build tool. Frontend options remain independent:

- `BUILD_TDE_FRONTEND`
- `BUILD_QT6_FRONTEND`

A build that enables one frontend must not require the other frontend's
development packages. Core-only builds and tests must work without either
GUI toolkit installed.

The core uses C++17. Frontend-specific compatibility requirements must be
handled at the frontend boundary and verified in the corresponding CI job.

## 6. Tests and CI

The shared core should have unit tests for:

- request construction and response parsing;
- valid and invalid daemon states;
- socket unavailable, disconnect and malformed-response cases;
- controller behavior when daemon requests fail.

Tests must not require physical MPMD hardware. Use a local fake Unix-socket
server for client integration tests.

GitHub Actions should build independent jobs in parallel where practical.
Use CMake with GNU Make, ccache and GitHub Actions caching. The TDE job must
use a Devuan Excalibur-compatible build environment. Package jobs should run
after the relevant build and test jobs succeed.

The Getac target machine is a runtime target, not a build machine. It should
not need a compiler, CMake, development headers or a project build tree.

## 7. Packaging

Debian packages belong under `packaging/`. Keep frontend packages separable
so users install only the frontend matching their desktop environment.
Packaging must declare runtime dependencies, not development dependencies.

The GUI package must not silently install, replace or reconfigure the daemon.
Daemon installation and lifecycle remain the responsibility of the
`getac-mpmd-userspace` project.

## 8. Runtime behavior and failure handling

- If the daemon socket is absent, show a clear disconnected state and allow
  retry. Do not crash or silently start another daemon.
- If the daemon rejects a request, display the daemon-reported failure when
  available and retain the last confirmed state separately from pending UI
  changes.
- A successful UI action means the daemon confirmed the requested change,
  not merely that the user clicked a button.
- Refresh state from the daemon. Do not treat cached GUI state as authoritative.
- Do not require root privileges for ordinary GUI operation.

## 9. Explicit non-goals

- Reading accelerometers or HID sensor devices from the GUI.
- Implementing orientation detection, filtering or rotation policy in the GUI.
- Applying display transforms directly from either frontend.
- Replacing the existing daemon or duplicating its service management.
- Sharing GUI widgets between the Qt 3 and Qt 6 frontends.
