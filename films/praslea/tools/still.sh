#!/bin/sh
# still.sh FRAME [WIDTH] -> out/stills/fFRAME.png   (set CAM=px,py,pz,tx,ty,tz,fov to override the camera)
set -e
cd "$(dirname "$0")/.."
w=${2:-640}; h=$((w*9/16))
./out/render $w $h $1 $1 out/stills/f$1.ppm 2>/dev/null
ffmpeg -loglevel error -y -i out/stills/f$1.ppm out/stills/f$1.png && rm out/stills/f$1.ppm
echo out/stills/f$1.png
