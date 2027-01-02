#!/usr/bin/env python3
"""Which OM-Emu cases a change needs (docs/TESTING.md, "A trial card"). Reads what changed since the last tested commit
and prints the cases and the commands. It runs nothing.

    python3 omkit/emu/pick.py [--since COMMIT]

COMMIT defaults to HANDOVER.md's "Emulator-tested to" line. Uncommitted changes count, untracked files do not. In cadcolor
a change is placed by the function (or table) it is in. Every pick has the SMOKE cases; one that no rule places gets WIDE,
a case or two a screen. The whole set is `run_strip.py --all`, for when most screens are rebuilt or the owner asks.
A function that the rules place wrongly, or not at all: put it right in AREAS."""
import argparse
import json
import re
import subprocess
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
CAD = 'omkit3/modules/cadcolor/'
SMOKE = 'looks-tabs apply saves'
WIDE = SMOKE + (' hsl-number mono-tools stock-settings touch-more grade-hue-touch menu-shooting first-tool gen-options gen-row-ends gen-wb'
                ' gen-detail gen-base gen-fast')
# the name of what changed in cadcolor (the first that matches): its strip cases
AREAS = [(re.compile(f'^(?:{names})$'), cases) for names, cases in (
    (r'ph_\w+|ph|photo|su_photo|strip_wake', 'gen-photo gen-photo-none'),     # D118: a saved photo in place of Live View
    (r'note_\w+|own_(shift|of)|shift_of|rest_from|look_wb_of|pn_\w+|PN_\w+|enum pn_whole|tables_refused|base_set', 'apply gen-photo'),    # D130: the recipe in the photo; its own runs are raw_edit.py's
    (r'(gr|grp|nav|lib_order|del|came)_\w+|(GR|NAV|IT|NK)_\w+|struct (gr_item|groups|nav_view).*', 'gen-groups gen-films gen-more-undo-fav gen-lists gen-options-mono'),   # D430 to D433: groups, Remove, Restore
    (r'(np|NP|su_part)_\w+|np', 'gen-parts gen-base'),      # D434: Base's Parts
    (r'(sg|SG)_\w+', 'gen-row-ends gen-row-under first-tool gen-base gen-hsl-hue mono-tools'),   # D434: the places
    (r'(ff|FF)_\w+|ws_(part\w*|shown|edit|become)|sat_gain|gains_set', 'gen-films films-look-file gen-hsl-sat'),     # D341: a film's parts
    (r'sk_(ended|is_saving|jobs|waits?)|strip_(wake_in|key_end)', 'save-by-touch saves gen-photo'),     # D150: a write's end, with no key
    (r'sk_add\w*|add_strayed|so_item|SO_COUNT', 'gen-add gen-options gen-options-mono look-folder-om3'),    # D290: Add recipes, from the actions
    (r'colour_(bw|named|first)|mono_lib_sync', 'gen-films gen-add saves gen-looks-mono'),    # D290, D292
    (r'dial_lists|tab_order|art_tab|tab_item', 'gen-lists unticked-modes'),
    (r'\w*film\w*|bank_n|own_cells', 'gen-films films-look-file carried-film'),             # D111: the Film list, the films' tables
    (r'notice|recipes_(damaged|kept\w*)|kept_\w+', 'damaged'),        # D333
    (r'bring_\w+|recipes_newer|SB_BRING|(rf|bw)_\w+|RF_\w+|recipes_\w+', 'newer-add newer-leave gen-starters saves gen-saves-each-way gen-options-mono'),    # D270, D272
    (r'foreign_looks|folder_looks|cards|bank_\w+|BANK_\w+|(om3|ep7|OM3|EP7|lb|notes_parse)_?\w*|#include "omk_cardread\.h"',
     'look-folder-om3 look-folder-ep7 films-look-file gen-add gen-starters newer-add saves'),
    # stripui.h, what is drawn; the classic panels
    (r'su_hsl|su_cols', 'hsl-number gen-hsl-sat'),
    (r'su_(curve\w*|contrast|tone)|tone_channel', 'gen-tone-rgb gen-tone-red'),
    (r'su_(grade|wheel)|s\w+_wheel(_at)?|zone_row|grade_zone', 'grade-hue-touch gen-grade-sat gen-grade-lum'),
    (r'su_wb|ws_wb_\w+|wb_\w+|preview_wb', 'gen-wb'),
    (r'su_mix', 'gen-mix'),
    (r'\w*iso(_\w+)?|IH_\w+', 'recipe-iso recipe-iso-mono'),           # D230: a recipe's own ISO
    (r'su_detail|su_tiles|grain_types|sharp_of', 'gen-detail gen-fx-colour'),
    (r'su_effects|effects_of|fx_send', 'gen-effects gen-fx-colour'),
    (r'su_(base|share|look_line)|sk_cycle|ws_blend_out|ws_cycle', 'gen-base gen-mono-base'),
    (r'su_mono_(shape|tile)', 'gen-looks-mono'),
    (r'su_mono\w*|sk_mono_\w+|mono_(fx_\w+|range|step|dial|reset_tool|effect\w*|filter_place|strength_control)',
     'mono-tools gen-mono-tone gen-mono-filter gen-fx-mono'),
    (r'su_(stock_ed)|sk_se_\w+|se_\w+|stock_edit\w*', 'stock-settings gen-stock-vivid gen-stock-popart'),
    (r'su_(tab|way|rule|views)|SU_GREY|SU_LISTS', 'looks-tabs touch-more gen-row-ends gen-tone-rgb'),       # D321: the white tab, the grey ones
    (r'su_(modes|scene\w*|graded|fill)|stock_\w+|art_(scan|seen)|lib_(stock|mode|family|no_art)\w*|mode_\w+', 'gen-looks-stock stock-settings gen-stock-none unticked-modes'),
    (r'su_(looks|look|tabs|list_top|pick_tab|pick_hits|list_fold|colour_tile|shape|title|item_words)|sk_(recipes|tab|listing|lib|item)|lib_\w+|colour_favs?',
     'gen-lists gen-looks-colour gen-looks-mono'),
    (r'su_(explain|of)|sk_(new_from|new|do|along)|open_new|new_name|name_after', 'gen-options gen-options-mono gen-row-ends'),
    (r'su_card|su_and_border', 'looks-tabs gen-recipe-ok gen-row-ends'),
    (r'sk_more', 'gen-row-ends stock-settings'),
    (r'su_cover|sk_(play|hidden|woke)|SH_\w+|play_\w+', 'play-hides'),    # D460: Play hides Studio
    (r'su_name|sk_(save_name|name_from|same)|take_name|name_open', 'gen-more-name gen-more-name-touch'),
    (r'su_ask|sk_delete', 'gen-ok-after-delete gen-options'),
    (r'su_copy|sk_copy|ws_paste|paste_next', 'gen-more-copy'),
    (r'su_settings|home\w*|palette_\w+|studio_palette\w*', 'gen-more-settings'),
    (r'su_(places|shorts|used|place|count_of|rail|bare|mark|row_at|keep|over)|SU_RAIL|sk_(went|usual|go|to_rail|enter|back|places?)', 'gen-ok-rail gen-row-ends gen-row-under mono-tools first-tool'),
    (r'su_(icon|sign|sized)|#define RAIL_.*', 'gen-ok-rail mono-tools gen-more-copy touch-more'),     # D320: the tools' signs
    # stripkeys.h, the keys; cadcolor.c, what they do
    (r'sk_(menu|leave|over|to_looks)', 'menu-shooting gen-saves-each-way'),
    (r'sk_(edit|fresh)|SK_FIRST', 'first-tool gen-options gen-options-mono'),
    (r'sk_(ok|busy)|look_ok|applied_done|(shelf|home|mono)_apply|apply_recipe|cp_\w+|mp_\w+', 'apply gen-apply-mono gen-ok-after-edit gen-ok-after-saveas'),
    (r'sk_(trash|changed)|ws_(trash|reset\w*)', 'saves gen-more-undo-fav gen-hsl-sat'),
    (r'sk_(tap|value)|strip_touch\w*|su_bar_hit|studio_touch', 'touch-more grade-hue-touch gen-more-name-touch gen-wb'),
    (r'sk_(turn|pick|updown)', 'gen-fast hsl-number mono-tools stock-settings gen-base'),
    (r'sk_info', 'looks-tabs gen-saves-each-way hsl-number'),
    (r'persist_library|mono_persist|ws_(save_apply|commit\w*|discard)|collect_\w+|archive_job|job_claim|CLAIM_CUT|queue_library|mono_queue_save|sync_copies',
     'saves gen-saves-each-way gen-options-mono'),
    (r'publish_tables|publish|dirty|live_\w+|show_(job|now|soon)', 'apply hsl-number gen-fast grade-hue-touch gen-films gen-mono-tone'),  # D160, D161
    (r'save_waits|persist_due|mono_due|ws_id|ws_open|mono_visit_open|strip_keys_in', 'saves gen-saves-each-way gen-ok-after-saveas gen-options-mono'),
    (r'renamed\w*|current_\w+|custom_\w+', 'saves apply gen-more-name'),   # D203
    (r'\w*aside\w*|(ws|mono)_again|ws_named|named_as|index_after|mono_(leave_for|ui_deleted)|#define DRAFTS.*', 'saves gen-saves-each-way gen-options-mono'),   # drafts.h, D188
    (r'tone_(set|of)|struct tone_of.*', 'apply hsl-number gen-films gen-tone-rgb gen-tone-red grade-hue-touch'),   # D191
    (r'(rec|rf)_\w+|mono_(read|write|slot|decode|newest)|read_slot', 'saves gen-saves-each-way gen-options-mono'),   # the recipe files, D190
    (r'held_name|same_name|state_put', 'saves apply gen-ok-after-saveas'),   # D163
    (r'raw_\w+|on_raw|fx_of', 'apply gen-fx-colour'),                      # rawedit.h; its own run is omkit/emu/raw_edit.py
    (r'(g|v|st|draw|mono_(chips|strip|row_text))_\w+|(sheet|edit|studio_edit|workspace|library|shelf)_\w+', 'gen-classic'),
)]
# cadcolor's files that only the photo uses (D118)
PHOTO, PHOTO_FILES = 'gen-photo gen-photo-none', {'photojpg.c', 'photojpg.h', 'photocol.c', 'photocol.h', 'photoshow.h', 'photoraw.h', 'photonote.c',
                                                 'photonote.h'}
