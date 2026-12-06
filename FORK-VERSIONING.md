# Fork versioning

Telegram uses `UPSTREAM-forkREBASES.HISTORY_REWRITES.COMMITS-BUILD`,
starting at `7.4.7-fork0.0.0-0`. The build version appears in About,
the startup log and `Telegram --version`. Telegram reads the upstream
protocol, update and package version numbers from `Telegram/build/version`
and `Telegram/SourceFiles/core/version.h`.

- `FORK-BASE` pins the upstream commit. `COMMITS` counts the first-parent
  commits after that boundary.
- `FORK-VERSION` records the upstream version and two manually maintained
  counters. Its final zero is the placeholder for `COMMITS`.
- `REBASES` counts completed ports to a new upstream base.
  `HISTORY_REWRITES` counts deliberate reconstructions of the whole fork
  patch stack. `FORK-HISTORY.json` records the initial values and later events.
- The `Telegram` build target reserves `BUILD` before embedding its version.
  Each source commit starts at zero. Rebuilds from the same commit advance
  its counter, including builds with uncommitted changes. Parallel build
  directories share the locked state in `build/build-number*`.

Record a completed port to a new upstream base or a whole-stack reconstruction
with the same commands used by the other forks.

```sh
python3 scripts/fork_version.py rebase --base UPSTREAM_COMMIT --upstream UPSTREAM_VERSION
python3 scripts/fork_version.py history
```

`python3 scripts/fork_version.py source` prints the source version, full Git
commit and dirty state. For a Git-free source export, save that JSON as
`SOURCE-VERSION.json` in the exported root. Set `BUILD_COUNTER_FILE` to the
checkout's `build/build-number` when that export should share its build sequence.
The build places `BUILD-VERSION`, `BUILD-VERSION.json` and the source provenance
files in `Telegram/gen/fork_version/<configuration>` under the build directory.
