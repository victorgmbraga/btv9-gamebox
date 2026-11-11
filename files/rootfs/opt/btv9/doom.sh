#!/bin/sh
# uso: doom.sh <iwad>
cd "$HOME" && exec /usr/games/dsda-doom -iwad "$1" -vidmode software -fullscreen -width 640 -height 400