# any other file the cards are built from: strip cases, run_pmto cases, run_scp cases
FILES = [(re.compile(f), cases) for f, cases in (
    (r'omkit3/ext/caddrv/fx\.c', ('gen-fx-colour', 'omkit-camera-stillsfx', '')),
    (r'omkit3/ext/caddrv/raw(shot|photo)?\.[ch]|omkit/emu/raw_edit\.py', ('apply', '', '')),   # and omkit/emu/raw_edit.py and studio_raw.mjs, their own runs
    (r'omkit3/ext/caddrv/stack\.[ch]|omkit/emu/focus_stack\.py', ('apply', '', '')),   # and omkit/emu/focus_stack.py, its own run
    (r'omkit3/ext/caddrv/prof\.c', ('apply gen-apply-mono unticked-modes', 'omkit-camera-card', 'studio-scp-dest')),
    (r'omkit3/ext/caddrv/draw\.c', ('menu-shooting', 'omkit-caddrawt-draw', '')),
    (r'omkit3/ext/caddrv/(visit|pmkey|main)\.[ch]', ('s1-call menu-shooting gen-evf', 'omkit-cadkeyt-keys omkit-camera-card',
                                                     'studio-scp-natural studio-scp-timeout')),
    (r'omkit3/ext/cadfind/|omkit/emu/find_(controls|frames|select)\.mjs', ('apply menu-shooting', 'omkit-camera-card', '')),   # and omkit/emu/find_controls.mjs, its own run
    (r'omkit3/ext/cadbird/|omkit/emu/(run_bird\.py|bird_af\.mjs)', ('apply', 'omkit-camera-card', '')),   # and omkit/emu/run_bird.py, its own run
    (r'omkit3/modules/cadnnt/|omkit/emu/(run_nnt\.py|nnt_safe\.mjs)', ('apply', 'omkit-camera-card', '')),   # and omkit/emu/run_nnt.py, its own run
    (r'omkit3/modules/cadwb/', ('', 'omkit-cadwb-wb', '')),
    (r'omkit3/modules/cadpmto/', ('', 'omkit-cadpmto', 'studio-scp-timeout')),
    (r'omkit3/modules/cadkeyt/', ('', 'omkit-cadkeyt-keys', '')),
    (r'omkit3/modules/caddrawt/', ('', 'omkit-caddrawt-draw', '')),
    (r'omkit3/(patches/|cards/|MODULES|UPSTREAM_MODULES|OMKIT_PIN|build\.py)', ('', 'omkit-camera-card', 'studio-scp-natural')),
    (r'omkit/emu/run_strip\.py|tools/dev/sess\.mjs|omkit/emu/pm_timer\.mjs', (SMOKE, 'omkit-camera-card', 'studio-scp-natural')),
    (r'omkit/emu/edp\.py', ('', 'omkit-caddrawt-draw', 'studio-scp-natural')),
    (r'omkit/emu/run_pmto\.py', ('', 'omkit-camera-card', '')),
    (r'omkit/emu/run_scp\.py', ('', '', 'studio-scp-natural')),
)]
# a core patch, by the OMKit files it touches: cases of OM Kit's own tests/emu/emu.py
OMKIT = [(re.compile(f), cases) for f, cases in (
    (r'src/core/prof\.c|pictprof\.c', 'prof profsafe profback profedit'),
    (r'src/core/(power|main)\.c', 'pending leverhold'),
    (r'src/core/(log|store|ini)\.c', 'nofile again'),
    (r'src/core/module\.c|src/modules/', 'mod modagain modfail'),
    (r'src/ext/|src/core/(ext|hook|broker)\w*\.c', 'ext'),
    (r'editor\.c|/drawx/', 'drawstrip drawfull drawendhalf'),
    (r'src/core/(grain|lens|fx\w*|isp|still\w*)\.c', 'filmprof fx filmoptics'),
)]
# OM Kit's cases that exist for the release build only (its cases.py, "kinds"): in the debug build they fail
RELEASE = {'fx'}
NOT_RUN = re.compile(r'/tests/|\.md$|^omkit3/(upstream/|pack-card\.py)|/VERSION$')
BUILT = re.compile(r'^omkit3/|^omkit/emu/|^tools/dev/sess\.mjs$')


