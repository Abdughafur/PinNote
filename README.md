<!-- Project logo -->
<p align="center">
  <img src="pinnote.svg" alt="PinNote logo" width="160">
</p>

<h1 align="center">PinNote</h1>

<p align="center">
  <strong>Simple, lightweight sticky notes for the Linux desktop.</strong>
</p>

<p align="center">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-blue.svg" alt="MIT License"></a>
  <img src="https://img.shields.io/badge/platform-Linux-informational" alt="Linux">
  <img src="https://img.shields.io/badge/status-0.2.1-orange" alt="Version 0.2.1">
</p>

PinNote is a native C++/Qt 6 sticky-notes application. Each note is an independent
desktop window. Notes save themselves and return after a restart. A small command
line tool (`pn`, `pn-new`, `pn-help`) works on the same notes. No account, no
network, no browser engine.

## Features

- Create, edit and delete notes.
- Automatic save with a short delay, and a save when a note closes.
- Multiple independent note windows with normal window decorations.
- Pin a note above other windows.
- Minimize and restore each note.
- Search all notes from the main window.
- Right-click a note in the list to open, pin or delete it.
- Settings window with light and dark mode and optional removal of empty notes.
- Tag accent strip at the top of every note window.
- Seven note tags, each with its own color: red, orange, yellow, green, blue,
  purple, gray.
- Command line tools that share the same database. Open windows update at once.
- Private local SQLite storage in `~/.local/share/pinnote/`. The folder is
  readable only by you (`0700`), the database and its journal files too (`0600`).
- Keyboard shortcuts: `Ctrl+N` (new note), `Ctrl+F` (search), `Ctrl+,`
  (settings), `Ctrl+P` (pin), `Ctrl+W` (close note), `Delete` (delete selected
  note).

## Install

Download or build `pinnote_0.2.1_amd64.deb`, then run:

```bash
sudo apt install ./pinnote_0.2.1_amd64.deb
```

Start the application from the application menu (**PinNote**) or from a terminal:

```bash
pinnote
```

Remove the package with `sudo apt remove pinnote`. Your notes stay in
`~/.local/share/pinnote/` and are not deleted.

Notes made with PinNote 0.1.0 and 0.2.0 stay valid. PinNote upgrades the database
file on first start. Older colors map to tags (peach → orange, mint → green,
sky → blue, lilac → purple, rose → red).

## Settings

Open **Settings** in the main window, or press `Ctrl+,`.

- **Appearance**: light mode or dark mode. The change applies at once and is
  remembered after a restart.
- **Note management**: *Automatically delete empty notes*. It is off by default.
  When it is on, a note with no text or only spaces is removed when it closes.
  Notes you have open, notes just created and notes that existed before you
  turned the option on are kept. PinNote asks before it turns the option on.

## Command line

The package installs three small tools: `pn`, `pn-new` and `pn-help`.

```text
pn-new [--tag <tag>] "text"            Create a note.
pn list                                Show all notes.
pn set <ID> [--tag <tag>] [--text "text"]
                                       Change one note.
pn delete <ID> [--yes]                 Delete a note.
pn --help, pn help, pn-help            Show this help.
```

Examples:

```bash
pn-new "Buy milk"
pn-new --tag red "Call the dentist"
pn list
pn set 3 --tag blue --text "New text"
pn set 3 --tag green
pn delete 3            # asks before it deletes
pn delete 3 --yes
```

`pn --help`, `pn help` and `pn-help` print the same help text.

When PinNote is open, its list and open note windows update after every CLI
change. The CLI sends a short message over a local socket. Note text never goes
through the socket.

Tags: `red, orange, yellow, green, blue, purple, gray`. A new note gets the
`yellow` tag when no `--tag` is given. An unknown tag is an error and never
becomes the default.

Exit codes:

| Code | Meaning |
| --- | --- |
| 0 | success |
| 1 | unexpected error |
| 2 | usage error: bad command, option, tag or empty text |
| 3 | note not found |
| 4 | database error |
| 5 | cancelled |

## Build from source

Requirements: GCC 13+, CMake 3.28+, Ninja, Qt 6 (Widgets, SQL, Network) and the
SQLite Qt driver.

```bash
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-base-dev-tools libqt6sql6-sqlite

cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
```

Run the build tree binaries with `./build/pinnote`, `./build/pn`,
`./build/pn-new` and `./build/pn-help`.

Build the Debian package with:

```bash
cmake --build build --target package
```

The file appears as `build/pinnote_0.2.1_amd64.deb`.

More detail: [docs/BUILD.md](docs/BUILD.md) and
[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## Project layout

```text
src/core/       data directory and file paths
src/models/     Note value type
src/tags/       tag registry: ids, labels and colors
src/database/   SQLite schema, upgrade, queries and file permissions
src/services/   NoteService, empty note cleanup, error handling
src/settings/   user preferences in QSettings
src/ipc/        local socket that tells a running GUI about CLI changes
src/cli/        pn, pn-new, pn-help commands and help text
src/ui/         main window, note window, settings window, themes
include/        public headers
resources/      stylesheet and icon
tests/          Qt Test suites run by CTest
packaging/      desktop entry and Debian maintainer scripts
docs/           build and architecture notes
```

## Technology

| Area | Choice |
| --- | --- |
| Language | C++20 |
| Interface | Qt 6 Widgets |
| Build | CMake + Ninja |
| Storage | SQLite (Qt SQL) |
| Live sync | Qt Network local socket |
| Tests | Qt Test + CTest |
| Package | Debian `.deb` |

## Limitations

- Notes contain plain text. Images and rich text are not supported.
- The tag color shows in the note body and in the accent strip. Linux window
  managers control the native title bar, so PinNote does not recolor it. Some
  desktops ignore application attempts to tint decorations, and PinNote keeps
  the native decorations on purpose.
- Search is case-insensitive for ASCII letters only.
- One running GUI instance is expected. Two instances share the file safely, but
  they do not merge edits to the same note.
- A note window with unsaved text keeps that text when the CLI changes the same
  note. The text is saved on the next edit pause.
- The live sync uses a local socket in the per-user runtime directory. If the
  socket is busy, the GUI still works; it only misses the hint and shows the
  new state after the next refresh.
- Tested on Linux Mint 22.3 (Xfce, Ubuntu 24.04 base) with Qt 6.4.

## License

PinNote is released under the [MIT License](LICENSE).
