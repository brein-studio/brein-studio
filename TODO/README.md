# Projet 

## Environnement d’apprentissage par renforcement pour un robot d’exploration planétaire

Ce projet s’appuie sur l’étude de cas *A Planetary Rover* proposée dans le cadre de la conférence ABZ 2026. Le robot évolue de manière semi-autonome sur un terrain comportant des obstacles, des points d’intérêt à inspecter selon un ordre de priorité et des stations de recharge. Il doit accomplir sa mission tout en évitant les collisions et en préservant suffisamment d’énergie pour atteindre une station de recharge. Il doit également être capable de réagir à des événements imprévus, tels que des pannes, des difficultés de déplacement ou des problèmes de communication avec la station terrestre.

L’objectif du projet est de concevoir et de développer un environnement d’apprentissage par renforcement (RL) permettant à un agent d’apprendre à piloter ce robot. À partir des exigences de l’étude de cas, les étudiants devront définir un modèle de décision markovien (MDP), en identifiant les états, les actions, les transitions déterministes ou probabilistes, les conditions terminales et les fonctions de récompense. L’environnement devra être exécutable, configurable et indépendant de l’algorithme d’apprentissage utilisé. Une attention particulière sera portée à la distinction entre les contraintes de sûreté, qui doivent être garanties lorsque cela est possible, et les objectifs de performance, que l’agent devra optimiser. Les hypothèses de simplification et les paramètres probabilistes devront être explicités et justifiés.

## Résultats attendus

- Un environnement exécutable et réutilisable intégrant la navigation, la gestion de l’énergie, les objectifs prioritaires et des scénarios de défaillance.
- Plusieurs fonctions de récompense permettant d’étudier les compromis entre réussite de la mission, consommation énergétique, durée et sûreté.
- Des scénarios de test et des expérimentations avec au moins un algorithme RL pour valider l’environnement et évaluer les comportements obtenus.
- Une documentation des choix de modélisation, des hypothèses et des limites, accompagnée du code source et des éléments nécessaires à la reproduction des expériences.

## Fonctions attendues

L'énoncé est volontairement large, les exigences seront discutées avec les étudiants, et décidées au fur et à mesure de la progressiont du projet. Un développement agile est préconisé. 

On voudrait prioritairement développer les trois fonctionnalités suivantes :
- Navigation autonome et accomplissement des missions : le robot doit apprendre à se déplacer sur un terrain comportant des obstacles, à atteindre différents points d’intérêt selon leur priorité et à optimiser ses déplacements. L’environnement pourra intégrer des incertitudes liées à la perception des obstacles, à la localisation et à l’exécution des déplacements.
- Gestion intelligente de l’énergie : le robot dispose d’une batterie dont le niveau diminue au cours de ses déplacements et de ses activités. Il doit apprendre à arbitrer entre la poursuite de sa mission et le déplacement vers une station de recharge, en anticipant ses besoins énergétiques. Différents facteurs pourront influencer la consommation et la recharge, notamment la nature du terrain, les conditions d’ensoleillement et la dégradation de la batterie.
- Gestion des défaillances et stratégies de récupération : le robot doit être capable de réagir à des événements imprévus, tels qu’une panne matérielle, un blocage sur le terrain ou une perte de communication. Il devra apprendre à choisir une stratégie de récupération adaptée à la situation : redémarrer un composant, rejoindre une zone sécurisée, solliciter une assistance ou attendre une intervention extérieure.