def git(*a):
    return subprocess.run(['git', '-C', str(ROOT), *a], check=True, stdout=subprocess.PIPE).stdout.decode('utf-8', 'replace')


def tested():
    m = re.search(r'Emulator-tested to[^`]*`([0-9a-f]{7,40})`', (ROOT / 'HANDOVER.md').read_text(encoding='utf-8'))
    if not m:
        raise SystemExit('HANDOVER.md has no "Emulator-tested to" line: give --since COMMIT')
    return m.group(1)


def names_in(text):
    """[(line, name)] of every function and table that starts in column 0"""
    out = []
    for n, line in enumerate(text.splitlines(), 1):
        m = re.match(r'(?:[A-Za-z_][\w ]*[ *]+)(\w+)\s*(?:\(|\[|=|;|,)', line)
        if m:
            out.append((n, m.group(1)))
        elif re.match(r'(#|struct|enum|typedef)', line):
            out.append((n, line.split('/*')[0].strip()[:40]))
    return out


def changed_names(since, path):
    """What the changed lines are in, looked up on the side that has them; comments and blank lines do not count"""
    sides = {}
    try:
        sides['-'] = names_in(git('show', f'{since}:{path}'))
    except subprocess.CalledProcessError:
        sides['-'] = []
    f = ROOT / path
    sides['+'] = names_in(f.read_text(encoding='utf-8', errors='replace')) if f.exists() else []
    found, at = set(), {}
    for line in git('diff', '-U0', since, '--', path).splitlines():
        m = re.match(r'@@ -(\d+)(?:,\d+)? \+(\d+)', line)
        if m:
            at = {'-': int(m.group(1)), '+': int(m.group(2))}
        elif at and line[:1] in '+-':
            n, body = at[line[0]], line[1:].strip()
            at[line[0]] += 1
            if body and not re.fullmatch(r'/\*.*\*/|\*.*|//.*|[{}]+;?', body):
                found.add(next((name for k, name in reversed(sides[line[0]]) if k <= n), 'top of file'))
    return found


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--since')
    since = ap.parse_args().since or tested()
    have = {p.stem: json.loads(p.read_text()) for p in (HERE / 'strip').glob('*.json')}
    strip, pmto, scp, omkit, why = set(), set(), set(), set(), []
    files = [f for f in git('diff', '--name-only', since).splitlines() if BUILT.search(f) and not NOT_RUN.search(f)]
    own = [Path(f).stem for f in files if f.startswith('omkit/emu/strip/') and Path(f).stem in have]
    if len(own) <= 8:
        strip.update(own)
        why += [f'{c}: the case itself changed' for c in own]
    else:                                                    # the generator's work: what the change needs says the rest
        strip.update(WIDE.split())
        why.append(f'{len(own)} cases changed: one or two a screen, not all of them')
    for f in files:
        if f.startswith(CAD):
            by, unplaced = {}, []
            for name in sorted(changed_names(since, f)):
                cases = PHOTO if Path(f).name in PHOTO_FILES else next((c for r, c in AREAS if r.match(name)), None)
                by.setdefault(cases, []).append(name) if cases else unplaced.append(name)
            for cases, names in by.items():
                strip.update(cases.split())
                why.append(f'{Path(f).name} {", ".join(names)}: {cases}')
            if unplaced:
                strip.update(WIDE.split())
                why.append(f'{Path(f).name} {", ".join(unplaced)}: no rule, so WIDE')
            continue
        if f.startswith('omkit/emu/strip/') or f in ('omkit/emu/gen_strip.py', 'omkit/emu/pick.py'):
            continue
        cases = next((c for r, c in FILES if re.match(r, f)), (WIDE, 'omkit-camera-card', 'studio-scp-natural'))
        for to, c in zip((strip, pmto, scp), cases):
            to.update(c.split())
        why.append(f'{f}: ' + ('; '.join(c if c != WIDE else 'WIDE' for c in cases if c)))
        if f.startswith('omkit3/patches/') and (ROOT / f).exists():
            text = (ROOT / f).read_text(encoding='utf-8', errors='replace')
            touched = re.findall(r'(?m)^diff --git a/\S+ b/(\S+)', text)
            omkit.add('good')
            for r, c in OMKIT:
                if any(r.search(t) for t in touched):
                    omkit.update(c.split())
                    if 'filmprof' in c:
                        pmto.add('omkit-camera-stillsfx')
            omkit.update(re.findall(r'(?m)^\+    "([a-z0-9]+)": *(?:dict|\{)', text))
    print(f'Since {since}: {len(files)} files that the emulator runs\n')
    if not files:
        print('No emulator run needed.')
        return
    if any(f.startswith('omkit3/') for f in files):           # something on the card changed
        strip.update(SMOKE.split())
    missing = strip - set(have)
    if missing:
        raise SystemExit('no such strip case, put AREAS right: ' + ' '.join(sorted(missing)))
    print('\n'.join('  ' + w for w in why) + '\n')
    if strip:
        secs = sum(45 + 1.3 * len(have[c]['steps']) for c in strip)      # as measured on 4 cores
        print(f'{len(strip)} of {len(have)} strip cases, about {max(1, round(secs / 3 / 60))} min three at a time:')
        print('python3 omkit/emu/run_strip.py --emu EMU --img IMG --build BUILD --out OUT/strip --jobs 3'
              + ''.join(f' --case {c}' for c in sorted(strip)) + '\n')
    for n, to in (('pmto', pmto), ('scp', scp)):
        if to:
            print(f'python3 omkit/emu/run_{n}.py --emu EMU --img IMG --build BUILD --out OUT/{n}'
                  + ''.join(f' --case {c}' for c in sorted(to)))
    if omkit:
        for kind, cases in (('debug', omkit - RELEASE), ('release', omkit & RELEASE)):
            if cases:
                print(f'In BUILD/OMKit, OM Kit\'s own: python3 tests/emu/emu.py run --kind {kind} ' + ' '.join(sorted(cases)))


if __name__ == '__main__':
    main()
