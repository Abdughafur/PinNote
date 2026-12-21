<!-- Project logo -->
<p align="center">
  <img src="logo.png" alt="PinNote logo" width="160">
</p>

<h1 align="center">PinNote</h1>

<p align="center">
  <strong>Simple, lightweight sticky notes for the Linux desktop.</strong>
</p>

<p align="center">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-blue.svg" alt="MIT License"></a>
  <img src="https://img.shields.io/badge/platform-Linux-informational" alt="Linux">
  <img src="https://img.shields.io/badge/status-early%20development-orange" alt="Early development">
</p>

PinNote is an open-source desktop sticky-notes application project. Its goal is to make capturing quick thoughts on Linux feel effortless: notes should be easy to create, stay within reach, and save reliably without requiring an account or a cloud service.

> **Project status: Early development**
>
> PinNote is currently at the project-foundation stage. The application is not yet implemented, and there are no installable packages or released binaries. The capabilities described below are planned goals, not features available today.

## Vision

A good sticky note should stay out of the way. PinNote aims to provide a focused desktop utility that opens quickly, uses modest system resources, and keeps personal notes under the user’s control.

## Planned features

- Create, edit, and remove independent sticky notes.
- Keep notes in convenient floating desktop windows.
- Save changes automatically and safely.
- Find notes with quick search.
- Choose note colors and use simple text formatting.
- Store note data locally by default.
- Integrate with Linux desktop environments.
- Provide a native Debian package (.deb) for supported distributions.

## Principles

| Principle | What it means |
| --- | --- |
| **Lightweight** | Low startup overhead, modest memory use, and minimal background activity. |
| **Local-first** | No account or internet connection should be required for everyday note-taking. |
| **Reliable** | Autosave, careful storage handling, and recovery-oriented testing help protect notes. |
| **Native** | Follow Linux desktop conventions rather than wrapping a web application. |
| **Open source** | Keep the code understandable, maintainable, and welcoming to contributions. |

## Planned technology

| Area | Technology |
| --- | --- |
| Language | C++20 |
| Desktop interface | Qt 6 Widgets |
| Build system | CMake + Ninja |
| Local database | SQLite |
| Tests | GoogleTest |
| Packaging | Debian packaging (.deb) |

The initial target is Linux desktop environments, with X11/Xfce as an early integration target. Wayland and other desktop environments will be evaluated as development progresses.

## Roadmap

- [ ] Research common sticky-note workflows and define expected behavior.
- [ ] Establish the application architecture and development environment.
- [ ] Implement note creation, editing, deletion, and persistence.
- [ ] Add autosave and recovery tests.
- [ ] Implement floating note windows and desktop integration.
- [ ] Add search, note colors, and basic formatting.
- [ ] Test across supported Linux desktop environments.
- [ ] Build and validate Debian packages.
- [ ] Prepare the first public release.

## Development

Development instructions will be added when the initial source tree and build system are in place. There is currently no application binary or installation command.

Bug reports, thoughtful feature suggestions, and contributions will be welcome as the project takes shape.

## License

PinNote is released under the [MIT License](LICENSE).
