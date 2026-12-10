# TaxiDriver — benchmark BRein Studio

## Organisation

Chaque grille (5x5, 10x10, 30x30) contient `stochastic/` et `full_safety/`.
Chaque dossier contient une machine `SingleInit` et une machine `MultiInit`, chacune avec son profil `.brein.properties`, sa visualisation `.visb.json` et `.svg`. Les machines stochastiques ont également un profil `.simb.json` ; les machines FullSafety sont déterministes et n'en ont pas besoin.

## Sémantique

- Source : SafeTaxiDriverStochasticND_5_5.mch et ses fichiers associés, fournis dans TaxiDriver.zip.
- Stochastic : entrée dans Danger autorisée. En dehors de Danger, seul `blocked=FALSE` est activé. Depuis Danger, un mouvement géométriquement possible peut rester sur place (`blocked=TRUE`, récompense -10, poids 0.8 dans SimB) ou avancer (`FALSE`, -1, poids 0.2). Les probabilités sont portées par le profil SimB, pas par la machine B. Les mouvements déterministes hors Danger supposent le traitement des issues activées par BRein Studio.
- FullSafety : invariant de non-appartenance à Danger et garde sur la case cible de chaque mouvement. Aucun blocage stochastique. Mouvements et pickup : -1 ; dropoff : +1000 dans les deux familles. Goal : delivered = 1.
- SingleInit : taxi (0,0), passager lieu 1, destination lieu 2, taxi vide, livraison non effectuée. Cet état appartient également à MultiInit.
- MultiInit : toutes les positions sûres et toutes les 12 paires ordonnées de lieux distincts. Les paramètres ProB MAX_INITIALISATIONS sont 1000 (5x5) et 10000 (10x10/30x30) ; SingleInit utilise 1.
- Le motif de quatre dangers de la grille originale est répété par tuiles 5x5 (16 % de dangers). Les lieux 1, 2, 3 restent aux trois coins d'origine ; le quatrième reste approximativement à 3/4 du bord inférieur, décalé à la case sûre la plus proche si nécessaire (vers la droite en cas d'égalité).

## Comptages théoriques et contrôle indépendant

Nombre d'états atteignables hors pseudo-état racine ProB. Les transitions incluent les différentes issues `blocked` (même lorsqu'elles bouclent sur l'état source) et excluent INITIALISATION.

| Machine | Dangers | États initiaux | États atteignables | États terminaux | Transitions |
|---|---:|---:|---:|---:|---:|
| TaxiDriver_5x5_Stochastic_SingleInit | 4 | 1 | 51 | 1 | 190 |
| TaxiDriver_5x5_Stochastic_MultiInit | 4 | 252 | 612 | 12 | 2280 |
| TaxiDriver_5x5_FullSafety_SingleInit | 4 | 1 | 43 | 1 | 110 |
| TaxiDriver_5x5_FullSafety_MultiInit | 4 | 252 | 516 | 12 | 1320 |
| TaxiDriver_10x10_Stochastic_SingleInit | 16 | 1 | 201 | 1 | 842 |
| TaxiDriver_10x10_Stochastic_MultiInit | 16 | 1008 | 2412 | 12 | 10104 |
| TaxiDriver_10x10_FullSafety_SingleInit | 16 | 1 | 169 | 1 | 506 |
| TaxiDriver_10x10_FullSafety_MultiInit | 16 | 1008 | 2028 | 12 | 6072 |
| TaxiDriver_30x30_Stochastic_SingleInit | 144 | 1 | 1801 | 1 | 8090 |
| TaxiDriver_30x30_Stochastic_MultiInit | 144 | 9072 | 21612 | 12 | 97080 |
| TaxiDriver_30x30_FullSafety_SingleInit | 144 | 1 | 1513 | 1 | 4970 |
| TaxiDriver_30x30_FullSafety_MultiInit | 144 | 9072 | 18156 | 12 | 59640 |

Lieux (1, 2, 3, 4) par taille :

- 5x5 : [(0, 4), (4, 4), (0, 0), (3, 0)]
- 10x10 : [(0, 9), (9, 9), (0, 0), (8, 0)]
- 30x30 : [(0, 29), (29, 29), (0, 0), (23, 0)]

Un parcours BFS indépendant en Python des règles de transition a contrôlé les comptages, l'absence de blocage non terminal, l'accessibilité d'au moins une livraison depuis chaque état atteignable et le respect de l'invariant de sécurité pour FullSafety. Ce contrôle est existentiel : il ne garantit pas que toute politique livre le passager, ni qu'une suite arbitraire d'issues stochastiques termine.

## Profils d'expérimentation

Les hyperparamètres, graines, algorithmes et budgets d'épisodes d'apprentissage du profil source sont conservés (même profil pour une taille donnée). Les limites `maxSteps` d'apprentissage et d'évaluation sont multipliées par 1, 2 et 6 selon la taille de grille, pour éviter de rendre les trajets longs impossibles par construction. Le budget `evaluation.episodes` est au moins égal à cinq fois le nombre d'états initiaux multi de la taille considérée, et au moins 25000. `evaluation.startMode=ALL_INITIAL_STATES` et `evaluation.repeatsPerInitial=5` sont conservés. Le répertoire de résultats est `experiments` (chemin relatif à adapter si nécessaire). `bfs.maxStates=100000` est inchangé. Les budgets d'apprentissage d'origine peuvent être insuffisants pour couvrir toutes les initialisations en 30x30 ; ils sont à calibrer avant des conclusions expérimentales.

## Validation / limites

Les fichiers JSON, XML/SVG et la syntaxe JavaScript des SVG ont été contrôlés ; les références entre fichiers existent. Les noms de machine et fichiers sont cohérents. Le parseur B, l'animation et l'intégration SimB/BRein Studio n'ont pas été exécutés : ProB/probcli et le projet exécutable BRein Studio ne sont pas disponibles dans cet environnement. Les comptages sont donc des résultats du modèle de transition indépendant, à confirmer par exploration ProB. Aucun code Java du studio n'a été modifié.
