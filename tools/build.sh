#!/bin/sh
# Regenerate artwork and build the ELF inside the ps2dev container.
#   sh tools/build.sh            normal build
#   sh tools/build.sh 1          DEMO=1 build (synthetic input, for screenshots)
set -e
cd "$(dirname "$0")/.."
export PS2DEV=/usr/local/ps2dev PS2SDK=/usr/local/ps2dev/ps2sdk
export PATH="$PATH:$PS2DEV/bin:$PS2DEV/ee/bin:$PS2DEV/iop/bin:$PS2SDK/bin"
python3 tools/gen_assets.py
cd ps2
make DEMO="${1:-}"
ls -l controllertester-*.elf
