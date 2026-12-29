# Rapport de benchmark : sprt_tuned_vs_v1.3

## Résultat

| Métrique | Résultat |
|---|---:|
| Verdict | **Amélioration significative** |
| Écart Elo (nouvelle version − référence) | +143 [+104 ; +186] |
| Rapport de vraisemblance (LLR) | 2,97 (bornes -2,94 et 2,94) |
| Parties comptées | 244 |
| Victoires | 142 (58,2 %) |
| Nulles | 55 (22,5 %) |
| Défaites | 47 (19,3 %) |
| Score | 69,5 % |
| NPS moyen | 5 865 271 |
| Temps moyen de réflexion | 168 ms |
| Profondeur moyenne | 11,5 |

Le test séquentiel (SPRT) accepte l'hypothèse d'un gain : la nouvelle version est meilleure.

## Campagne

| Paramètre | Valeur |
|---|---|
| Date | 2026-12-29 13:10 |
| Mode | nouvelle version contre version de référence (SPRT) |
| Moteur | CleanedChess-tuned |
| Version du moteur | tuned (empreinte `9f9af5dcacdf`) |
| Options du moteur | Hash = 64, OwnBook = true, BookPlies = 10 |
| Version de référence | v1.3 (empreinte `44b164a7d149`) |
| Options de la référence | Hash = 64, OwnBook = true, BookPlies = 10 |
| Hypothèses du SPRT | gain nul ou ≤ 0 Elo contre gain ≥ 10 Elo, risques 0.05 et 0.05 |
| Ouvertures | imposées aux deux versions (10 demi-coups tirés du livre), livre des moteurs coupé |
| Cadence | 8+0.08 (secondes + incrément par coup) |
| Parties prévues | 2000 au maximum (arrêt du test séquentiel après 244) |
| Parties en parallèle | 4 |
| Fichier de configuration | `/Users/tomcuel/Documents/Informatique-Code/GitHub/Next_Level_Chess_Engine/Benchmark/configs/experiments/sprt_tuned_vs_v1.3.json` |

## Résultats par adversaire

| Adversaire | Parties | V | N | D | Score | Avec les blancs | Avec les noirs | Écart Elo (IC 95 %) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| CleanedChess-v1.3 | 244 | 142 | 55 | 47 | 69,5 % | 86,5 / 122 | 83,0 / 122 | +143 [+104 ; +186] |

## Fins de partie

| Type | Parties |
|---|---:|
| arrêt par adjudication (gain) | 189 |
| nulle par matériel insuffisant | 28 |
| nulle par répétition | 10 |
| arrêt par adjudication (nulle) | 10 |
| nulle par la règle des 50 coups | 7 |

Aucune défaite technique du moteur testé (ni perte au temps, ni coup illégal, ni plantage).

## Performances de la recherche

Mesures relevées pendant les parties, sur les coups réfléchis (hors livre d'ouvertures) :

| Indicateur | Valeur |
|---|---:|
| Coups réfléchis | 14 976 |
| Coups tirés du livre | 0 |
| NPS moyen | 5 865 271 |
| Nœuds par coup | 592 305 |
| Profondeur moyenne | 11,5 |
| Temps moyen par coup | 168 ms |
| Occupation de la table de hachage | 60,8 % |

Mesures sur 10 positions fixes à profondeur 6 (commande `bench`). Le nombre de nœuds ne dépend que du code du moteur, pas de la machine :

| Indicateur | Valeur |
|---|---:|
| Nœuds explorés | 433 381 |
| dont recherche de quiescence | 204 489 (47,2 %) |
| Coupures alpha-bêta | 44 986 |
| Coupures dès le premier coup essayé | 96 % |
| Positions retrouvées dans la table de transposition | 8 005 |
| Temps | 103 ms |
| NPS | 4 207 582 |

Version de référence sur les mêmes positions : 351 723 nœuds (+23,2 % pour la nouvelle version), 4 089 802 NPS.

## Comparaison avec les campagnes précédentes

| Date | Campagne | Nouvelle version | Référence | Parties | Écart Elo | Verdict |
|---|---|---|---|---:|---:|---|
| 2026-12-28 12:34 | sprt_search_vs_speed2 | search | speed2 | 208 | +306 | Amélioration significative |
| 2026-12-29 13:10 | sprt_tuned_vs_v1.3 (celle-ci) | tuned | v1.3 | 244 | +143 | Amélioration significative |

## Fichiers

- `games.pgn` : toutes les parties, avec profondeur, temps, nœuds et NPS de chaque coup
- `summary.json` : les chiffres de ce rapport
- `campaign.json` : la configuration exacte de la campagne
- `fastchess_output.txt` : la sortie de Fastchess
