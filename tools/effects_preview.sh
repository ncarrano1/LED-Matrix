#!/bin/bash
# Builds firmware/effects.c for this computer and writes sample frames of each animation to
# docs/img/animations.png, so they can be looked at and tuned without the board.
set -e
PRJ="$(cd "$(dirname "$0")/.." && pwd)"
T="$(mktemp -d)"
cat > "$T/host.c" <<'C'
#include <stdio.h>
#include <stdlib.h>
#include "effects.h"
int main(int argc, char **argv)
{
    static unsigned char rgb[64 * 64 * 3];
    unsigned id = (unsigned)atoi(argv[argc - 2]); int n = atoi(argv[argc - 1]);
    effect_init(id, 12345u);
    for (int f = 0; f < n; f++) { effect_frame(id, rgb); fwrite(rgb, 1, sizeof rgb, stdout); }
    return 0;
}
C
cc -O2 -I "$PRJ/firmware" -o "$T/fx" "$T/host.c" "$PRJ/firmware/effects.c" "$PRJ/firmware/effects_xmas.c" "$PRJ/firmware/effects_carol.c" "$PRJ/firmware/effects_train.c" "$PRJ/firmware/effects_winter.c" "$PRJ/firmware/effects_ski.c" "$PRJ/firmware/effects_antics.c" "$PRJ/firmware/effects_scenes.c"
"$PRJ/tools/.venv/bin/python" - "$T/fx" "$PRJ/docs/img/animations.png" <<'PY'
import subprocess, sys
from PIL import Image
exe, out = sys.argv[1:3]
picks = [60, 120, 180, 240, 300, 360]
N = 27                                  # animations, in the order of the enum in effects.h
sheet = Image.new('RGB', (6 * 200 + 8, N * 200 + 8), (25, 25, 25))
for i in range(N):
    d = subprocess.run([exe, str(i), str(max(picks) + 1)], capture_output=True).stdout
    for k, f in enumerate(picks):
        sheet.paste(Image.frombytes('RGB', (64, 64), d[f * 12288:(f + 1) * 12288]).resize((192, 192), Image.NEAREST), (k * 200 + 8, i * 200 + 8))
sheet.save(out)
print('wrote', out)
PY
