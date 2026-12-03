#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Exact backport of ZMK PR #2934 to v0.2.1.
import sys
from pathlib import Path

path = Path(sys.argv[1]) / "app/src/pointing/input_processor_temp_layer.c"
source = path.read_text()
old = "    if (data->state.toggle_layer == 0) {\n        return ZMK_EV_EVENT_BUBBLE;\n    }\n"
before = "    if (!zmk_keymap_layer_active(zmk_keymap_layer_index_to_id(data->state.toggle_layer))) {"
if source.count(old + before) == 1:
    path.write_text(source.replace(old + before, before, 1))
    print("Applied ZMK PR #2934")
elif old not in source and source.count(before) == 1:
    print("ZMK PR #2934 already applied")
else:
    raise SystemExit("Unexpected ZMK temp layer source")
