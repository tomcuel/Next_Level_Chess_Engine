# Rapport de benchmark : calibration_v1.4

## Résultat

| Métrique | Résultat |
|---|---:|
| Elo estimé (intervalle de confiance à 95 %) | 2448 ± 56 |
| Parties comptées | 300 |
| Victoires | 174 (58,0 %) |
| Nulles | 21 (7,0 %) |
| Défaites | 105 (35,0 %) |
| Score | 61,5 % |
| NPS moyen | 5 812 170 |
| Temps moyen de réflexion | 173 ms |
| Profondeur moyenne | 11,0 |

## Campagne

| Paramètre | Valeur |
|---|---|
| Date | 2026-12-29 14:05 |
| Mode | moteur contre Stockfish bridé |
| Moteur | CleanedChess |
| Version du moteur | 1.4 (empreinte `f4d71b85b89c`) |
| Options du moteur | Hash = 64, OwnBook = true, BookPlies = 10 |
| Adversaire | Stockfish avec `UCI_LimitStrength` (Threads = 1, Hash = 16) |
| Paliers | 1800, 2000, 2200, 2400, 2600, 2800 |
| Cadence | 8+0.08 (secondes + incrément par coup) |
| Parties prévues | 300 |
| Parties en parallèle | 4 |
| Fichier de configuration | `/Users/tomcuel/Documents/Informatique-Code/GitHub/Next_Level_Chess_Engine/Benchmark/configs/calibration_high.json` |

## Résultats par adversaire

| Adversaire | Parties | V | N | D | Score | Avec les blancs | Avec les noirs | Écart Elo (IC 95 %) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| SF1800 | 50 | 46 | 2 | 2 | 94,0 % | 25,0 / 25 | 22,0 / 25 | +478 [+347 ; +1414] |
| SF2000 | 50 | 40 | 2 | 8 | 82,0 % | 20,5 / 25 | 20,5 / 25 | +263 [+162 ; +431] |
| SF2200 | 50 | 36 | 4 | 10 | 76,0 % | 18,0 / 25 | 20,0 / 25 | +200 [+106 ; +333] |
| SF2400 | 50 | 32 | 3 | 15 | 67,0 % | 18,0 / 25 | 15,5 / 25 | +123 [+31 ; +236] |
| SF2600 | 50 | 17 | 3 | 30 | 37,0 % | 11,0 / 25 | 7,5 / 25 | −92 [−200 ; −0] |
| SF2800 | 50 | 3 | 7 | 40 | 13,0 % | 1,5 / 25 | 5,0 / 25 | −330 [−502 ; −233] |

Elo estimé avec les blancs : 2463 ± 78. Avec les noirs : 2432 ± 81.

L'Elo global est le classement qui rend la somme des scores attendus égale à la somme des scores obtenus, tous paliers confondus. Il dépend de la cadence, de la machine et de l'étalonnage de Stockfish bridé : ce n'est pas un classement officiel.

## Fins de partie

| Type | Parties |
|---|---:|
| arrêt par adjudication (gain) | 261 |
| mat | 18 |
| nulle par matériel insuffisant | 10 |
| arrêt par adjudication (nulle) | 6 |
| nulle par répétition | 3 |
| nulle par la règle des 50 coups | 2 |

Aucune défaite technique du moteur testé (ni perte au temps, ni coup illégal, ni plantage).

## Performances de la recherche

Mesures relevées pendant les parties, sur les coups réfléchis (hors livre d'ouvertures) :

| Indicateur | Valeur |
|---|---:|
| Coups réfléchis | 15 913 |
| Coups tirés du livre | 589 |
| NPS moyen | 5 812 170 |
| Nœuds par coup | 630 436 |
| Profondeur moyenne | 11,0 |
| Temps moyen par coup | 173 ms |
| Occupation de la table de hachage | 59,2 % |

Mesures sur 10 positions fixes à profondeur 6 (commande `bench`). Le nombre de nœuds ne dépend que du code du moteur, pas de la machine :

| Indicateur | Valeur |
|---|---:|
| Nœuds explorés | 433 381 |
| dont recherche de quiescence | 204 489 (47,2 %) |
| Coupures alpha-bêta | 44 986 |
| Coupures dès le premier coup essayé | 96 % |
| Positions retrouvées dans la table de transposition | 8 005 |
| Temps | 107 ms |
| NPS | 4 050 289 |

## Comparaison avec les campagnes précédentes

| Date | Campagne | Version | Cadence | Parties | Elo estimé | NPS moyen | Nœuds du bench |
|---|---|---|---|---:|---:|---:|---:|
| 2026-12-28 12:52 | calibration_v1.3 | 1.3 | 8+0.08 | 298 | 2351 ± 63 | 5 902 487 | 351 723 |
| 2026-12-28 14:08 | calibration_speed | 1.2 + speed | 8+0.08 | 300 | 2198 ± 62 | 5 302 843 | 1 447 455 |
| 2026-12-29 14:05 | calibration_v1.4 (celle-ci) | 1.4 | 8+0.08 | 300 | 2448 ± 56 | 5 812 170 | 433 381 |

Par rapport à « calibration_speed » (2026-12-28 14:08, même cadence) : +250 Elo, marge combinée ± 84 (écart significatif). Pour comparer deux versions, le mode SPRT est plus précis.

## Fichiers

- `games.pgn` : toutes les parties, avec profondeur, temps, nœuds et NPS de chaque coup
- `summary.json` : les chiffres de ce rapport
- `campaign.json` : la configuration exacte de la campagne
- `fastchess_output.txt` : la sortie de Fastchess
