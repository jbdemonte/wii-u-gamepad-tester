# Gamepad Tester for Wii U

[English](README.md) · Français

![Écran de lancement de Gamepad Tester for Wii U](assets/tv.png)

Vérifiez si une manette fonctionne vraiment : un bouton coincé, un stick qui dérive, un haut-parleur muet, une Wiimote qui se déconnecte sans cesse. Gamepad Tester for Wii U lit toutes les manettes connectées à la console et affiche le résultat sur la TV et sur le GamePad. La Wiimote et le Nunchuk apparaissent en 3D, vus depuis votre place, et suivent vos mains.

L’application tourne directement sur Wii U sous Aroma, sans vWii. Elle ne touche ni aux réglages de la console ni à la calibration des manettes.

**[Télécharger la dernière version](../../releases/latest)**

## Captures d’écran

![Vue en direct d’une Wiimote et d’un Nunchuk en 3D](docs/screenshots/live-wii-remote.png)

| | |
| --- | --- |
| ![Vue en direct du GamePad](docs/screenshots/live-gamepad.png)<br>**Vue en direct.** Le dessin suit la manette que vous utilisez. | ![Menu des tests](docs/screenshots/tests.png)<br>**Tests.** Un menu pour chaque manette. |
| ![Wiimote penchée à gauche](docs/screenshots/tilt.png)<br>**Inclinaison 3D.** Le modèle bouge avec la Wiimote et le Nunchuk. | ![Test du pointeur infrarouge et ses quatre cibles](docs/screenshots/pointer.png)<br>**Pointeur IR.** Visez quatre cibles. |
| ![Test des boutons terminé sur une manette Pro](docs/screenshots/buttons.png)<br>**Boutons.** Un contour doré signale les boutons déjà testés. | ![Course et repos des deux sticks](docs/screenshots/sticks.png)<br>**Sticks.** Course, position de repos et dérive. |

Les captures sont en anglais, l’application suit la langue de la console. Elles viennent du code de dessin de l’application, exécuté sur un ordinateur avec des manettes simulées. La console utilise sa propre police, le texte y est donc un peu différent.

## Installer

