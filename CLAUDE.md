# Claude Code instructions

Follow AGENTS.md as the authoritative shared instructions.

Read HANDOVER.md for current state and docs/INDEX.md for
relevant technical references.

Do not duplicate the shared rules here.

Ghidra (Claude Code specific): a SessionStart hook restores the
analysed project from the private cache in cloud sessions. If
`python3 tools/ghidra/cache.py status` shows `snapshots_error`,
attach `xulfr/caduceus-ghidra-cache` with push access (add_repo),
then run `cache.py ensure`. The workflow is in AGENTS.md.
