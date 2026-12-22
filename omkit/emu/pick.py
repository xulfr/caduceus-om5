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
WIDE = SMOKE + (' hsl-number mono-tools stock-settings touch-more grade-hue-touch menu-shooting first-tool gen-options gen-more-grid gen-wb'
                ' gen-detail gen-base gen-fast')
# the name of what changed in cadcolor (the first that matches): its strip cases
AREAS = [(re.compile(f'^(?:{names})$'), cases) for names, cases in (
    # stripui.h, what is drawn; the classic panels
    (r'su_hsl|su_cols', 'hsl-number gen-hsl-sat'),
    (r'su_(curve\w*|contrast|tone)|tone_channel', 'gen-tone-rgb gen-tone-red'),
    (r'su_(grade|wheel)|s\w+_wheel(_at)?|zone_row|grade_zone', 'grade-hue-touch gen-grade-hue gen-grade-lum'),
    (r'su_wb|ws_wb_\w+|wb_\w+|preview_wb', 'gen-wb'),
    (r'su_mix', 'gen-mix'),
    (r'su_(detail|grain|glow)|grain_types|sharp_of', 'gen-detail gen-fx-colour'),
    (r'su_effects|effects_of|fx_send', 'gen-effects gen-fx-colour'),
    (r'su_(base|share|look_line)|sk_cycle|ws_blend_out|ws_cycle', 'gen-base gen-mono-base'),
    (r'su_mono_(shape|tile)', 'gen-looks-mono'),
    (r'su_mono\w*|sk_mono_\w+|mono_(fx_\w+|range|step|dial|reset_tool|effect\w*|filter_place|strength_control)',
     'mono-tools gen-mono-tone gen-mono-filter gen-fx-mono'),
    (r'su_(stock_ed)|sk_se_\w+|se_\w+|stock_edit\w*', 'stock-settings gen-stock-vivid gen-stock-popart'),
    (r'su_(modes|scene\w*|graded|fill)|stock_\w+|lib_(stock|mode|family)\w*|mode_\w+', 'gen-looks-stock stock-settings gen-stock-none'),
    (r'su_(looks|look|tabs|count|list_fold|colour_tile|shape|title|item_words)|sk_(recipes|tab|listing|lib|item)|lib_\w+|colour_favs?',
     'gen-lists gen-looks-colour gen-looks-mono'),
    (r'su_(options|explain)|sk_(new_from|new|do)|open_new|new_name|name_after', 'gen-options gen-options-mono gen-more-grid'),
    (r'su_card', 'looks-tabs gen-recipe-ok gen-more-grid'),
    (r'su_more|sk_more', 'gen-more-grid touch-more'),
    (r'su_name|sk_(save_name|name_from|same)|take_name|name_open', 'gen-more-name gen-more-name-touch'),
    (r'su_ask|sk_delete', 'gen-ok-after-delete gen-options'),
    (r'su_copy|sk_copy|ws_paste|paste_next', 'gen-more-copy'),
    (r'su_settings|home\w*|palette_\w+|studio_palette\w*', 'gen-more-settings'),
    (r'su_(rail|railed|used|place|home)|sk_(go|to_rail|enter|back|places?)', 'gen-ok-rail mono-tools gen-more-grid'),
    # stripkeys.h, the keys; cadcolor.c, what they do
    (r'sk_(menu|leave|over|to_looks)', 'menu-shooting gen-saves-each-way'),
    (r'sk_(edit|fresh)|SK_FIRST', 'first-tool gen-options gen-options-mono'),
    (r'sk_(ok|busy)|look_ok|applied_done|(shelf|home|mono)_apply|apply_recipe|cp_\w+|mp_\w+', 'apply gen-apply-mono gen-ok-after-edit gen-ok-after-saveas'),
    (r'sk_(trash|changed)|ws_(trash|reset\w*)', 'saves gen-more-undo-fav gen-hsl-sat'),
    (r'sk_(tap|value)|strip_touch\w*|su_bar_hit|studio_touch', 'touch-more grade-hue-touch gen-more-name-touch gen-wb'),
    (r'sk_(turn|pick|updown)', 'gen-fast hsl-number mono-tools stock-settings gen-base'),
    (r'sk_info', 'looks-tabs gen-saves-each-way hsl-number'),
    (r'persist_library|mono_persist|ws_(save_apply|commit\w*|discard)|collect_job|queue_library|mono_queue_save|sync_copies',
     'saves gen-saves-each-way gen-options-mono'),
    (r'(g|v|st|draw|mono_(chips|strip|row_text))_\w+|(sheet|edit|studio_edit|workspace|library|shelf)_\w+', 'gen-classic'),
)]
# any other file the cards are built from: strip cases, run_pmto cases, run_scp cases
FILES = [(re.compile(f), cases) for f, cases in (
    (r'omkit3/ext/caddrv/fx\.c', ('gen-fx-colour', 'omkit-camera-stillsfx', '')),
    (r'omkit3/ext/caddrv/prof\.c', ('apply gen-apply-mono', 'omkit-camera-card', 'studio-scp-dest')),
