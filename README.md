<img width="547" height="474" alt="Capture d’écran 2026-12-10 123325" src="https://github.com/user-attachments/assets/ef9c96d0-d12d-408b-92cf-c280c53fef60" />
<img width="439" height="253" alt="Capture d’écran 2026-12-10 123436" src="https://github.com/user-attachments/assets/edef15a8-b043-4592-aa1c-fe72ebe41911" />
<img width="385" height="326" alt="Capture d’écran 2026-12-10 123457" src="https://github.com/user-attachments/assets/aae09288-d398-41dc-94fe-47ad4b30ee5b" />
<img width="439" height="289" alt="Capture d’écran 2026-12-10 123511" src="https://github.com/user-attachments/assets/19f39d39-5d15-4e2c-a2cd-0c5442f5070c" />
# Projet ATR - Version simple pour le cours FreeRTOS

Carte : **ESP32-S3-DEV-KIT-N8R8** - Visual Studio Code / PlatformIO.

Cette version simplifie le programme C++ sans changer les fichiers de la page Web.
Le programme contient quatre tâches, une file FIFO, deux sémaphores binaires,
un groupe d'événements, un mutex pour le statut Web et un watchdog.

## Les fichiers utiles

- `src/main.cpp` : **presque tout le code à étudier** (tâches, boutons, feux, buzzer, urgence, Web).
- `include/Configuration.h` : **toutes les broches en `#define`** et les durées.
- `include/Sequences.h` : tableau `struct Phase` et séquences PB0 à PB7.
- `src/WebDashboard.cpp`, `include/WebDashboard.h`, `include/ConfigurationWeb.h` et `data/` : copiés **sans modification**.
- `docs/BRANCHEMENT.md` : toutes les connexions.
- `docs/COMPRENDRE_LE_CODE.md` : explications faciles par chapitre.
- `docs/TESTS.md` : essais de laboratoire.

## Fonctionnement

- PB0/PB2 : deux flèches, puis vert est-ouest, puis jaune, puis rouge.
- PB1/PB3 : vert nord-sud, puis jaune, puis rouge.
- PB4/PB6 : piéton ouest/est avec les voitures nord-sud.
- PB5/PB7 : piéton nord/sud avec les voitures est-ouest.
- GPIO3 + GND : 1er appui = voiture d'urgence, tous rouges fixes; 2e appui = reprise à la même phase et avec le temps restant.
- BOOT / GPIO0 : redémarre le programme après relâchement (aucun rouge clignotant).
- Buzzer actif : 2 bips/seconde pendant 3 secondes, puis 5 bips/seconde pendant 2 secondes pour chaque traversée piétonne de 5 s.

## Installation

1. Ouvrir **le dossier racine** dans VS Code avec PlatformIO.
2. Lancer **Build** et ensuite **Upload**.
3. La page Web est identique à celle de la version précédente. Si elle n'est pas déjà dans la mémoire de l'ESP32-S3, faire **Upload Filesystem Image**.
4. Se connecter au réseau Wi-Fi `ATR-CARREFOUR` puis ouvrir `http://192.168.4.1`. Le mot de passe est dans `include/ConfigurationWeb.h`.

## Précautions

- Les sorties PB peuvent être à environ 5 V : utiliser **un diviseur 10 kΩ + 10 kΩ pour chaque entrée PB**. Relier toutes les masses.
- Un buzzer à deux broches peut être connecté directement à GPIO48 seulement s'il est **actif, compatible 3,3 V et de faible courant**; sinon, utiliser une commande par transistor.
- Ne pas maintenir BOOT ou GPIO3 enfoncés pendant le démarrage ou le téléversement.
- Il s'agit d'une maquette pédagogique, **pas d'un contrôleur routier certifié**.

## Validation

La syntaxe C++ a été vérifiée avec des interfaces de simulation et les phases/broches ont été testées sur ordinateur.
La compilation par le **vrai PlatformIO**, le fonctionnement Wi-Fi sur ESP32-S3 et les essais sur la maquette doivent encore être confirmés.
Conserver l'ancienne version fonctionnelle en sauvegarde avant de téléverser.
