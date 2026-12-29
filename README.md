# Getac MPMD GUI

Desktop frontends for the Getac MPMD userspace rotation daemon.

## Architecture

The project separates toolkit-independent application logic from desktop
frontends.

- `core/`: shared C++ application logic and daemon socket client.
- `frontends/tde/`: native TDE frontend using the TDE Qt 3 stack.
- `frontends/qt6/`: independent Qt 6 frontend for other desktop environments.
- `tests/`: shared-core and frontend tests.
- `packaging/`: Debian packaging support.

Both frontends communicate with the existing `mpmd-rotationd` daemon.
Sensor access, posture detection and rotation policy remain in the
getac-mpmd-userspace project.

## Build

The project uses CMake and GNU Make. Frontend build options will be
independent so unavailable toolkit dependencies are not required.

## License

WTFPL version 2. See [LICENSE](LICENSE).
