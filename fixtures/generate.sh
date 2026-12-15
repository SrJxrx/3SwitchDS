#!/bin/sh
# Regenerate the two original H.264 fixtures with FFmpeg + libx264.
set -eu
cd "$(dirname "$0")/.."
ffmpeg -y -hide_banner -loglevel error -f lavfi -i 'smptebars=s=400x224:r=6' -frames:v 6 -c:v libx264 -profile:v baseline -level 3.0 -pix_fmt yuv420p -preset ultrafast -tune zerolatency -g 1 -threads 1 -x264-params 'ref=1:bframes=0:repeat-headers=1:slices=1' -f h264 fixtures/mvd_400.h264
ffmpeg -y -hide_banner -loglevel error -f lavfi -i 'testsrc2=s=1280x720:r=1' -frames:v 1 -c:v libx264 -profile:v high -level 3.2 -pix_fmt yuv420p -preset veryfast -g 1 -threads 1 -f h264 fixtures/probe_720.h264
python3 - <<'PY'
from pathlib import Path
data=Path('fixtures/mvd_400.h264').read_bytes()
s='#ifndef DL_MVD_FIXTURE_H\n#define DL_MVD_FIXTURE_H\nstatic const unsigned char dl_mvd_fixture[] = {\n'
s+=''.join('    '+','.join('0x%02x'%b for b in data[i:i+16])+',\n' for i in range(0,len(data),16))
Path('3ds/fixture.h').write_text(s+'};\n#endif\n')
PY
