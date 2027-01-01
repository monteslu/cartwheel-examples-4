#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../out/gate/skybreak"
gpu=${1:-webgpu}
args=()
f=''
course=${2:-cloudspire}
case "$course" in
  cloudspire) clips=4; prefix=run ;;
  crownline) clips=7; prefix=crown-run ;;
  personal) clips=8; prefix=personal-run ;;
  cup) clips=9; prefix=cup-run ;;
  valley) clips=4; prefix=valley ;;
  *) echo "Choose cloudspire, crownline, personal, cup or valley" >&2; exit 1 ;;
esac
if [[ $course == cup || $course == valley ]]; then
  # A bad shader can leave the race and even the HUD running over a
  # blank view. Check every recorded frame and allow the finish hold.
  node - "$gpu" "$clips" "$prefix" <<'JS'
const assert = require('node:assert/strict');
const [, , backend, count, prefix] = process.argv;
const fullRace = prefix === 'cup-run';
let end, total = 0;
for (let i = 0; i < Number(count); ++i) {
  const { video, frames } = require('./' + prefix + '-' + backend + '-' + i + '.json');
  if (fullRace && i) assert.equal(video.firstHostFrame, end, 'Gap before clip ' + i);
  assert.deepEqual([video.width, video.height, video.fps], [1920, 1080, 60]);
  assert.equal(video.frames, frames.length);
  const moving = fullRace && i + 1 === Number(count) ? frames.length - 116 : frames.length;
  assert.equal(new Set(frames.slice(0, moving).map(f => f.hash)).size, moving,
    'Duplicate frame during the race in clip ' + i);
  total += frames.length;
  end = video.firstHostFrame + video.frames;
}
assert.equal(total, fullRace ? 4241 : 1291);
JS
fi
streams=''
for ((i=0;i<clips;i++)); do
  file="$prefix-$gpu-$i.mp4"
  streams+="[v$i][a$i]"
  frames=$(ffprobe -v error -select_streams v -show_entries stream=nb_frames -of csv=p=0 "$file")
  dur=$(awk -v n="$frames" 'BEGIN{printf "%.9f", n/60}')
  echo "$file $frames frames ($dur)"
  args+=(-i "$file")
  f+="[$i:v]setpts=N/(60*TB)[v$i];[$i:a]aresample=48000,apad,atrim=duration=$dur,asetpts=N/SR/TB[a$i];"
done
quality=(-crf 20)
if [[ $course == valley ]]; then
  quality=(-crf 24 -maxrate 17M -bufsize 20M)
fi
ffmpeg -nostdin -loglevel error -y "${args[@]}" -filter_complex "${f}${streams}concat=n=$clips:v=1:a=1[v][a]" -map '[v]' -map '[a]' -c:v libx264 -threads 6 -pix_fmt yuv420p -preset fast "${quality[@]}" -r 60 -c:a aac -b:a 192k -movflags +faststart "$course-$gpu.mp4"
ffprobe -v error -show_entries stream=codec_name,width,height,nb_frames,avg_frame_rate,duration "$course-$gpu.mp4"