Il faut une Wii U sous [Aroma](https://aroma.foryour.cafe/).

1. Téléchargez `gamepad-tester.wuhb` et copiez-le dans `sd:/wiiu/apps/gamepad-tester/` sur la carte SD. Créez le dossier si nécessaire.
2. Remettez la carte dans la console et ouvrez **Gamepad Tester for Wii U** depuis le menu Wii U.
3. Appuyez sur un bouton d’une manette déjà associée.

Appuyez sur **HOME** pour fermer l’application.

## Manettes prises en charge

| Manette | Ce que vous pouvez tester |
| --- | --- |
| GamePad Wii U | Boutons, sticks, écran tactile, LCD, mouvement, vibration |
| Manette Pro Wii U | Boutons, sticks, vibration |
| Wiimote, avec ou sans MotionPlus | Boutons, inclinaison 3D, pointeur IR, gyroscope, vibration, haut-parleur, connexion |
| Nunchuk | Boutons, stick, inclinaison 3D |
| Manette classique et classique Pro | Boutons, sticks |
| Manette GameCube, avec l’adaptateur USB officiel Wii U | Boutons, sticks, gâchettes, vibration |

Le GamePad et quatre manettes sans fil sont lus ensemble. L’adaptateur GameCube a besoin de ses deux prises USB pour les vibrations, et la WaveBird ne vibre pas. Les guitares, les claviers et les boutons HOME, TV, POWER et SYNC ne sont pas testés.

## Se repérer

- **Vue en direct** s’ouvre en premier. En mode **Auto**, elle suit la dernière manette utilisée. Touchez l’onglet d’une manette pour rester dessus, puis **Auto** pour suivre de nouveau les appuis. Toucher une Wiimote ouvre ses tests.
- **Tous les tests** ouvre le menu des tests. Sans l’écran tactile, maintenez **+ et −** pendant une seconde, ou **START** sur une manette GameCube.
- Choisissez un test avec la croix puis **A**, ou touchez-le. **B** revient à l’écran précédent. Dans le test des boutons, **B** fait partie du test : touchez **Retour** ou maintenez de nouveau **+ et −**.
- **Mouvement**, dans la vue en direct, mène directement à la vue 3D. **B** vous ramène à la vue en direct.
- **Couleur** fait passer les dessins du noir au blanc : **1** sur la Wiimote, **X** sur les autres manettes. Le choix est enregistré sur la carte SD.

Une coche dans le menu signale un test terminé. Les coches s’effacent quand la manette se déconnecte ou change d’accessoire, et quand vous appuyez sur HOME.

## Les tests

| Test | Ce qu’il faut faire |
| --- | --- |
| Boutons | Appuyez sur chaque bouton puis relâchez-le. Un contour doré signale ceux qui ont déjà été enfoncés et relâchés. |
| Sticks | Faites faire un tour complet à chaque stick. Choisissez ensuite **Mesurer au repos** et lâchez tout : l’application mesure pendant trois secondes et indique à quelle distance du centre le stick se repose. |
| Écran tactile (GamePad) | Passez le doigt sur les 144 cases, bords compris. Restez immobile deux secondes pour voir le résultat. |
| LCD (GamePad) | Cherchez les pixels défectueux sur chaque couleur unie. Touchez pour passer à la suivante, maintenez pour quitter. |
| Mouvement (GamePad) | Bougez le GamePad et regardez le modèle le suivre. Appuyez sur **A** pour le recentrer. |
| Inclinaison 3D | Pointez la Wiimote vers la TV, restez immobile une demi-seconde, puis penchez-la à gauche, à droite, vers le haut et vers le bas. |
| Pointeur IR | Visez chacune des quatre cibles pendant 0,3 seconde. La barre de capteurs doit être allumée. |
| Gyroscope | Gardez la Wiimote immobile pendant le démarrage de MotionPlus, puis tournez-la. Appuyez sur **A** en pointant la TV pour recentrer la vue. |
| Connexion | Cherchez à quel moment une Wiimote se coupe. Voir plus bas. |
| Vibration, Haut-parleur | Lancez le test, puis sentez ou écoutez. Vous seul pouvez dire si le moteur ou le haut-parleur a vraiment fonctionné. |

Quelques précisions utiles quand un résultat surprend :

- **Wiimote sans MotionPlus.** L’inclinaison 3D fonctionne, mais la gravité seule n’indique pas vers où vous êtes tourné. Le modèle pointe toujours vers la TV.
- **Ouverture du gyroscope.** La console déconnecte brièvement la Wiimote pendant qu’elle active MotionPlus, plus longtemps si un Nunchuk est branché. L’application attend et garde la page ouverte. Si **MotionPlus non détecté** s’affiche, appuyez sur **A** pour réessayer.
- **Haut-parleur muet.** Vérifiez le volume de la Wiimote et réessayez. Le test ne le modifie jamais.
- **Détails.** Appuyez sur **1**, ou sur **X** du GamePad, dans Inclinaison 3D ou Gyroscope pour voir les courbes, les valeurs brutes et la cadence d’affichage.
- **Batterie.** Les manettes sans fil indiquent un niveau de 0 à 4. Il ne dit rien de l’usure ni de la capacité des piles.

## Quand une Wiimote se déconnecte sans cesse

Ouvrez **Tests → Connexion** sur la Wiimote. La page reste ouverte même si la Wiimote s’éteint. Gardez les mêmes piles pour les trois parties, afin de pouvoir les comparer.

1. **Observation** : ne touchez pas à la Wiimote. Elle peut simplement se mettre en veille.
2. **Vibreur** : appuyez sur **A** pour une courte impulsion toutes les trois secondes, pendant 30 secondes.
3. **Son** : appuyez sur **A** pour un son toutes les six secondes, pendant 30 secondes.

Appuyez sur **1** pour le bilan. La vibration et le son consomment davantage : des coupures dans ces deux parties seulement peuvent venir de piles faibles ou de mauvais contacts. Appuyez sur **2** pour enregistrer les événements dans `sd:/wiiu/gamepad-tester/connection-NNNN.csv`. Un fichier existant n’est jamais écrasé.

Un **silence** correspond à 250 ms sans lecture. Une **coupure** est confirmée quand la console signale elle-même l’absence de la Wiimote. Ces chiffres décrivent ce que voit l’application. Ils ne mesurent pas la qualité de la liaison radio.

## Langues

L’application suit la langue de la console : anglais, français, allemand, espagnol, italien, néerlandais, portugais, russe, japonais, coréen, chinois simplifié et chinois traditionnel. Les traductions n’ont pas encore été relues par des locuteurs natifs.

## Ce qu’elle écrit sur la carte SD

Deux choses, dans `sd:/wiiu/gamepad-tester/` : les couleurs choisies (`colors.txt`) et les bilans de connexion que vous exportez. L’application n’utilise pas le réseau.

## Où en est le projet

La version 1.0.0 tourne sur une vraie Wii U. La vue en direct, le menu des tests et l’inclinaison 3D y ont été essayés avec une Wiimote et un Nunchuk.

Reste à confirmer sur console :

- le gyroscope qui reste ouvert avec un Nunchuk branché, et le sens de chaque axe ;
- 60 images par seconde sur toutes les pages, et les marges sur différentes TV ;
- le haut-parleur de la Wiimote, l’export CSV et quatre manettes sans fil à la fois ;
- l’adaptateur GameCube, avec la WaveBird et avec les vibrations ;
- les douze langues avec les polices de la console.

## Compiler soi-même

Sur un Mac, installez les outils en ligne de commande d’Apple, CMake 3.20 ou plus récent, Python 3 et Docker Desktop. Lancez Docker, puis `make all`. La première compilation télécharge l’image devkitPro. La compilation elle-même se fait hors ligne.

| Commande | Résultat |
| --- | --- |
| `make test` | Lance les tests de logique sur le Mac, sans SDK Wii U. |
| `make build` | Compile l’application dans `dist/wiiu/apps/gamepad-tester/` et contrôle le paquet. |
| `make check` | Contrôle de nouveau un paquet existant : programme, nom, auteur et images. |
| `make preview` | Dessine tous les écrans dans `build-host/preview/`, en français. `LANG_ID=en make preview` pour l’anglais. |
| `make all` | Lance les tests, puis la compilation. |

La version est définie dans `CMakeLists.txt` et dessinée sur les deux images de lancement, `assets/tv.png` et `assets/gamepad.png`. Changez-les ensemble.

## Licence

Copyright © 2026 jbdemonte. Gratuit pour un usage personnel ou tout autre usage non commercial, sous [licence PolyForm Noncommercial 1.0.0](LICENSE.md) (en anglais). Vous pouvez utiliser, modifier et partager l’application tant que ce n’est pas dans un but commercial, en gardant la licence avec chaque copie.

**À utiliser à vos risques et périls.** L’application est fournie telle quelle, sans aucune garantie, et l’auteur n’est responsable d’aucun dommage.

Les bibliothèques intégrées à l’application gardent leurs propres licences, réunies dans [THIRD-PARTY-LICENSES.txt](THIRD-PARTY-LICENSES.txt) (en anglais).

Projet non officiel, sans lien avec Nintendo. Wii, Wii U et GameCube sont des marques de Nintendo.
