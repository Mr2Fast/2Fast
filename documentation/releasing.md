# Releasing

Releases are built and published by the [Release workflow](../.github/workflows/release.yml) when a version tag is pushed. Nothing is uploaded by hand.

## Versioning

2Fast follows [Semantic Versioning](https://semver.org). While the version is below 1.0, a minor bump (0.5.0) adds features and a patch bump (0.4.2) only fixes things.

## Steps

1. Make sure `main` is green in CI.
2. In `CHANGELOG.md`, rename `## [Unreleased]` to the new version and date, and add a fresh empty `## [Unreleased]` above it:

   ```md
   ## [Unreleased]

   ## [0.4.2] - 2026-12-24
   ```

   Update the link references at the bottom of the file:

   ```md
   [Unreleased]: https://github.com/Mr2Fast/2Fast/compare/v0.4.2...HEAD
   [0.4.2]: https://github.com/Mr2Fast/2Fast/compare/v0.4.1...v0.4.2
   ```

3. Set the same version in `CMakeLists.txt`:

   ```cmake
   project(2Fast VERSION 0.4.2 LANGUAGES CXX)
   ```

4. Preview the release notes:

   ```powershell
   .\scripts\release-notes.ps1
   ```

   This writes `bin/dist/release-notes.md` and fails if the changelog has no entry for the version.

5. Commit, then tag and push:

   ```powershell
   git tag -a v0.4.2 -m "2Fast 0.4.2"
   git push origin main v0.4.2
   ```

## What the workflow does

1. Checks that the tag matches the version in `CMakeLists.txt`. A mismatch stops the release.
2. Builds the Release configuration and runs every test.
3. Packages `2Fast-<version>-windows-x64.zip` with `2Fast.asi`, `2FastLoader.exe`, `INSTALL.md`, `CHANGELOG.md`, `LICENSE.txt` and `THIRD_PARTY_NOTICES.md`.
4. Writes release notes from the version's changelog section, install steps and SHA-256 hashes.
5. Publishes the GitHub release with the zip, a loose `2Fast.asi` and `2FastLoader.exe` for quick updates, `SHA256SUMS.txt` and `update.json`.

`update.json` is what the in-game updater reads. It holds the version, the SHA-256 of the loose `2Fast.asi`, and the VISE ABI and game build from `FAST_VISE_ABI_MAJOR`, `FAST_VISE_ABI_MINOR` and `FAST_GAME_BUILD` in `CMakeLists.txt`. Players are only offered a release whose ABI and game build match their setup, so change those values in `CMakeLists.txt` when 2Fast moves to a new VISE ABI or game build. A release without `update.json` is never offered.

## Fixing a failed release

If a step fails before publishing, fix the problem on `main`, then move the tag to the fixed commit:

```powershell
git tag -fa v0.4.2 -m "2Fast 0.4.2"
git push origin v0.4.2 --force
```

Only do this if the release was never published. To rebuild a release that already exists, delete the release on GitHub (keep the tag), then run the Release workflow from the Actions tab with the tag as input.
