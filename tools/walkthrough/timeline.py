"""Set cuts to actual narration lengths. All positions are 60 Hz frames."""
from pathlib import Path
from math import ceil
import sys
import soundfile as sf
root=Path(__file__).resolve().parent
out=Path(sys.argv[1])
fps=60
def stamp(frame):
    msec=round(frame*1000/fps)
    return f'{msec//3600000:02}:{msec//60000%60:02}:{msec//1000%60:02},{msec%1000:03}'
lines=[];frames=0;chapters=[];captions=[];notes=[]
for raw in (root/'tour.txt').read_text().splitlines():
    if not raw.strip() or raw.startswith('#'):continue
    slug,chapter,source,action,script,dur=raw.strip().split('|')
    sec=sf.info(str(out/'audio'/f'{slug}.wav')).duration
    length=24*ceil(max(float(dur),sec+.72)*fps/24)
    if not chapters or chapters[-1][0]!=chapter:chapters.append((chapter,frames))
    lines.append('\t'.join([str(length),slug,chapter,source,action,script.replace("’","'")]))
    captions.append(f'{len(lines)}\n{stamp(frames+8)} --> {stamp(frames+length-5)}\n{script}\n')
    notes.append(f'{stamp(frames)}   {slug:<11}   {chapter:<16}  {source:<14}   {length/60:4.1f}s   {sec:.2f}s  {action:<15}   {script}')
    frames+=length
(out/'work/tour.tsv').write_text('\n'.join(lines)+'\n')
(out/'work/cues.txt').write_text('\n'.join(notes)+'\n')
(out/'work/tour.srt').write_text('\n'.join(captions))
meta=';FFMETADATA1\ntitle=TimTech · Starfall  |  From 32 wood to a second sun\nartist=TimTech\ncomment=Feature walkthrough recorded in Starfall 1.16.0. Demo scenes are marked.\n'
for k,(name,f) in enumerate(chapters):
    end=chapters[k+1][1] if k<len(chapters)-1 else frames
    meta+=f'[CHAPTER]\nTIMEBASE=1/60\nSTART={f}\nEND={end}\ntitle={name}\n'
    print(stamp(f),name)
(out/'work/chapters.txt').write_text(meta)
print(len(lines),'shots',frames,'frames',stamp(frames))
