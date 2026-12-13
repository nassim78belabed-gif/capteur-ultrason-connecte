# reception.py - SAE 3.02
# Lit les trames de la SleepyBee ($xxxxx = durée Echo en µs),
# convertit en cm et enregistre dans un CSV (1 ligne par seconde)

import serial                    # communication sur le port série
from datetime import datetime    # date et heure du Raspberry

# Conversion durée Echo (µs) -> distance (cm), formule du SRF04
def conversion(n):
    return n / 58

# Ouverture du port série : 19200 bauds (vitesse de la SleepyBee),
# timeout 2 s pour ne pas rester bloqué si rien n'arrive
port = serial.Serial("/dev/serial0", 19200, timeout=2)

derniere = ""    # date/heure de la dernière ligne écrite dans le CSV

try:
    while True:                                   # boucle infinie (arrêt par Ctrl+C)
        ligne = port.readline()                   # lit une trame jusqu'au \n, ex : b'$00660\r\n'

        try:
            # bytes -> texte -> enlève \r\n -> enlève le $ -> nombre
            n = int(ligne.decode().strip()[1:])
        except ValueError:                        # trame vide, incomplète ou erronée
            continue                              # on l'ignore et on passe à la suivante

        d = conversion(n)                         # durée en µs -> distance en cm

        if d < 3 or d > 300:                      # hors de la plage du SRF04 (3 cm à 3 m)
            continue                              # mesure aberrante -> on l'ignore

        maintenant = datetime.now()                          # heure actuelle
        date = maintenant.strftime("%d/%m/%Y,%H:%M:%S")      # format jj/mm/aaaa,hh:mm:ss

        print(date, round(d, 1))                  # écran : on affiche toutes les mesures

        if date == derniere:                      # déjà une mesure écrite pour cette seconde
            continue                              # -> pas dans le CSV
        derniere = date

        # un fichier par mois, ex : mesures_2026-12.csv, dans le dossier du serveur web
        nom = "/var/www/html/sae/mesures_" + maintenant.strftime("%Y-%m") + ".csv"

        with open(nom, "a") as f:                 # "a" = ajout à la fin, sans effacer
            f.write(date + "," + str(round(d, 1)) + "\n")   # ex : 01/12/2026,09:17:05,44.6

except KeyboardInterrupt:                         # Ctrl+C
    port.close()                                  # fermeture propre du port série
