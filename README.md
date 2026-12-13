# Capteur de distance à ultrasons connecté

Chaîne de mesure de distance : un capteur à ultrasons est piloté par un microcontrôleur 8 bits, la mesure part en liaison série vers une Raspberry Pi, qui l'enregistre et l'affiche sur une page web.

SAÉ du BUT GEII (2e année, IUT de Vélizy), septembre 2026 à janvier 2027, en binôme avec Yanni Kadir. **Le projet est en cours** : voir [Limites connues](#limites-connues-et-travail-restant).

![Aperçu 3D du boîtier](docs/images/boitier.png)

## Fonctionnement

```
SRF04  ->  SleepyBee EFM8SB1  ->  UART 19200 bauds  ->  Raspberry Pi 4  ->  CSV + page web
Trigger / Echo   mesure en µs        "$01740\r\n"          d = N / 58         Apache + PHP
```

1. Le microcontrôleur envoie une impulsion Trigger de 100 µs toutes les 50 ms.
2. Il chronomètre la durée de l'impulsion Echo, proportionnelle à la distance.
3. Il envoie la durée en µs sous la forme `$xxxxx\r\n` sur la liaison série.
4. La Raspberry Pi convertit en centimètres, horodate et enregistre une mesure par seconde.
5. Une page web affiche la dernière mesure, l'historique et des statistiques.

En parallèle, nous avons conçu sous KiCad notre propre capteur (cartes émetteur et récepteur), destiné à remplacer le SRF04.

## Matériel

| Élément | Rôle |
|---|---|
| Kit Silicon Labs SLSTK2010A (SleepyBee, EFM8SB10F8G, cœur 8051) | Pilotage du capteur, mesure, envoi série |
| Module ultrason SRF04 | Mesure de distance (Trigger / Echo) |
| Cartes émetteur et récepteur (KiCad), transducteurs MA40S4S | Capteur ultrason "maison" à 40 kHz |
| Raspberry Pi 4 Model B | Réception, enregistrement, serveur web |
| Support et boîtier 3D | Réunir le capteur, la SleepyBee et la Raspberry Pi |

Outils : Simplicity Studio 5, KiCad, Python 3, Apache2, PHP, oscilloscope, TeraTerm.

## Câblage

| SRF04 | SleepyBee |
|---|---|
| 5 V | EXP 18 |
| GND | EXP 1 |
| Trigger | P0.6 (EXP 8) |
| Echo | P0.7 (EXP 6) |

| SleepyBee | Raspberry Pi |
|---|---|
| TX P0.4 (EXP 12) | broche 10 (RXD) |
| GND | broche 6 (GND) |

> **Attention :** l'Echo du SRF04 sort en 5 V et il est relié directement à P0.7. Le pont diviseur 1 kΩ / 2 kΩ prévu pour le ramener à 3,3 V n'est pas encore réalisé. Ajoutez-le avant de reproduire ce montage.

## Partie 1 : cartes émetteur et récepteur

> Les valeurs de composants des fichiers KiCad ne sont pas à jour et doivent être corrigées. Ne fabriquez pas les cartes à partir de ces fichiers.

**Émetteur.** Deux NE555 en astable alimentés en 5 V. Le premier commande des salves (570 Hz mesuré), sa sortie pilote le RESET du second. Le second génère la porteuse ultrasonore envoyée au transducteur MA40S4S (40 kHz).

![Schéma de l'émetteur](docs/images/schema_emetteur.png)
![Vue 3D de l'émetteur](docs/images/3D_emetteur.png)

**Récepteur.** TL082 alimenté en ±5 V : un étage amplificateur différentiel (gain 47), puis un comparateur avec un seuil d'environ 0,45 V. Un BC337 remet le signal au niveau 0 / 5 V (signal inversé).

![Schéma du récepteur](docs/images/schema_recepteur.png)
![Vue 3D du récepteur](docs/images/3D_recepteur.png)

Amplitude mesurée en sortie du premier étage :

| Distance | 1 cm | 5 cm | 7 cm | 10 cm | 14 cm |
|---|---|---|---|---|---|
| Amplitude | 20 V | 18,6 V | 11,4 V | 8,4 V | 6,2 V |

À partir de 7 cm, l'amplitude diminue à peu près en 1/d. L'estimation à 1 m est d'environ 0,8 V : un deuxième étage d'amplification est nécessaire.

## Partie 2 : firmware SleepyBee

Code en C (compilateur Keil C51, Simplicity Studio 5), dans [`firmware/`](firmware/).

| Ressource | Rôle |
|---|---|
| SYSCLK | Oscillateur interne 24,5 MHz |
| Timer 2 | Base de temps de 100 µs, cadence le Trigger |
| INT0 / INT1 sur P0.7 | Front montant et front descendant de l'Echo |
| Timer 3 | Chronomètre de l'Echo (0,49 µs par coup) |
| Timer 1 + UART0 | Liaison série 19 200 bauds, TX sur P0.4 |
| P1.1 | LED qui recopie l'Echo |

- L'interruption INT0 (début de l'Echo) remet le Timer 3 à zéro et le démarre.
- L'interruption INT1 (fin de l'Echo) l'arrête et convertit le nombre de coups en µs (`coups × 24 / 49`).
- Le programme principal découpe la durée en 5 chiffres et forme la chaîne `$xxxxx`.
- La chaîne part au milieu de chaque période de 50 ms pour ne pas gêner le Trigger.

![Envoi UART répété toutes les 50 ms](docs/images/oscillo_uart_50ms.jpg)

Test de la liaison série dans TeraTerm avec une chaîne fixe `$12345` :

![Réception dans TeraTerm](docs/images/teraterm_test_trame.png)

### Affichage sur l'écran LCD du kit

La version de [`firmware-lcd-partie-e/`](firmware-lcd-partie-e/) affiche la distance en gros chiffres et une barre de recul sur l'écran 128 x 128 du kit. Dans cette version, le Trigger passe sur P1.2 (EXP 16), car P0.6 sert à l'écran.

## Partie 3 : Raspberry Pi et page web

Code dans [`raspberry/`](raspberry/).

- [`reception.py`](raspberry/reception.py) (pyserial) lit `/dev/serial0`, convertit (d = N / 58), garde les mesures entre 3 et 300 cm et écrit une mesure par seconde dans un fichier CSV par mois.
- Il est lancé au démarrage avec `crontab` (`@reboot`).
- [`mesures.php`](raspberry/web/mesures.php) (Apache) affiche la dernière mesure (rouge sous 15 cm, verte sinon), les 20 dernières, le minimum, le maximum, la moyenne et une alerte si aucune mesure n'arrive depuis 10 s. La page se recharge toutes les 5 s.

Sur la Raspberry Pi, `mesures.php` et `style.css` vont dans `/var/www/html/sae/`. Les fichiers CSV sont écrits dans ce même dossier.

## Résultats

Étalonnage avec un obstacle plat et une règle :

- modèle obtenu : d = N / 58,2 + 0,5 (R² = 0,9997), proche de la documentation du SRF04 (N / 58) ;
- écart de ±1,5 cm entre 5 et 190 cm.

## Mécanique

Dans [`mecanique/`](mecanique/) : support du SRF04, support de la SleepyBee et boîtier (fond et couvercle) prévu pour la Raspberry Pi 4, la SleepyBee et le capteur. Le boîtier a été modélisé avec l'aide d'une IA ([`boite.py`](mecanique/boite.py)), puis certaines cotes ont été ajustées à la main.

## Limites connues et travail restant

- Valeurs des composants KiCad à corriger.
- Le capteur "maison" ne remplace pas encore le SRF04.
- Pont diviseur sur l'Echo à réaliser.
- Affichage LCD écrit mais pas encore intégré au projet final.
- Sans obstacle, l'Echo dure environ 36 ms et fait déborder le Timer 3 (16 bits) : la mesure peut alors être fausse. Le code ne teste pas encore ce débordement.
- Les mesures hors de la plage 5 à 190 cm ne sont pas validées.
- La page PHP affiche des erreurs tant que le fichier CSV du mois n'existe pas ou est vide, et elle relit tout le fichier à chaque rafraîchissement.
- Les fichiers CSV sont placés dans la racine web, donc téléchargeables par toute personne du réseau.
- La Raspberry Pi tourne sous Raspbian 11 avec PHP 7.4, qui ne sont plus maintenus : le serveur est prévu pour un réseau local, pas pour Internet.

## Organisation du dépôt

```
firmware/                code C du microcontrôleur
firmware-lcd-partie-e/   version avec affichage sur l'écran LCD
raspberry/               script de réception et page web
hardware/                projets KiCad émetteur et récepteur
mecanique/               supports et boîtier (STL, STEP, script)
docs/images/             schémas et captures
```

## Équipe

- Nassim Belabed
- Yanni Kadir

Travail partagé sur toutes les parties du projet.

L'affichage de la distance sur l'écran LCD du kit (partie E) a été écrit avec l'aide de Claude Code. Cette partie n'est pas encore intégrée au projet final.

## Documentation de référence

- [EFM8SB1 Reference Manual](https://www.silabs.com/documents/public/reference-manuals/EFM8SB1-RM.pdf)
- [EFM8SB1 Data Sheet](https://www.silabs.com/documents/public/data-sheets/efm8sb1-datasheet.pdf)
- [SLSTK2010A User Guide](https://www.silabs.com/documents/public/user-guides/ug239-slstk2010a-user-guide.pdf)

## Licence

| Contenu | Licence |
|---|---|
| Code (`firmware*/`, `raspberry/`) | [MIT](LICENSE) |
| Matériel (`hardware/`, `mecanique/`) | [CERN-OHL-P v2](hardware/LICENSE) |
| Images et documentation (`docs/`, ce README) | [CC BY 4.0](docs/LICENSE) |

Les fichiers générés par Simplicity Studio et le protocole de l'écran LCD s'appuient sur les outils et pilotes de Silicon Labs, soumis à leurs propres conditions.
