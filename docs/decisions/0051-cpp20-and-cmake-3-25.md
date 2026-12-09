# 0051. C++20 and CMake 3.25

- Status: Accepted
- Date: 2026-12-08

## Context

[Decision 0001](0001-qt6-in-its-own-repository.md) chose C++17, and the project asked for CMake 3.21. The app now checks for updates with `shared::update_check` from [personal-ai-shared](https://github.com/RangelReale/personal-ai-shared), the modules that the user's apps share ([decision 0052](0052-check-for-updates-with-personal-ai-shared.md)). That module asks for C++20 of every target that links it (`target_compile_features(... PUBLIC cxx_std_20)`), and its CMake project asks for CMake 3.25. The user's C++ rules (personal-rules) also make C++20 the standard for Qt apps.

## Decision

Build Mirante Pages as C++20 without compiler extensions, and require CMake 3.25. `CMakeLists.txt` and `CMakePresets.json` say so; `BUILDING.md` lists them.

## Alternatives

- **Keep C++17 and wrap the module**: only a small library builds as C++20 and hides `shared::update_check` behind a C++17 header of its own. It keeps the rest of the app as it was, but splits the build between two standards and duplicates the module's types. The user chose C++20.
- **Copy the module's code into the app as C++17**: loses the fixes that come with new tags of personal-ai-shared, which is why the module exists.

## Consequences

- Code may use C++20, such as designated initializers, `std::span` and three-way comparison.
- C++20 deprecates some C++17 code, such as capturing `this` implicitly with `[=]`; the build treats such warnings as errors in CI.
- A computer with CMake older than 3.25 cannot configure the project.
