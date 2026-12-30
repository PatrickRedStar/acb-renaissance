#!/bin/bash
# dense.sh файл начало длительность кадров/с выход — плотная раскадровка 6x5
cd "$(dirname "$0")/.."; nice ffmpeg -hide_banner -loglevel error -y -ss $2 -t $3 -i rec/$1.mkv -vf "fps=$4,scale=426:240,tile=6x5" -frames:v 1 -q:v 3 $5
