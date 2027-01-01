# Releasing raylib-bl

The [release workflow](../.github/workflows/release.yml) prepares a **draft** for a newly pushed `vMAJOR.MINOR.PATCH` or `vMAJOR.MINOR.PATCH-rc.N` tag, where `N` starts at 1. A tag is visible and installable as soon as it is pushed, even while the release is a draft. Create it only after review.

## Before tagging

For 1.0, check any further API changes against the [RC6 freeze decisions](v1-readiness.md).

1. Review compatibility, licensing and any changes to raylib or the toolchain. Check the [workspace](../README.md#local-workspace) and [Git installation](../README.md#git-dependency) instructions with the pinned compiler **from the consumer directory**. Verify both without a separate raylib checkout.
2. Update `package.blood`, `src/version.blood`, the README compatibility section and the [changelog](../CHANGELOG.md). Replace the unreleased summary with the first version heading (for example, `## 1.0.0` or `## 1.0.0-rc.6 — release candidate`). The [notes generator](../tools/release.blood) requires the exact manifest version as the first `##` entry and includes only that section. Include any migration steps in the changelog entry.
3. Run `make test-raymath` for changes to the [math implementation](../src/math). When upgrading raylib, follow the [raymath compatibility checklist](../compat/raymath/6.2/README.md#upgrading); move only the compatibility review and mapping, not the implementation or tests.
4. Run `make check-api BACKEND=memory` and compare `api/raylib.txt` with the last published tag as well as the working tree. Review fields, defaults, variants, borrows, effects, failures and documented input limits before using `make update-api BACKEND=memory` for intentional changes.
5. Merge the reviewed changes into `main` and require **CI passed** on that commit, including workspace and locked Git installations on Linux and Windows.
6. On Linux, from a clean checkout of that commit, run:

   ```sh
   make release-preview BACKEND=memory
   (cd .native/release && sha256sum -c SHA256SUMS)
   ```

   This tests the compressed source and a local Git dependency at `HEAD` in both profiles. It writes `raylib-bl-<version>.tar.gz`, `SHA256SUMS` and `notes.md` to `.native/release/` without creating a tag or contacting GitHub. Inspect the notes and the archive named in `SHA256SUMS`. The preview cannot verify a public tag that does not exist yet.

## Create the draft

Protect `main` and restrict creation, movement and deletion of `v*` tags to trusted maintainers. The repository must allow GitHub Actions to create draft releases, and its source must be publicly fetchable without credentials. After approval, set `version` to the reviewed version without its leading `v`. From the verified commit, push **only** that tag:

```sh
git tag -a "v${version:?Set the approved version}" -m "raylib-bl $version"
git push origin "refs/tags/v$version"
```

GitHub checks the version and requires the tagged commit to be on `main`. It reruns [CI](../.github/workflows/ci.yml), generates a prefixed source archive with `git archive` and `gzip -n`, then builds and renders from that archive and a fresh `blood pkg add --tag` installation from GitHub. The locked revision must be the tested commit. Only the final job can write a draft. It checks the artifact, verifies the remote tag has not changed and refuses to replace an existing release or draft. No personal access token is needed.

## Publish by hand

Open the draft in GitHub Releases. Verify the tag, commit, notes and links, the **pre-release** setting for `-rc.N`, and the two attachments: the versioned source archive and `SHA256SUMS`. Download both and run `sha256sum -c SHA256SUMS`. The checksum applies to the attached archive, not GitHub’s automatically generated source links. The source archive must contain the [pinned raylib sources and license](../vendor/raylib/UPSTREAM.md) and the compatibility patches, but no compiled native libraries.

Publish only after approval. If verification fails, inspect the run before retrying. An upload failure can leave a partial draft: inspect and resolve it manually before a rerun. Never move a public tag to fix the source; prepare a new version instead. Stable releases also require a fresh tag and manual publication.
