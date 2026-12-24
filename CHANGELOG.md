# Changelog

All notable changes to PinNote are listed in this file. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and the project uses
[Semantic Versioning](https://semver.org/).

## [0.2.1] - 2026-12-24

Stability, privacy and settings release.

### Added

- Settings window (`Settings` button in the main window, `Ctrl+,`) with two
  sections: Appearance and Note management.
- Light and dark mode selection in Settings. The choice applies at once and is
  restored after a restart.
- Optional automatic removal of empty notes, off by default. Notes that contain
  text are never removed. Open notes, recently created notes and notes that
  existed before the option was turned on are kept.
- Right-click menu in the notes list: Open, Pin or Unpin, Delete. The clicked
  note becomes the selected note. Delete asks first.
- Tag accent strip at the top of each note window. It follows every tag change.

### Changed

- The note window menu button shows only three dots, without the arrow.
- The theme control moved from the main window into Settings.
- Autosave waits again after every edit, so a burst of typing causes one write.
- The database directory is created with mode `0700`, the database and its WAL
  and SHM files with mode `0600`.

### Fixed

- A database error no longer looks like an empty notes list. Read failures keep
  the visible list and show the error in the main window.
- `pn set` changes text and tag in one transaction, so a failure writes nothing.
- Installation no longer changes permissions recursively across the install
  prefix; only the files and directories that PinNote installs are touched.

### Notes

- Windows keep native decorations. Most Linux window managers do not let an
  application tint native title bars, so PinNote uses the in-window accent strip
  instead. See `docs/ARCHITECTURE.md`.

## [0.2.0] - 2026-12-20

- Seven note tags with a single tag registry: red, orange, yellow, green, blue,
  purple, gray.
- Command line tools `pn`, `pn-new` and `pn-help` with the same database as the
  GUI and a local socket for live updates.
- Database upgrade to schema version 2 with legacy color compatibility.

## [0.1.0] - 2026-12-14

- First release: sticky notes as independent windows, autosave, SQLite storage,
  pin, search and light and dark themes.
