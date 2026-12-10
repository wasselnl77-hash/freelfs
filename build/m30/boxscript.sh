#!/bin/bash
# what Claude Code and many TUIs draw: a box with rounded corners (U+256D U+256E U+2570 U+256F) in pure red, and for comparison a
# box with square corners in pure green
printf '\e[2J\e[H\e[?25l'
printf '\e[38;2;255;0;0m'
printf '\e[3;5H╭──────────────────╮'
for r in 4 5 6 7 8; do printf '\e[%d;5H│                  │' $r; done
printf '\e[9;5H╰──────────────────╯'
printf '\e[38;2;0;255;0m'
printf '\e[12;5H┌──────────────────┐'
for r in 13 14 15 16 17; do printf '\e[%d;5H│                  │' $r; done
printf '\e[18;5H└──────────────────┘'
printf '\e[0m\e[20;5Hboxes done'
touch /tmp/boxscript.ready
sleep 600
