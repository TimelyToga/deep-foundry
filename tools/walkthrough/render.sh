#!/bin/bash
# From the project root, run bash tools/walkthrough/render.sh [proof|film].
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$root"
studio="${STUDIO:-build/walkthrough}"
mode="${1:-film}"
case "$mode" in proof|film) ;; *) echo "Expected proof or film" >&2; exit 1 ;; esac
mkdir -p "$studio"/{work,audio,qa,cuts}
make -s -f Makefile -f tools/walkthrough/tour.mk STUDIO="$studio" "$studio/capture" "$studio/score"
(
    cd "$studio"
    python "$root/tools/walkthrough/voice.py"
    python "$root/tools/walkthrough/timeline.py" .
)
# The opening is an excerpt from the original project's October trailer.
ffmpeg -nostdin -loglevel error -y -ss 17.54 -i classic/docs/media/timtech-trailer.mp4 -an \
    -vf 'crop=1572:780:174:118,scale=1440:714:flags=lanczos,tpad=stop_mode=clone:stop_duration=1' \
    -frames:v "$(awk 'NR==1{print $1}' "$studio/work/tour.tsv")" -c:v rawvideo \
    -pix_fmt bgra -f rawvideo "$studio/work/archive.bgra"
if [[ $mode == proof ]]; then
    "$studio/capture" "$studio" 0 99 proof
    exit
fi
"$studio/capture" "$studio" 0 99 film | ffmpeg -nostdin -v error -y \
    -f rawvideo -pix_fmt bgra -video_size 1440x810 -framerate 60 -i pipe:0 -an \
    -vf scale=1920:1080:flags=lanczos:out_color_matrix=bt709 \
    -colorspace bt709 -color_primaries bt709 -color_trc bt709 \
    -pix_fmt yuv420p -c:v libx264 -threads 6 -preset veryfast -crf 16 \
    -movflags +faststart "$studio/cuts/Starfall-video.mp4"
cd "$studio"
bash "$root/tools/walkthrough/finish.sh"
