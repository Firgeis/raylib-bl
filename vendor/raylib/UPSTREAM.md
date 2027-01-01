# raylib 6.2

`src/` and `LICENSE` are unmodified copies from [raysan5/raylib](https://github.com/raysan5/raylib/tree/02566453880e06bec97f5b8160fa6fe1e98397ca). The [wrapper patches](../../native/compat/6.2/README.md) apply only to disposable build copies. Keep upstream license headers and [third-party notices](../../THIRD-PARTY-NOTICES.md) intact.

| Upstream object | Git ID |
|---|---|
| Commit | `02566453880e06bec97f5b8160fa6fe1e98397ca` |
| `src` tree | `f120d4b8c80d837089b1c9cc36917dd6a6418c94` |
| `LICENSE` blob | `bc6f4b8519d759f7d8d64311ffeeb0423cf127a8` |

`make check-vendor` checks the commit and a sorted SHA-256 inventory of file names and bytes without requiring Git history or network access. The [Makefile](../../Makefile) also runs it before native builds and patch checks.

## Refreshing the snapshot

Follow the [upgrade review](../../AGENTS.md#versioning) first. From the wrapper root, export the reviewed commit from a separate upstream repository into an empty directory. Do not overlay a previous release: deleted files must disappear too.

```sh
pin=02566453880e06bec97f5b8160fa6fe1e98397ca
stage=$(mktemp -d)
git -c core.autocrlf=false -c core.eol=lf -C ../raylib archive --output="$stage/source.tar" "$pin" LICENSE src
tar -xf "$stage/source.tar" -C "$stage"
git -C ../raylib ls-tree "$pin" LICENSE src
(cd "$stage" && { echo "$pin"; find LICENSE src -type f -exec sha256sum -b {} + | LC_ALL=C sort; } | sha256sum)
```

Replace only `src/` and `LICENSE` with the exported files. Update this record, `RAYLIB_COMMIT` and `RAYLIB_SHA256` together. After staging, compare `git ls-tree "$(git write-tree)" vendor/raylib/LICENSE vendor/raylib/src` against the upstream object IDs above. Run `make check-patches` and the [release checks](../../docs/releasing.md).
