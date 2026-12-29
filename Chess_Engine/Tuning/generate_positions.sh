#!/bin/sh
# Compile the generator and run it on several cores: the engine plays against itself and quiet positions are saved in Data/
# usage: ./generate_positions.sh [duration in minutes] [processes]
# Ctrl + C stops everything; games already finished are kept
set -e
cd "$(dirname "$0")"
MINUTES="${1:-60}"; PROCESSES="${2:-4}"
make Generate_Positions.x > /dev/null
mkdir -p Data
# The running generator is a copy: the code can be modified and recompiled during generation
RUN="Data/positions_$(date +%Y-%m-%d_%H%M%S)"
cp Generate_Positions.x "$RUN.x"
trap 'kill 0' INT TERM
i=1
while [ "$i" -le "$PROCESSES" ]; do
    # Use a different seed per process and per run, otherwise the same games would be played
    "./$RUN.x" "${RUN}_$i.txt" $((MINUTES * 60)) $(( ($(date +%s) + i * 7919) % 2000000000 )) &
    i=$((i + 1))
done
wait
rm -f "$RUN.x"
cat "$RUN"_*.txt | wc -l | awk '{print $1 " positions"}'
