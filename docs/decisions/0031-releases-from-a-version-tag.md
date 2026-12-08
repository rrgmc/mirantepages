# 0031. Releases from a version tag, built and signed on GitHub Actions

- Status: Proposed
- Date: 2026-12-07

## Context

The packages need a place to be built and published. The macOS package must be signed with a Developer ID and notarised, or macOS refuses to open it. Mirante builds its releases on GitHub Actions, signs the macOS app in a separate job that holds the secrets (its decisions 0101 and 0126), and tags releases when `VERSION` rises.

## Decision

- Pushing a tag `vX.Y.Z`, or `vX.Y.Z-rc.N` for a prerelease, starts the release workflow. X.Y.Z must equal `VERSION`, or the workflow fails. The tag is pushed by hand.
- The workflow builds the extension once, then builds, tests, installs and checks the app on the three systems. Linux and Windows make their packages there.
- A separate macOS job, in the GitHub environment `release`, takes the installed bundle, signs it, makes the `.dmg` and notarises it. It runs nothing from the build. The secrets keep Mirante's names: `MACOS_CERTIFICATE_P12`, `MACOS_CERTIFICATE_PASSWORD`, `NOTARY_API_KEY`, `NOTARY_API_KEY_ID` and `NOTARY_API_ISSUER`. Without them, the bundle is signed ad hoc.
- The macOS app is universal, for Apple silicon and Intel.
- The Windows setup is not signed, as Mirante's is not.
- The last job makes a draft GitHub release with the three files and the notes from `CHANGELOG.md`. The user publishes it after the checks by hand.
- The workflow can also be started by hand on any branch, to make packages as artifacts without a release.

## Alternatives

- **A tag made by a workflow when `VERSION` rises on `master`**, as Mirante does. It needs pull requests and changelog fragments, which this repository does not use yet.
- **Signing in the build job.** The build runs npm packages and the whole build, so the signing secrets would be within reach of more code.
- **Signing the Windows setup.** It needs a certificate or Azure Trusted Signing and more secrets. SmartScreen warns until then.

## Consequences

- A release is: raise `VERSION`, write its `CHANGELOG.md` section, push the tag, check the draft, publish it.
- The user creates the `release` environment and its secrets once.
