#!/bin/bash
# draws what a TUI draws: a frame of box-drawing characters in pure red, a bar of full blocks in pure green
printf '\e[2J\e[H\e[?25l'
printf '\e[38;2;255;0;0m'
printf '\e[3;5H┌──────────────────┐'
for r in 4 5 6 7 8 9 10 11; do printf '\e[%d;5H│                  │' $r; done
printf '\e[12;5H└──────────────────┘'
printf '\e[38;2;0;255;0m'
for r in 14 15 16; do printf '\e[%d;5H██████████' $r; done
printf '\e[0m\e[18;5Hframe done'
touch /tmp/tuiscript.ready
sleep 600
