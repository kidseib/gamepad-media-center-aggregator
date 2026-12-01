# Releasing PS4flix

Cinema's releases are PS4 packages published from `kidseib/gamepad-media-center-aggregator` under
`cinema-v*` tags. The workflow is `.github/workflows/cinema-ps4.yml`.

## Why the tag prefix matters

GMCA publishes `vX.Y.Z` tags whose packages carry title id `GMCA00000`. Cinema's packages carry
`GMCX00000`. If Cinema ever shipped under a plain `v*` tag, two things would break at once: the
in-app updater could pick a GMCA package (`release_channel::isCinemaTag` is the guard), and a
release page would mix two products. **Never tag Cinema without the `cinema-` prefix.**

## Steps

1. **Changelog.** Add a `## [X.Y.Z]` section at the top of `CHANGELOG-CINEMA.md` — for a
   prerelease use the full version, e.g. `## [2.0.0-alpha.2]`. That section becomes the release
   body.
2. **Version.** Bump `VERSION_MAJOR/MINOR/ALTER` in `CMakeLists.txt`. The tag's version (after
   `cinema-v`) must equal it or start with it plus `-`.
3. **Package version.** Bump `VITA_VERSION` (the PS4 package version argument) so the console
   never sees a version go backwards.
4. **Commit** as `chore(release): cinema-vX.Y.Z`.
5. **Tag and push:**
   ```sh
   git tag -a cinema-vX.Y.Z <validated-commit> -m "PS4flix X.Y.Z"
   git push origin cinema-development
   git push origin cinema-vX.Y.Z
   ```
   (In this environment, pushes go through the GitHub integration rather than shell credentials.)
6. **Watch the run.** Two jobs: `build-ps4` builds and stages the assets; `release` publishes them
   and then checks the package and `SHA256SUMS.txt` are attached.
7. **Verify the release** before announcing it:
   - the release exists, is marked prerelease for `-alpha`/`-beta` tags,
   - the assets are exactly one versioned `PS4flix-PS4-X.Y.Z.pkg` and `SHA256SUMS.txt`,
   - `SHA256SUMS.txt` matches the uploaded package,
   - the notes contain the changelog section and the install steps.

## Guards already in the workflow

- Tag/`CMakeLists.txt` version mismatch → build fails, nothing is published.
- Missing changelog section → build fails.
- The package and checksum must both be present. A second package fails validation.
- `make_latest: false`: a Cinema prerelease never becomes the "latest" release, so it cannot
  shadow anything else in the repository's release list.

## What a release note must say

- What changed, in user terms.
- How to install (USB → Package Installer), and that Cinema coexists with GMCA.
- Honestly, what was and was not verified. If no console ran the build, the notes say so.

## If CI cannot build

Record the failure in `docs/BACKLOG.md` with the exact error and the step that failed, and keep
working on what does not need a package. Do not hand out a build that was never produced.
