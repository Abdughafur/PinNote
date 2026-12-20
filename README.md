# PinNote

**A lightweight, local-first sticky notes application for Linux.**

PinNote aims to bring the convenience of desktop sticky notes to Linux with a clean interface, fast startup, reliable autosaving, and a strong focus on keeping notes on the user's device.

> **Project status: Early development**
>
> This repository is currently a project starting point. The application is not implemented yet, and installable packages are not available. Features below describe the project goals, not completed functionality.

## Project goals

- Create and manage multiple independent sticky notes.
- Keep notes available as desktop windows.
- Save changes automatically and reliably.
- Offer quick access to notes through search.
- Support simple text formatting and customizable note colors.
- Keep user data local by default.
- Integrate naturally with Linux desktops.
- Provide a straightforward Debian package (.deb) for supported Debian-based distributions.

## Design principles

- **Lightweight:** keep startup time, memory use, and background activity low.
- **Local-first:** notes should work without an account or an internet connection.
- **Reliable:** protect notes against accidental loss with careful autosave and database handling.
- **Native integration:** respect Linux desktop conventions instead of forcing a web-app experience.
- **Open source:** keep the implementation understandable, maintainable, and welcoming to contributors.

## Planned technology

| Area | Technology |
| --- | --- |
| Language | C++20 |
| Desktop UI | Qt 6 Widgets |
| Build system | CMake + Ninja |
| Local storage | SQLite |
| Testing | GoogleTest |
| Packaging | Debian packaging (.deb) |

The initial development target is Linux desktop environments, with X11/Xfce as an early integration target. Wayland support and behavior across other desktop environments will be evaluated as development progresses.

## Roadmap

The roadmap is intentionally incremental:

- [ ] Research sticky-note workflows and document expected behavior.
- [ ] Establish the application architecture and development environment.
- [ ] Implement note creation, editing, deletion, and persistence.
- [ ] Add reliable autosave and recovery tests.
- [ ] Implement floating note windows and desktop integration.
- [ ] Add search, colors, and basic text formatting.
- [ ] Test on supported Linux desktop environments.
- [ ] Build and validate installable .deb packages.
- [ ] Prepare the first public release.

## Development

The source code and build instructions will be added as the implementation takes shape. Until then, there is no application binary or install command to provide.

Contributions, bug reports, and thoughtful feature suggestions will be welcome once the initial project structure is in place.

## License

PinNote is distributed under the [MIT License](LICENSE).
