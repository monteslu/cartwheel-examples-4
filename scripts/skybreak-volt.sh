#!/usr/bin/env bash
# All stills use the game framebuffer. The movie joins three approaches
# at normal speed, cutting before the automatic half-speed reviews.
set -euo pipefail
cd "$(dirname "$0")/.."
dst=games/skybreak
frame() {
  magick "out/skybreak-$1.png" -sampling-factor 4:4:4 -quality 96 "$dst/art/volt-$2.jpg"
}
# node tests/skybreak-bigair.mjs webgpu --spot=26 --double --cork --shoulder --clean
bowl=diamond/double-off-26-shoulder-clean
frame "$bowl-214-webgpu" lip
frame "$bowl-253-webgpu" skyline
frame "$bowl-317-webgpu" exit
# node tests/skybreak-bigair.mjs gl --spot=5 --triple --cork --shoulder --clean
drop=diamond/triple-off-5-shoulder-clean
frame "$drop-398-gl" tuck
frame "$drop-374-gl" triple
# node tests/skybreak-notches.mjs gl --spot=18 --ride-along --midday --clean --double
gap=notches/double-day-18-ride-clean
frame "$gap-230-gl" brink
# node tests/skybreak-volt.mjs webgpu --rollback
frame volt/flight-webgpu frame
frame volt/board-webgpu record
# Add --video to the first three captures for the movie.
[[ "${1:-}" == --stills ]] && exit 0
mkdir -p "out/skybreak-preview"
ffmpeg -nostdin -loglevel error -y \
  -threads 3 -i "out/skybreak-$bowl-webgpu.mp4" \
  -threads 3 -i "out/skybreak-$gap-gl.mp4" \
  -threads 3 -i "out/skybreak-$drop-gl.mp4" \
  -filter_complex '
    [0:v]trim=end_frame=366,setpts=PTS-STARTPTS[v0];
    [0:a]atrim=end=6.10,asetpts=PTS-STARTPTS,afade=t=out:st=6.06:d=0.04[a0];
    [1:v]trim=end_frame=402,setpts=PTS-STARTPTS[v1];
    [1:a]atrim=end=6.70,asetpts=PTS-STARTPTS,afade=t=in:d=0.04,afade=t=out:st=6.66:d=0.04[a1];
    [2:v]trim=end_frame=588,setpts=PTS-STARTPTS[v2];
    [2:a]atrim=end=9.80,asetpts=PTS-STARTPTS,afade=t=in:d=0.04,afade=t=out:st=9.74:d=0.06[a2];
    [v0][a0][v1][a1][v2][a2]concat=n=3:v=1:a=1[v][a]' \
  -map '[v]' -map '[a]' -c:v libx264 -crf 16 -maxrate 15400k -bufsize 16800k \
  -preset medium -threads 6 -pix_fmt yuv420p -c:a aac -b:a 224k -movflags +faststart "out/skybreak-preview/volt.mp4"
