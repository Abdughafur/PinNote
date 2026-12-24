# PinNote architecture

PinNote separates storage, business rules, tags, command line parsing and the
interface. Each layer is a small, replaceable part. The GUI and the command line
tools use the same core.

```text
src/
├── main.cpp              starts Qt, opens the database, starts the change server
├── core/                 data directory, file locations and permissions
├── models/               the Note value type
├── tags/                 TagRegistry: the one list of tags and their colors
├── database/             SQLite schema, upgrade, queries (NoteRepository)
├── services/             NoteService and the empty note cleanup service
├── settings/             AppSettings: user preferences in QSettings
├── ipc/                  ChangeServer and notifyChange over a local socket
├── cli/                  CliRunner, pn, pn-new and pn-help entry points
└── ui/                   HubWindow, NoteWindow, SettingsDialog, ThemeManager
include/pinnote/          public headers, mirrored by folder
resources/                stylesheet and application icon
tests/                    Qt Test suites (QT_QPA_PLATFORM=offscreen)
packaging/                desktop file and Debian maintainer scripts
```

## Data flow

1. `main.cpp` resolves `~/.local/share/pinnote/notes.db` and creates the folder
   with mode `0700`.
2. `NoteService` owns a `NoteRepository`, creates or upgrades the schema and
   keeps the database and its WAL and SHM files at mode `0600`.
3. `HubWindow` asks the service for notes and search results. After a read
   failure it keeps the list on screen and shows the error instead of showing an
   empty store.
4. `NoteWindow` edits one note and saves it with a debounce (450 ms). Every new
   edit restarts the timer. A failed save keeps the text, shows a status line
   and retries.
5. The service catches `DatabaseError`, keeps the last message and shows it in
   the interface. The text stays in the editor, so nothing is lost.

## Reading notes and errors

`NoteService::notes()`, `searchNotes()`, `note()` and `noteCount()` never hide a
storage failure. On failure they return an empty result and set `lastError()`;
callers check `hasError()`. A successful call clears the message. The CLI turns a
read failure into exit code 4, and the GUI shows the error banner and keeps the
last list.

## Writing notes

`pn set` uses one database transaction. `NoteRepository::changeNote()` validates
the tag first, then reads, changes and writes the row, and rolls back on any
failure. The tag is written before the transaction starts, so a bad tag cannot
leave a half-applied change.

## Settings

`pinnote::settings` (`src/settings/AppSettings.cpp`) stores preferences with
`QSettings`, outside the notes database: `notes/deleteEmptyNotes` and
`notes/emptyCleanupSince`. The theme stays at `appearance/theme`, written by
`ThemeManager` so older releases keep their value.

Empty note cleanup lives in `src/services/NoteCleanupService.cpp` and is
independent of the widgets. A note is deleted only when all of these hold:

- the body is empty or only whitespace;
- no note window has it open;
- it was created more than the grace period ago (60 seconds);
- its last change is later than `emptyCleanupSince`, the moment the user turned
  the option on. Existing notes therefore stay.

The caller passes the current time, so tests are deterministic.

## Right-click menu

The note list uses `Qt::CustomContextMenu`. `HubWindow::onListContextMenu()`
takes the item under the pointer, makes it current, and opens a `QMenu` with
Open, Pin or Unpin, and Delete. Pin writes only the pinned column. Delete asks
for confirmation through `HubWindow::confirmDelete()`, which a test can replace.
The note window has its own menu with the same actions.

## Window decorations and the tag accent

PinNote uses native decorations. Linux window managers draw the title bar, and
the X11 and Wayland protocols give applications no portable way to recolor it.
KWin has private rules, GNOME does not, and server-side decorated Wayland has no
client control. PinNote therefore does not replace the native title bar. Instead
every note window has a thin accent strip in the tag color, and the whole note
body keeps the tag color. Both change at once when the tag changes.

## Tags

`pinnote::tags` (`include/pinnote/tags/TagRegistry.h`) is the only place that
knows the tags: `red, orange, yellow, green, blue, purple, gray`. Each tag has a
stable id, a display name, light and dark background and foreground colors, a
swatch color and the legacy color name that PinNote 0.1.0 understands.

- The default tag is `yellow`.
- Unknown tags never become the default. The repository throws `DatabaseError`
  and the service reports `Unknown tag '<tag>'. Available tags: ...`.
- The GUI gets tag lists, labels and colors through `ThemeManager`, which
  delegates to the registry.

## Command line

`src/cli/CliRunner.cpp` holds the commands, the help text and the exit codes.
`pn`, `pn-new` and `pn-help` are three small executables that call the runner.
They link `pinnote_core` only (Qt Core, SQL and Network), so no display is
needed.

Exit codes: 0 success, 1 unexpected error, 2 usage error, 3 note not found,
4 database error, 5 cancelled.

## Live sync between GUI and CLI

Each process that uses the same database file gets the same local socket name:
`pinnote-` plus a hash of the absolute database path.

- The GUI runs a `ChangeServer` (`QLocalServer`) and reloads its list and open
  note windows when a message arrives.
- After a successful change, the CLI calls `notifyChange()`, which sends the
  single line `notes-changed` (`QLocalSocket`) and disconnects.
- Only that fixed line travels over the socket. Note text stays in SQLite.
- A window with unsaved text keeps its text and tag until the user saves it.
- Without a running GUI, `notifyChange()` returns false and the CLI ignores it.
  A stale socket from a crashed process is removed before the server listens.

## Storage

The database is SQLite in WAL mode, with `busy_timeout = 5000` so short
concurrent CLI calls wait instead of failing. Table `notes` (schema
`user_version = 2`):

| Column | Type | Meaning |
| --- | --- | --- |
| id | INTEGER | primary key |
| body | TEXT | plain text content |
| color | TEXT | legacy color for older releases (`yellow`, `peach`, `mint`, `sky`, `lilac`, `rose`, `gray`) |
| tag | TEXT | tag id: `red`, `orange`, `yellow`, `green`, `blue`, `purple`, `gray` |
| pinned | INTEGER | 0 or 1, always on top |
| x, y, width, height | INTEGER | last window geometry |
| created_at, updated_at | TEXT | UTC ISO-8601 timestamps |

The title is not stored. It is the first non-empty line of the body.

On start, a version 1 file gets the `tag` column, tags are filled from the old
`color` column, and the schema version is set, all inside one transaction.
`color` is still written from `tags::legacyColorFor(tag)` so PinNote 0.1.0 can
open the file. Reads map an unknown stored tag back to the tag of the legacy
color.

## Threading

All database work runs on the main thread of each process. Writes are single
statements and small, and SQLite WAL keeps readers and writers apart. The GUI
reloads on the socket signal, not on a timer.

## Limitations

- Search uses SQLite `LIKE`: case-insensitive for ASCII letters only.
- Notes hold plain text. Rich text and images are not supported.
- SQLite WAL keeps the database safe with several processes, but two windows
  showing the same note do not merge edits.
- Native title bar color depends on the desktop. PinNote always keeps native
  decorations and uses the in-window accent strip as the fallback.
