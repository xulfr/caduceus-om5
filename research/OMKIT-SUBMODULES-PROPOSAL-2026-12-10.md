# OMKit submodules: a proposal for the OMKit owner (2026-12-10)

Written for the OMKit owner after their reply of 2026-12-10 (lazy loading "a good idea"; modules must stay isolated;
"submodules ... enabled/disabled only in parent's module context ... the modules architecture become tree-view").
Host reading of OMKit 0.2.0 (`src/core/module.c`, `event.c`) and of Caduceus's CADCOLOR build. Nothing here has run
on a camera.

## The idea in one paragraph

A **submodule** is an `.OMM` file that only its **parent** module can load, at any time the parent chooses (at boot,
after ready, or on first use). The parent gives it a table of functions; the submodule gives one back. Nothing else can
see or call it. If the parent is off, its submodules are off. If a submodule fails to load, the parent keeps running
without it. Top-level modules stay exactly as today: isolated, and enabled or disabled by the user in `[modules]`.

```
core
├── CREATPRF
├── CADCOLOR            (picture path: tables, looks in force, effects)
│   └── STUDIO          (loaded on first use: library, editor, drawing)
└── FILMLOOK
    └── (its data or a large part, loaded on first use)
```

## Why a submodule does not weaken isolation

- **Only the parent reaches it.** The core gives the submodule's table to its parent and to nobody else. Two top-level
  modules still cannot call each other.
- **Off with its parent.** The user's switch is the parent's: `[modules] CADCOLOR = off` turns STUDIO off too.
  `[CADCOLOR] STUDIO = off` turns off only the submodule (the parent must then work without it, which it must do anyway
  in case loading fails).
- **No firmware hooks of its own.** A submodule cannot call `ev_register` or install hooks (the core already refuses
  `ev_register` after `ev_activate`). The parent registers every event at boot as today and passes what it wants to the
  submodule. So loading a submodule late installs nothing in the running firmware: it only copies code into the arena,
  relocates it, syncs the cache and calls its init, as `load_file` already does at boot.
- **Memory apart from the parent's.** The submodule has its own memory owner (limit `[PARENT] NAME_memory =`), so a
  submodule that fails is freed without touching its parent's memory.

## Core API sketch (names open)

```c
/* Load MODULES\<PARENT>\<NAME>.OMM (or MODULES\<NAME>.OMM, a choice for the owner) for the calling module.
 * mine: the parent's table for the submodule (any layout the two agree on, with a version word first).
 * *theirs: the submodule's table, from its init. Core task only, any time after the parent's module_init.
 * 0; -1 off in OMKIT.INI; -2 no file / damaged; -3 no memory; -4 the submodule's init failed (unloaded) */
int (*sub_load)(omk_mod *parent, const char *name, const void *mine, const void **theirs);

/* The submodule's entry: its module_init, with the parent's table and its own table to return
 * (mkmod and module.ld unchanged: the same symbol) */
int module_init(const omk_api *api, omk_mod *self, const void *parent_table, const void **my_table);
```

- The submodule gets its own `omk_mod` (its name for the log, its resources, its store if it asks for one), marked as a
  child of the parent.
- Of `omk_api`, it may use what needs no hook: files, store, memory, log, UI drawing, settings reads and writes, ISP
  tables. The core refuses event registration (as after boot today) and the "install once at init" services
  (`isp_register`, profile service ownership...) unless the owner prefers to let a child share its parent's ownership.
- Optional: `sub_unload` (frees the image once the parent says nothing of the child's runs: in practice "never" for a
  first version).

## What it gives Caduceus (measured from the build, estimated for the camera)

CADCOLOR 0.13 is one 116 KB file with about 167 KB of `bss`. Most of it is Studio:

| Part | Code | RAM (bss) | Needed at boot? |
|------|------|-----------|-----------------|
| Picture path: colour tables, looks and recipes in force, effects, C1-C4 recall | about 25-30 KB | about 30 KB | yes |
| Studio: library, editor, drawing, fonts, mono UI | about 85 KB | about 140 KB (two 47 KB library copies, frame buffers) | no |

Round 12's boot log: CADCOLOR load 139-170 ms, init 45-90 ms, out of about 2.4 s to ready. With STUDIO as a
submodule, the boot reads a file about a quarter the size and leaves about 140 KB of the arena free until Studio is
opened (or until the camera has been idle a few seconds after ready, if we preload).

## For FILMLOOK

The same call covers "lazy loading FILMLOOK's data": either a data-only submodule, or simply resources marked
on-demand (`OMM_RES_ONDEMAND`, already in 0.2.0) read when first needed. A submodule is worth it when it is **code**
that most sessions never run.

## Questions for the OMKit owner

1. File place: `MODULES\CADCOLOR\STUDIO.OMM` (a folder per parent) or `MODULES\STUDIO.OMM` with a parent field in the
   header?
2. Config: `[CADCOLOR] STUDIO = off`, or a `[CADCOLOR.modules]` section?
3. Should a child ever register events itself (only during the parent's boot load), or always go through its parent?
4. API numbering: Caduceus is on 0.2.0 with its own APIs 21-42 (they collide with 0.3.0's 21+). If you design
   `sub_load` upstream, we would rather follow your numbering than ours.

## What Caduceus would do

- Prototype done (2026-12-10): core patch 0043 in Caduceus's queue (API 43 `sub_load`, `module.c`
  `module_sub_load`), host tests `loader: sub` and `loader: subfail` (load at init and later, asked twice, off, missing,
  damaged, wrong name, init failing and not retried, its own memory limit, no events / store / power handler, one level,
  stopped with a failing parent). Next: split CADCOLOR into CADCOLOR + STUDIO.
- Keep it easy to drop for the upstream version once there is one.
- Camera check: boot time and arena use with and without Studio opened; Studio's first open time.
