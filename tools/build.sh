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
make clean >/dev/null 2>&1 || true
if [ -n "$1" ]; then
    make DEMO="$1" 2>&1 | grep -E "warning|error|Error|undefined" || true
else
    make 2>&1 | grep -E "warning|error|Error|undefined" || true
fi
ls -l controllertester-*.elf
