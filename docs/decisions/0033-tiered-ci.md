# 0033. Tiered CI: Linux on a branch, every system on master

- Status: Superseded by 0108
- Date: 2026-12-08

## Context

CI built and tested the app on macOS, Windows and Linux for every push that changed more than documentation. macOS and Windows runners cost far more than Linux ones and take longer, and most changes break all three systems or none. The `personal-rules` plugin, which sets the repository rules, makes tiered CI the default.

## Decision

- A reusable `changes` job from `personal-rules` classifies each run: documentation, version-only or code; whether the app's code or only the extension changed; and which system's own files changed.
- A push to a branch other than `master`, and later a pull request, builds and tests on Linux only, plus a system whose own files changed (the `platforms` rules in `ci.yml`).
- A push to `master`, a run started by hand, a change to a workflow or to `CMakePresets.json`, and the pull request label `ci:full` build every system.
- The extension job runs when the extension or the app's code changed, since the app's jobs install its build. A change to the extension alone builds no app.
- Documentation, `Taskfile.yml`, and the scripts that only a release or a developer runs (`tools/*-macos.sh`, `tools/make-icons.mjs`) build nothing.
- One job, `CI result`, needs every other job and fails when any of them failed, so a future branch protection needs only that check.
- The release workflow keeps building and testing on every system itself, as decision 0031 says, so it does not run CI first.

## Alternatives

- **Every system on every push**, as before. Safest, but most of the runner time goes to macOS and Windows runs that find nothing new.
- **Workflow `paths` filters per system.** They cannot express "this system's files changed" for a matrix, and they leave a required check pending.

## Consequences

- A change that breaks only macOS or Windows from shared code shows on `master`, after the merge, unless the branch was pushed with a workflow change or was run by hand. A red `master` run is fixed first.
- Code that only one system compiles should live in files of its own, so the `platforms` rules can see it.
