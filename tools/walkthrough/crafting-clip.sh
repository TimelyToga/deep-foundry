#!/bin/bash
# Cut the hands-on crafting lesson from the full walkthrough.
# Run in the studio after the film export.
set -euo pipefail
read -r start span fade < <(awk -F '\t' '
    $2 == "study" { first=frame }
    $2 == "kit" && first>0 {
        length_s=(frame-first)/60
        print first/60, length_s, length_s-0.45
        exit
    }
    { frame+=$1 }
' work/tour.tsv)
ffmpeg -nostdin -v error -y -ss "$start" -i cuts/Starfall-video.mp4 \
    -ss "$start" -i work/scene-mix.wav -t "$span" -map 0:v:0 -map 1:a:0 \
    -vf "fade=t=in:d=0.14,fade=t=out:st=$fade:d=0.45" \
    -af "afade=t=in:d=0.10,afade=t=out:st=$fade:d=0.45" \
    -metadata title="TimTech Starfall | Craft orders and local production" \
    -c:v libx264 -preset veryfast -threads 5 -crf 16 -pix_fmt yuv420p \
    -colorspace bt709 -color_primaries bt709 -color_trc bt709 \
    -c:a aac -b:a 192k -metadata:s:a:0 language=eng -movflags +faststart \
    cuts/TimTech-Crafting.mp4
