# Mirante Pages

A personal desktop app that keeps web pages in groups, projects, tasks and tab groups, and opens them as tabs, with a Chrome extension. Qt 6.10, Qt Widgets and Qt WebEngine, C++20, CMake; the extension is TypeScript. It is a sibling of Mirante and copies code from it. Start with [docs/README.md](docs/README.md).

## Commands

[BUILDING.md](BUILDING.md) has the details. Set `QT_ROOT_DIR` to the Qt folder first.

- `scripts/setup.sh` or `scripts/setup.ps1`: install Qt with aqtinstall, and print the `QT_ROOT_DIR` to set.
- `task build`: build the `dev` preset; `PRESET=<name>` picks another.
- `task test`: build the `dev` preset and run its tests through `ctest`. Run it before calling a change done; `task test PRESET=ci` is what CI runs.
- `task extension-test`: check the extension's types and run its tests; `task extension` builds it into `extension/dist`.
- `task package`: build, test and package the release preset of this system.

## Git workflow

- Never work on `master`. Each piece of work gets its own branch, named after the work, such as `m1-app-skeleton`.
- Every session makes its changes in its own Git worktree under `.claude/worktrees/`, never in the main checkout. Create the worktree and its branch before the first change. The main checkout stays on `master`, and is used only to merge finished branches into `master` and push it.
- Commit as work progresses, one focused commit per finished piece.
- `master` is protected ([decision 0050](docs/decisions/0050-master-only-through-pull-requests.md)): push the branch, open a pull request, and merge it with `gh pr merge --merge` once `CI result` passes, which adds it to the merge queue. While CI is paused ([decision 0107](docs/decisions/0107-ci-can-be-paused.md)), `CI result` passes without testing, so test locally first. Never push to `master`. `/personal-rules:mmp` does the whole run.
- Parallel agents that write code each work in their own Git worktree under `.claude/worktrees/`, on their own branch, and change separate files. The coordinating session merges their branches into the milestone branch.

## Documentation

- The design lives in `docs/`. Read the documents that apply before changing behaviour, and update them in the same commit when behaviour changes.
- Use the terms of the glossary in `docs/README.md`.
- Record each significant design decision as a new file in `docs/decisions/`, with the template in its `README.md`, and add it to the index. Never rewrite an accepted decision; add one that supersedes it.
- A bug found in an external library, such as Qt, Qt WebEngine or Chromium, gets an entry in [docs/external-bugs.md](docs/external-bugs.md), as its "Adding an entry" says. Search it first when a crash or odd behaviour points into a library.
- A change that people who use the app would notice adds a fragment in `changelog.d/`, as its [README](changelog.d/README.md) says; never edit `CHANGELOG.md` directly.
- Write the detailed code plan of a milestone in `docs/plans/` just before implementing it, with a checklist of manual checks in `docs/plans/<milestone>-checks.md`. Tick the milestone's boxes in `docs/roadmap.md` as they are met.

## Code copied from Mirante

- Mirante's code is MIT licensed, as this repository is. Copy it, then adapt it; never link Mirante's libraries.
- Start each copied file with a comment that names its source, such as `// Adapted from mirante-core src/ui/AppStyle.cpp.`, so later fixes in Mirante can be found and copied.
- `docs/architecture.md` lists what is copied and what is left out.

## Code

- Every text the user sees goes through `tr()`, in English. There are no translation files yet.
- Code that differs per platform lives in `src/platform/`, in files named for the systems that build them, such as `AppLauncher_windows.cpp` or `BinaryStdio_macos_linux.cpp`, never under `#ifdef Q_OS_*` in a shared file, so CI's `platforms` rules can tell which system a change affects. The same goes for tests (`tst_app_launcher_macos.cpp`, helpers in `tests/support/*_<system>.cpp`) and CMake (`cmake/MpInstall_<system>.cmake`, `src/App_macos.cmake`), never under `if(WIN32)` or `if(APPLE)`: `MP_SYSTEM` in `cmake/MpTargets.cmake` is the build's only test of the system. `mp_select_system_files` and `mp_include_system_files` pick the files by name; shared code asks a platform function such as `platform::backspaceDeletes()` instead of testing the system. It must build on macOS, Windows and Linux; CI checks all three.
- Tests use Qt Test, one executable per area, as `docs/architecture.md` lists.
