#!/bin/bash
# Run in the studio with the repo's walkthrough scripts on a known path.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
name=TimTech-Starfall-Walkthrough
for part in music world; do
    channel=0
    if [[ $part == music ]]; then channel=1; fi
    ./score work/tour.tsv work/scene.fx "$channel" 99 > "work/scene-$part.f32"
done
python "$here/mix.py" scene
ffmpeg -nostdin -v error -y -i cuts/Starfall-video.mp4 -i work/scene-mix.wav \
    -f ffmetadata -i work/chapters.txt -map 0:v:0 -map 1:a:0 -map_metadata 2 -map_chapters 2 \
    -metadata:s:a:0 language=eng -metadata:s:a:0 title="English walkthrough" \
    -c:v copy -c:a aac -b:a 224k -movflags +faststart "cuts/$name.mp4"
ffmpeg -nostdin -v error -y -i "cuts/$name.mp4" -map 0:v:0 -map 0:a:0 -map_chapters 0 \
    -vf "fps=30,scale=1280:720:flags=lanczos" -c:v libx264 -pix_fmt yuv420p -threads 6 \
    -preset veryfast -crf 21 -c:a copy -movflags +faststart "cuts/$name-720p.mp4"
python "$here/chapters.py" "cuts/$name.mp4" "cuts/$name-720p.mp4"
for file in "cuts/$name.mp4" "cuts/$name-720p.mp4"; do
    ffprobe -v error -show_entries format=duration,size:stream=codec_name,r_frame_rate,width,height -of compact "$file"
done
