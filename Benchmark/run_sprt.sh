#!/bin/sh
# Compile le moteur, vérifie la génération de coups, garde le binaire sous un nom, puis le compare à une référence par SPRT.
# usage : ./run_sprt.sh <nom de la nouvelle version> <nom de la référence> [parties] [cadence]
# exemple : ./run_sprt.sh mobility v1.3 400 8+0.08
set -e
cd "$(dirname "$0")"
NEW="$1"; BASE="$2"; GAMES="${3:-400}"; TC="${4:-8+0.08}"
if [ -z "$NEW" ] || [ -z "$BASE" ]; then echo "usage : $0 <nouvelle version> <référence> [parties] [cadence]"; exit 2; fi
make -C ../Chess_Engine/UCI > /dev/null
# la sortie est gardée avant d'être coupée : avec « | tail », un échec du perft serait caché et la comparaison partirait quand même
PERFT=$(../Chess_Engine/UCI/Perft.x) || { echo "$PERFT"; echo "Erreur : le perft est faux, la comparaison n'est pas lancée"; exit 1; }
echo "$PERFT" | tail -1
BENCH=$(../Chess_Engine/UCI/UCI.x bench 6) || { echo "Erreur : le bench a échoué"; exit 1; }
echo "$BENCH" | tail -1
# un nom déjà pris n'est accepté que pour le même programme, sinon c'est l'ancien qui serait testé
if [ ! -d "engines/$NEW" ]; then
    python3 benchmark.py --snapshot "$NEW"
elif ! cmp -s ../Chess_Engine/UCI/UCI.x "engines/$NEW/UCI.x"; then
    echo "Erreur : engines/$NEW contient un autre programme que celui qui vient d'être compilé, choisis un autre nom"; exit 1
fi
CONFIG="configs/experiments/sprt_${NEW}_vs_${BASE}.json"
cat > "$CONFIG" <<JSON
{
  "name": "sprt_${NEW}_vs_${BASE}",
  "mode": "sprt",
  "games": $GAMES,
  "time_control": "$TC",
  "concurrency": 4,
  "bench_depth": 6,
  "engine": {"name": "CleanedChess-$NEW", "version": "$NEW", "cmd": "engines/$NEW/UCI.x", "options": {"Hash": 64}},
  "baseline": {"name": "CleanedChess-$BASE", "version": "$BASE", "cmd": "engines/$BASE/UCI.x", "options": {"Hash": 64}},
  "sprt": {"elo0": 0, "elo1": 10, "alpha": 0.05, "beta": 0.05},
  "openings": {"plies": 10}
}
JSON
python3 benchmark.py --config "$CONFIG"
