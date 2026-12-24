# Build and package PinNote

## Requirements (Ubuntu 24.04 / Linux Mint 22)

```bash
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-base-dev-tools \
                 libqt6sql6-sqlite clang-format
```

GCC 13 or newer, CMake 3.28 or newer.

## Build

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
```

The binaries are `build/pinnote`, `build/pn`, `build/pn-new` and
`build/pn-help`. Run them from the build directory:

```bash
./build/pinnote
./build/pn-new --tag red "Hello"
./build/pn list
```

## Test

```bash
ctest --test-dir build --output-on-failure
```

The suites run against temporary databases and use `QT_QPA_PLATFORM=offscreen`,
so no display is needed. They cover the repository, the service, the tag
registry, the CLI tools, the socket, an open hub window that follows CLI changes,
the note window debounce and save failure, the right-click menu, and the settings
including the empty note cleanup.

## Debian package

```bash
cmake --build build --target package
```

The package is written to `build/pinnote_0.2.1_amd64.deb`. If you want it in the
project root, copy it there.

File modes come from the install rules. The post-install step fixes the modes of
the exact files and directories that PinNote installs and never touches the rest
of the install prefix:

- PinNote directories: `755`
- `/usr/bin/pinnote`, `/usr/bin/pn`, `/usr/bin/pn-new`, `/usr/bin/pn-help`: `755`
- every other PinNote file: `644`

Unrelated system files under `/usr` keep their own permissions.

Check the result:

```bash
dpkg-deb -I build/pinnote_0.2.1_amd64.deb
dpkg-deb -c build/pinnote_0.2.1_amd64.deb
```

If the checkout sits on a drive that cannot store UNIX modes (FAT, exFAT, or an
NTFS drive mounted with `fuseblk`), CPack stages files there with mode `777` and
the package keeps that mode. In that case build in a folder on a local Linux
filesystem:

```bash
cmake -S . -B /tmp/pinnote-build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/pinnote-build --parallel 2
cmake --build /tmp/pinnote-build --target package
```

The package installs:

| Path | Content |
| --- | --- |
| `/usr/bin/pinnote` | GUI application |
| `/usr/bin/pn` | command line tool: list, set, delete, help |
| `/usr/bin/pn-new` | command line tool: create a note |
| `/usr/bin/pn-help` | command line tool: print the help text |
| `/usr/share/applications/pinnote.desktop` | menu entry |
| `/usr/share/icons/hicolor/.../apps/pinnote.png` | PNG icons |
| `/usr/share/icons/hicolor/scalable/apps/pinnote.svg` | scalable icon |
| `/usr/share/doc/pinnote/` | README, changelog and license |

Install and remove:

```bash
sudo apt install ./pinnote_0.2.1_amd64.deb
sudo apt remove pinnote
```

Removing the package never deletes `~/.local/share/pinnote/`. The settings file
in `~/.config/PinNote/pinnote.conf` also stays.

## Data permissions

PinNote creates `~/.local/share/pinnote/` with mode `0700`. The database and its
`-wal` and `-shm` files get mode `0600` whenever PinNote opens or writes them, so
other users on the machine cannot read your notes.

## Data location

Notes are stored in `~/.local/share/pinnote/notes.db`. Set `PINNOTE_DATA_DIR`
to use another folder, for example for testing or smoke tests:

```bash
PINNOTE_DATA_DIR=/tmp/pinnote-demo ./build/pn-new --tag blue "Demo note"
PINNOTE_DATA_DIR=/tmp/pinnote-demo ./build/pn list
```
