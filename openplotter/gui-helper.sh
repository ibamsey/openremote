#!/usr/bin/env bash
# GUI automation helper for OpenCPN on OpenPlotter (run on the Pi).
export DISPLAY=:0

case "$1" in
  windows)
    xdotool search --onlyvisible --name '.' 2>/dev/null | while read -r id; do
      name=$(xdotool getwindowname "$id" 2>/dev/null)
      geom=$(xdotool getwindowgeometry "$id" 2>/dev/null | tr '\n' ' ')
      echo "$id : $name : $geom"
    done
    ;;
  click)
    xdotool mousemove "$2" "$3" click 1
    ;;
  shot)
    scrot -o /tmp/screen.png
    ;;
  key)
    win=$(xdotool search --onlyvisible --name 'OpenCPN 5.10' | head -1)
    xdotool windowactivate --sync "$win"
    xdotool key --clearmodifiers "$2"
    ;;
  *)
    echo "usage: $0 windows|click X Y|shot|key KEY" >&2
    exit 1
    ;;
esac
