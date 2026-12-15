#!/usr/bin/env bash
# The game mixer uses the same fixed format as the original scores.
# Generate once, or pass a folder of existing masters as SCORE_DIR.
set -euo pipefail
root=$1
if [[ ! -d "$root/Masters" ]]; then
    uv run --no-project tools/score_options/render.py --out "$root"
fi
mkdir -p assets/music
work=$(mktemp -d assets/music/pack.XXXXXXXX)
trap 'rm -rf "$work"' EXIT
for id in 01 02 03 04 05; do
    matches=("$root/Masters/$id - "*.flac)
    if [[ ${#matches[@]} != 1 || ! -f "${matches[0]}" ]]; then
        echo "Expected one $id master in $root/Masters" >&2
        exit 1
    fi
    ffmpeg -nostdin -v error -i "${matches[0]}" -vn -map_metadata -1 -ar 48000 -ac 2 -c:a pcm_s16le "$work/$id.wav"
done
mv "$work"/*.wav assets/music/
