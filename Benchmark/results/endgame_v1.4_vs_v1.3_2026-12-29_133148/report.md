# Rapport de benchmark : endgame_v1.4_vs_v1.3

## Résultat

| Métrique | Résultat |
|---|---:|
| Verdict | **Résultat non concluant** |
| Écart Elo (nouvelle version − référence) | −14 [−34 ; +6] |
| Rapport de vraisemblance (LLR) | -3,02 (bornes -2,94 et 2,94) |
| Parties comptées | 517 |
| Victoires | 104 (20,1 %) |
| Nulles | 288 (55,7 %) |
| Défaites | 125 (24,2 %) |
| Score | 48,0 % |
| NPS moyen | 6 934 702 |
| Temps moyen de réflexion | 168 ms |
| Profondeur moyenne | 14,4 |

Le test séquentiel rejette l'hypothèse d'un gain, sans que la régression soit établie : la nouvelle version n'est pas meilleure de façon mesurable.

## Campagne

| Paramètre | Valeur |
|---|---|
| Date | 2026-12-29 13:31 |
| Mode | nouvelle version contre version de référence (SPRT) |
| Moteur | CleanedChess-v1.4 |
| Version du moteur | 1.4 (empreinte `f4d71b85b89c`) |
| Options du moteur | Hash = 64, OwnBook = true, BookPlies = 10 |
| Version de référence | 1.3 (empreinte `44b164a7d149`) |
| Options de la référence | Hash = 64, OwnBook = true, BookPlies = 10 |
| Hypothèses du SPRT | gain nul ou ≤ 0 Elo contre gain ≥ 10 Elo, risques 0.05 et 0.05 |
| Ouvertures | imposées aux deux versions (positions de endgames.epd), livre des moteurs coupé |
| Cadence | 8+0.08 (secondes + incrément par coup) |
| Parties prévues | 1000 au maximum (arrêt du test séquentiel après 517) |
| Parties en parallèle | 4 |
| Fichier de configuration | `/Users/tomcuel/Documents/Informatique-Code/GitHub/Next_Level_Chess_Engine/Benchmark/configs/endgame.json` |

## Résultats par adversaire

| Adversaire | Parties | V | N | D | Score | Avec les blancs | Avec les noirs | Écart Elo (IC 95 %) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| CleanedChess-v1.3 | 517 | 104 | 288 | 125 | 48,0 % | 126,5 / 258 | 121,5 / 259 | −14 [−34 ; +6] |

## Fins de partie

| Type | Parties |
|---|---:|
| mat | 229 |
| nulle par matériel insuffisant | 113 |
| nulle par répétition | 100 |
| nulle par la règle des 50 coups | 75 |

Aucune défaite technique du moteur testé (ni perte au temps, ni coup illégal, ni plantage).

## Performances de la recherche

Mesures relevées pendant les parties, sur les coups réfléchis (hors livre d'ouvertures) :

| Indicateur | Valeur |
|---|---:|
| Coups réfléchis | 23 339 |
| Coups tirés du livre | 0 |
| NPS moyen | 6 934 702 |
| Nœuds par coup | 733 520 |
| Profondeur moyenne | 14,4 |
| Temps moyen par coup | 168 ms |
| Occupation de la table de hachage | 62,5 % |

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

Version de référence sur les mêmes positions : 351 723 nœuds (+23,2 % pour la nouvelle version), 4 137 917 NPS.

## Comparaison avec les campagnes précédentes

| Date | Campagne | Nouvelle version | Référence | Parties | Écart Elo | Verdict |
|---|---|---|---|---:|---:|---|
| 2026-12-28 12:34 | sprt_search_vs_speed2 | search | speed2 | 208 | +306 | Amélioration significative |
| 2026-12-29 13:10 | sprt_tuned_vs_v1.3 | tuned | v1.3 | 244 | +143 | Amélioration significative |
| 2026-12-29 13:31 | endgame_v1.4_vs_v1.3 (celle-ci) | 1.4 | 1.3 | 517 | −14 | Résultat non concluant |

## Fichiers

- `games.pgn` : toutes les parties, avec profondeur, temps, nœuds et NPS de chaque coup
- `summary.json` : les chiffres de ce rapport
- `campaign.json` : la configuration exacte de la campagne
- `fastchess_output.txt` : la sortie de Fastchess
