# Work in progress, not applied

- `loader-split-views-2026-12-03.patch`: the loader writes table entries above DbgSup's protected range
  (`0x60cbe800`) through the cached view, and cleans and invalidates them with `0x60844232`. Entries inside the
  range are still written uncached and dropped with `0x608442e6`. The emulator tests are updated to match.
  - It was written after `diag2b`, `diag2g` and `diag2k` restarted the camera.
  - It is paused because `diag2j`, which writes only inside the protected range, passed once and then looped.
  - The owner is re-testing `stage1` five times to see whether the fault is the write at all
    (`releases/v0.4.0-dev1/README.md`).
  - Not built: `patch.json`'s loader hashes are not re-recorded.
