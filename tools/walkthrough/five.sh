#!/usr/bin/env bash
# Run at the repository root. All saves and frames go under build/.
set -euo pipefail
studio=${STUDIO:-build/five}
music=${SCORE_DIR:-build/score-options}
file="$music/Sampler/Five themes.m4a"
mkdir -p "$studio/qa"
make -s all
make -s -f Makefile -f tools/walkthrough/tour.mk STUDIO="$studio" "$studio/five"
if [[ ${1:-film} == proof ]]; then
    exec "$studio/five" "$studio/qa" proof "${2:-0}" "${3:-100}"
fi
if [[ ! -s "$file" ]]; then
    if [[ -d "$music/Masters" ]]; then
        uv run --no-project tools/score_options/render.py --out "$music" --sampler-only
    else
        uv run --no-project tools/score_options/render.py --out "$music"
    fi
fi
cat > "$studio/chapters.ffmeta" <<'EOF'
;FFMETADATA1
title=TimTech Starfall | Five themes in play
[CHAPTER]
TIMEBASE=1/1000
START=0
END=20000
title=A Roof on Nacre • Landing and research
[CHAPTER]
TIMEBASE=1/1000
START=20000
END=40000
title=Copper Twins • Kiln, belts and Dispatch
[CHAPTER]
TIMEBASE=1/1000
START=40000
END=60000
title=Below the Blue Seam • Pumps and mining
[CHAPTER]
TIMEBASE=1/1000
START=60000
END=80000
title=Rain Harp • Glass coral and wet circuits
[CHAPTER]
TIMEBASE=1/1000
START=80000
END=100000
title=Helios, First Light • Memory and orbit
EOF
"$studio/five" "$studio/qa" film 0 100 | ffmpeg -v error -nostdin -y \
    -f rawvideo -pix_fmt bgra -s:v 1440x810 -framerate 60 -i pipe:0 \
    -i "$file" -f ffmetadata -i "$studio/chapters.ffmeta" \
    -map 0:v -map 1:a -map_metadata 2 -map_chapters 2 \
    -vf "scale=out_color_matrix=bt709:out_range=tv,format=yuv420p" \
    -color_primaries bt709 -color_trc bt709 -colorspace bt709 \
    -c:v libx264 -crf 15 -preset fast -g 120 -threads 6 \
    -force_key_frames 20,40,60,80 -c:a copy -movflags +faststart \
    "$studio/TimTech-Five-Themes.mp4"
ffprobe -v error -show_entries stream=codec_name,nb_frames,duration,width,height \
    -of compact=p=0 "$studio/TimTech-Five-Themes.mp4"
