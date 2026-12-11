# 0076. miniz for zip files, and QtKeychain for secrets

- Status: Accepted
- Date: 2026-12-10

## Context

Plugins are zip files ([decision 0068](0068-plugins-installed-on-each-computer.md)) that the app reads from memory, checks entry by entry, and writes when packing a debugging folder ([decision 0073](0073-debugging-folders-outside-workspaces.md)). Qt has no public zip API. Plugin secrets go in the system's key store ([decision 0074](0074-plugin-secrets-in-the-system-key-store.md)), which Qt does not reach either.

## Decision

- **miniz**, MIT licensed, vendored as its amalgamated `miniz.c` and `miniz.h` in `third_party/miniz/`, with its licence and a file naming its release. It builds as a static C library, `mp_miniz`, with `MINIZ_NO_STDIO`, and with archive reading and writing kept. Phase 1 needs it.
- **QtKeychain**, added with CMake's `FetchContent` at a pinned tag, built static for Qt 6. Phase 2 needs it.

Both are listed in `docs/architecture.md` with the code that comes from elsewhere.

## Alternatives

- **Qt's private `QZipReader`.** It is not a public API, may change between Qt versions, and does not expose the entry attributes the checks need, such as symbolic links and declared sizes.
- **libzip or minizip.** Both work, but bring more files and their own dependency on zlib, while miniz is two files.
- **Each system's key store called directly.** Three implementations in `src/platform/` for what QtKeychain already wraps.

## Consequences

- The app carries a vendored C library, updated by hand.
- Linux builds need `libsecret-1-dev` from phase 2, in CI and on developers' computers.
