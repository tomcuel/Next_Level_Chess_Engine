# Rapport de benchmark : calibration_v1.3

## Résultat

| Métrique | Résultat |
|---|---:|
| Elo estimé (intervalle de confiance à 95 %) | 2351 ± 63 |
| Parties comptées | 298 |
| Victoires | 154 (51,7 %) |
| Nulles | 14 (4,7 %) |
| Défaites | 130 (43,6 %) |
| Score | 54,0 % |
| NPS moyen | 5 902 487 |
| Temps moyen de réflexion | 170 ms |
| Profondeur moyenne | 11,0 |

## Campagne

| Paramètre | Valeur |
|---|---|
| Date | 2026-12-28 12:52 |
| Mode | moteur contre Stockfish bridé |
| Moteur | CleanedChess |
| Version du moteur | 1.3 (empreinte `44b164a7d149`) |
| Options du moteur | Hash = 64, OwnBook = true, BookPlies = 10 |
| Adversaire | Stockfish avec `UCI_LimitStrength` (Threads = 1, Hash = 16) |
| Paliers | 1800, 2000, 2200, 2400, 2600, 2800 |
| Cadence | 8+0.08 (secondes + incrément par coup) |
| Parties prévues | 300 |
| Parties en parallèle | 4 |
| Fichier de configuration | `Benchmark/configs/calibration_high.json` |

## Résultats par adversaire

| Adversaire | Parties | V | N | D | Score | Avec les blancs | Avec les noirs | Écart Elo (IC 95 %) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| SF1800 | 49 | 41 | 0 | 8 | 83,7 % | 20,0 / 24 | 21,0 / 25 | +284 [+176 ; +479] |
| SF2000 | 50 | 38 | 3 | 9 | 79,0 % | 19,5 / 25 | 20,0 / 25 | +230 [+133 ; +377] |
| SF2200 | 50 | 33 | 1 | 16 | 67,0 % | 17,0 / 25 | 16,5 / 25 | +123 [+29 ; +240] |
| SF2400 | 50 | 19 | 2 | 29 | 40,0 % | 9,0 / 25 | 11,0 / 25 | −70 [−175 ; +23] |
| SF2600 | 50 | 19 | 1 | 30 | 39,0 % | 12,5 / 25 | 7,0 / 25 | −78 [−185 ; +17] |
| SF2800 | 49 | 4 | 7 | 38 | 15,3 % | 3,5 / 25 | 4,0 / 24 | −297 [−457 ; −201] |

Elo estimé avec les blancs : 2363 ± 90. Avec les noirs : 2339 ± 87.

L'Elo global est le classement qui rend la somme des scores attendus égale à la somme des scores obtenus, tous paliers confondus. Il dépend de la cadence, de la machine et de l'étalonnage de Stockfish bridé : ce n'est pas un classement officiel.

## Fins de partie

| Type | Parties |
|---|---:|
| arrêt par adjudication (gain) | 258 |
| mat | 26 |
| nulle par matériel insuffisant | 6 |
| arrêt par adjudication (nulle) | 5 |
| nulle par la règle des 50 coups | 2 |
| perte au temps | 2 |
| nulle par répétition | 1 |

Aucune défaite technique du moteur testé (ni perte au temps, ni coup illégal, ni plantage).

2 partie(s) écartée(s) des résultats, perdue(s) par l'adversaire pour une raison technique :
- SF1800 : Black loses on time (183ms overrun)
- SF2800 : White loses on time (81ms overrun)

## Performances de la recherche

Mesures relevées pendant les parties, sur les coups réfléchis (hors livre d'ouvertures) :

| Indicateur | Valeur |
|---|---:|
| Coups réfléchis | 16 688 |
| Coups tirés du livre | 622 |
| NPS moyen | 5 902 487 |
| Nœuds par coup | 628 102 |
| Profondeur moyenne | 11,0 |
| Temps moyen par coup | 170 ms |
| Occupation de la table de hachage | 60,2 % |

Mesures sur 10 positions fixes à profondeur 6 (commande `bench`). Le nombre de nœuds ne dépend que du code du moteur, pas de la machine :

| Indicateur | Valeur |
|---|---:|
| Nœuds explorés | 351 723 |
| dont recherche de quiescence | 169 254 (48,1 %) |
| Coupures alpha-bêta | 31 744 |
| Coupures dès le premier coup essayé | 96 % |
| Positions retrouvées dans la table de transposition | 6 439 |
| Temps | 88 ms |
| NPS | 3 996 852 |

## Comparaison avec les campagnes précédentes

| Date | Campagne | Version | Cadence | Parties | Elo estimé | NPS moyen | Nœuds du bench |
|---|---|---|---|---:|---:|---:|---:|
| 2026-11-16 20:03 | calibration | 1.0 | 8+0.08 | 118 | 1673 ± 89 | 660 152 | 4 496 502 |
| 2026-11-17 01:31 | calibration_v1.2 | 1.2 | 8+0.08 | 293 | 1983 ± 63 | 1 361 442 | 1 445 569 |
| 2026-11-17 02:22 | quick | 1.2 | 2+0.02 | 20 | 1849 ± 177 | 1 284 581 | 578 458 |
| 2026-12-28 12:52 | calibration_v1.3 (celle-ci) | 1.3 | 8+0.08 | 298 | 2351 ± 63 | 5 902 487 | 351 723 |

Par rapport à « calibration_v1.2 » (2026-11-17 01:31, même cadence) : +368 Elo, marge combinée ± 89 (écart significatif). Pour comparer deux versions, le mode SPRT est plus précis.

## Fichiers

- `games.pgn` : toutes les parties, avec profondeur, temps, nœuds et NPS de chaque coup
- `summary.json` : les chiffres de ce rapport
- `campaign.json` : la configuration exacte de la campagne
- `fastchess_output.txt` : la sortie de Fastchess
