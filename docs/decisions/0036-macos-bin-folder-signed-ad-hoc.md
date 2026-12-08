# 0036. The macOS copy in the bin folder is signed ad hoc

- Status: Proposed
- Date: 2026-12-08

## Context

[Decision 0028](0028-bin-folder-as-in-mirante.md) makes a copy of the app in `<build>/bin` with `macdeployqt`, and leaves the macOS copy unsigned. `macdeployqt` changes the Qt libraries and plugins it copies into the bundle, which breaks the signatures the linker gave them. macOS on Apple silicon kills a process that loads code with a broken signature, so the copy crashed at start while Qt loaded its platform plugin, `libqcocoa.dylib` ("Code Signature Invalid").

## Decision

After `macdeployqt`, each build signs the copy in `bin` ad hoc with `tools/sign-macos.sh` and the identity `-`, as the install already does. This replaces the last sentence of decision 0028. The built bundle in `<build>/src` is not changed.

## Alternatives

- **`macdeployqt -codesign=-`.** It signs the libraries, but not the native messaging host with its own identifier, as `tools/sign-macos.sh` does.
- **Sign with a certificate, as Mirante does with `MIRANTE_MACOS_SIGN_IDENTITY_USED`.** It lets the keychain know each build as the same app, which Mirante Pages does not need yet.

## Consequences

- The copy in `bin` starts on macOS, and Chrome can start its host.
- Each build that changes the app or the host takes a few seconds more on macOS, to sign the bundle.
