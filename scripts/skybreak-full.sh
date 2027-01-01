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
  *) echo "Choose cloudspire, crownline or personal" >&2; exit 1 ;;
esac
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
ffmpeg -nostdin -loglevel error -y "${args[@]}" -filter_complex "${f}${streams}concat=n=$clips:v=1:a=1[v][a]" -map '[v]' -map '[a]' -c:v libx264 -threads 6 -pix_fmt yuv420p -preset fast -crf 20 -r 60 -c:a aac -b:a 192k -movflags +faststart "$course-$gpu.mp4"
ffprobe -v error -show_entries stream=codec_name,width,height,nb_frames,avg_frame_rate,duration "$course-$gpu.mp4"
