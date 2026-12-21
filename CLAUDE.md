# Claude Code instructions

Follow AGENTS.md as the authoritative shared instructions.

Read HANDOVER.md for current state and docs/INDEX.md for
relevant technical references.

Do not duplicate the shared rules here.

Private cache (Claude Code specific): the Ghidra project and the
MN10300 compiler come from `xulfr/caduceus-ghidra-cache`. If a restore
cannot reach it, attach it with push access (add_repo) and retry.
Project threads do not run the SessionStart hook that restores Ghidra,
so run `python3 tools/ghidra/cache.py ensure` when a task needs it.
