# Releasing raylib-bl

The [release workflow](../.github/workflows/release.yml) prepares a **draft** for a newly pushed `vMAJOR.MINOR.PATCH` or `vMAJOR.MINOR.PATCH-rc.N` tag, where `N` starts at 1. A tag is visible and installable as soon as it is pushed, even while the release is a draft. Create it only after review.

## Before tagging

1. Review compatibility, licensing and any changes to raylib or the toolchain. Update `package.blood`, `src/version.blood`, the README compatibility section and the [changelog](../CHANGELOG.md). Start the first changelog entry with `## 1.0.0` or `## 1.0.0-rc.2 — release candidate`, substituting the actual version. Include the complete user-facing notes in that section.
2. Run `make test-raymath` for changes to the [math implementation](../src/math). When upgrading raylib, follow the [raymath compatibility checklist](../compat/raymath/6.2/README.md#upgrading); move only the compatibility review and mapping, not the implementation or tests. Run `make check-api BACKEND=memory`. Review the declaration diff before using `make update-api BACKEND=memory`. Merge the reviewed changes into `main` and require **CI passed** on that commit, including workspace and locked Git installations on Linux and Windows.
3. On Linux, from a clean checkout of that commit with the pinned raylib repository available, run:

   ```sh
   make release-preview BACKEND=memory
   (cd .native/release && sha256sum -c SHA256SUMS)
   ```

   This tests the compressed source and a local Git dependency at `HEAD` in both profiles. It writes `raylib-bl-<version>.tar.gz`, `SHA256SUMS` and `notes.md` to `.native/release/` without creating a tag or contacting GitHub. Inspect the notes and the archive named in `SHA256SUMS`. The preview cannot verify a public tag that does not exist yet.

## Create the draft

Protect `main` and restrict creation, movement and deletion of `v*` tags to trusted maintainers. The repository must allow GitHub Actions to create draft releases, and its source must be publicly fetchable without credentials. With approval, push **only** the intended tag. For example:

```sh
git tag -a v1.0.0-rc.2 -m 'raylib-bl 1.0.0-rc.2'
git push origin refs/tags/v1.0.0-rc.2
```

GitHub checks the version and requires the tagged commit to be on `main`. It reruns [CI](../.github/workflows/ci.yml), generates a prefixed source archive with `git archive` and `gzip -n`, then builds and renders from that archive and a fresh `blood pkg add --tag` installation from GitHub. The locked revision must be the tested commit. Only the final job can write a draft. It checks the artifact, verifies the remote tag has not changed and refuses to replace an existing release or draft. No personal access token is needed.

## Publish by hand

Open the draft in GitHub Releases. Verify the tag, commit, notes and links, the **pre-release** setting for `-rc.N`, and the two attachments: the versioned source archive and `SHA256SUMS`. Download both and run `sha256sum -c SHA256SUMS`. The checksum applies to the attached archive, not GitHub’s automatically generated source links. Builds still need the pinned raylib source; no native binaries or upstream checkout are bundled.

Publish only after approval. If verification fails, inspect the run before retrying. An upload failure can leave a partial draft: inspect and resolve it manually before a rerun. Never move a public tag to fix the source; prepare a new version instead. Stable releases also require a fresh tag and manual publication.
