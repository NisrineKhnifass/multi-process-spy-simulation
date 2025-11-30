# LicenseToKill TP3 Groupe 4

## URL du dépot
- https://gitlab.ecole.ensicaen.fr/trillot/licensetokill-2025-34

## Informations
- **Noms**: TRILLOT, BOUDINSKI, RHAROUCH, KHNIFASS
- **Prénoms** : Florestan, Jean, Houda, Nisrine
- **Année** : 2025-2026  

## Contenu du dossier
    .
# Projet : A License to Kill

**Systèmes d'exploitation - ENSICAEN (2025-2026)**
**Groupe 4 - Équipe 34**

Ce projet est une simulation multiprocessus d'un réseau d'espionnage et de contre-espionnage dans une ville virtuelle, utilisant une mémoire partagée centrale et une architecture en couches (Backend / API / Monitor UI).

## Membres de l'équipe

* **Florestan TRILLOT** (trillot)
* **Jean BOUDINSKI** (boudinski)
* **Houda RHAROUCH** (rharouch)
* **Nisrine KHNIFASS** (khnifass)

**URL du dépôt :** [https://gitlab.ecole.ensicaen.fr/trillot/licensetokill-2025-34](https://gitlab.ecole.ensicaen.fr/trillot/licensetokill-2025-34)

## Stratégie de Synchronisation

L'intégrité de la mémoire partagée est assurée par des **Mutex POSIX**. L'ordre strict d'acquisition pour éviter les interblocages est :
1. `mutex_map` (protection de la grille et des bâtiments) ;
2. `mutex_characters` (protection de la liste et état des personnages) ;
3. `mutex_logs` (protection de l'écriture dans le journal).

## Compilation et Exécution

### Compilation
À la racine du projet, utilisez le Makefile fourni :
```bash
make        # Compile tous les binaires dans le dossier bin/
make clean  # Nettoie les fichiers objets et binaires