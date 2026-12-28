# Rapport de benchmark : sprt_search_vs_speed2

## Résultat

| Métrique | Résultat |
|---|---:|
| Verdict | **Amélioration significative** |
| Écart Elo (nouvelle version − référence) | +306 [+259 ; +365] |
| Rapport de vraisemblance (LLR) | 2,95 (bornes -2,94 et 2,94) |
| Parties comptées | 208 |
| Victoires | 157 (75,5 %) |
| Nulles | 41 (19,7 %) |
| Défaites | 10 (4,8 %) |
| Score | 85,3 % |
| NPS moyen | 5 969 619 |
| Temps moyen de réflexion | 173 ms |
| Profondeur moyenne | 12,1 |

Le test séquentiel (SPRT) accepte l'hypothèse d'un gain : la nouvelle version est meilleure.

## Campagne

| Paramètre | Valeur |
|---|---|
| Date | 2026-12-28 12:34 |
| Mode | nouvelle version contre version de référence (SPRT) |
| Moteur | CleanedChess-search |
| Version du moteur | search (empreinte `db75be9c624a`) |
| Options du moteur | Hash = 64, OwnBook = true, BookPlies = 10 |
| Version de référence | speed2 (empreinte `67fb9056bc6c`) |
| Options de la référence | Hash = 64, OwnBook = true, BookPlies = 10 |
| Hypothèses du SPRT | gain nul ou ≤ 0 Elo contre gain ≥ 10 Elo, risques 0.05 et 0.05 |
| Ouvertures | imposées aux deux versions (10 demi-coups tirés du livre), livre des moteurs coupé |
| Cadence | 8+0.08 (secondes + incrément par coup) |
| Parties prévues | 400 au maximum (arrêt du test séquentiel après 208) |
| Parties en parallèle | 4 |
| Fichier de configuration | `Benchmark/configs/experiments/sprt_search_vs_speed2.json` |

## Résultats par adversaire

| Adversaire | Parties | V | N | D | Score | Avec les blancs | Avec les noirs | Écart Elo (IC 95 %) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| CleanedChess-speed2 | 208 | 157 | 41 | 10 | 85,3 % | 92,5 / 104 | 85,0 / 104 | +306 [+259 ; +365] |

## Fins de partie

| Type | Parties |
|---|---:|
| arrêt par adjudication (gain) | 167 |
| nulle par répétition | 18 |
| nulle par matériel insuffisant | 15 |
| arrêt par adjudication (nulle) | 6 |
| nulle par la règle des 50 coups | 2 |

Aucune défaite technique du moteur testé (ni perte au temps, ni coup illégal, ni plantage).

## Performances de la recherche

Mesures relevées pendant les parties, sur les coups réfléchis (hors livre d'ouvertures) :

| Indicateur | Valeur |
|---|---:|
| Coups réfléchis | 11 736 |
| Coups tirés du livre | 0 |
| NPS moyen | 5 969 619 |
| Nœuds par coup | 608 582 |
| Profondeur moyenne | 12,1 |
| Temps moyen par coup | 173 ms |
| Occupation de la table de hachage | 59,5 % |

Mesures sur 10 positions fixes à profondeur 6 (commande `bench`). Le nombre de nœuds ne dépend que du code du moteur, pas de la machine :

| Indicateur | Valeur |
|---|---:|
| Nœuds explorés | 351 723 |
| dont recherche de quiescence | 169 254 (48,1 %) |
| Coupures alpha-bêta | 31 744 |
| Coupures dès le premier coup essayé | 96 % |
| Positions retrouvées dans la table de transposition | 6 439 |
| Temps | 87 ms |
| NPS | 4 042 793 |

Version de référence sur les mêmes positions : 1 447 455 nœuds (-75,7 % pour la nouvelle version), 4 269 778 NPS.

## Comparaison avec les campagnes précédentes

| Date | Campagne | Nouvelle version | Référence | Parties | Écart Elo | Verdict |
|---|---|---|---|---:|---:|---|
| 2026-11-16 22:38 | sprt_matescore_vs_ttage | matescore | ttage | 400 | +1 | Résultat non concluant |
| 2026-11-16 23:13 | sprt_speed_vs_matescore | speed | matescore | 209 | +132 | Amélioration significative |
| 2026-11-16 23:31 | sprt_kingshield_vs_speed | kingshield | speed | 400 | +23 | Résultat non concluant |
| 2026-11-17 00:05 | sprt_pstblend_vs_kingshield | pstblend | kingshield | 400 | +15 | Résultat non concluant |
| 2026-11-17 00:40 | sprt_pstblend_vs_speed | pstblend | speed | 600 | +44 | Amélioration significative |
| 2026-12-28 12:17 | sprt_speed2_vs_v1.2 | speed2 | v1.2 | 208 | +229 | Amélioration significative |
| 2026-12-28 12:34 | sprt_search_vs_speed2 (celle-ci) | search | speed2 | 208 | +306 | Amélioration significative |

## Fichiers

- `games.pgn` : toutes les parties, avec profondeur, temps, nœuds et NPS de chaque coup
- `summary.json` : les chiffres de ce rapport
- `campaign.json` : la configuration exacte de la campagne
- `fastchess_output.txt` : la sortie de Fastchess
