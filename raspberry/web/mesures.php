<?php
date_default_timezone_set("Europe/Paris");

// fichier du mois en cours, ex : mesures_2026-12.csv
$fichier = "mesures_" . date("Y-m") . ".csv";

// lecture de tout le fichier dans un tableau
$mesures = array();
$filep = fopen($fichier, "r");
while ($ligne = fgetcsv($filep, 1024, ",", "\"", ""))
{
    $mesures[] = $ligne;   // [0] date, [1] heure, [2] distance
}
fclose($filep);

$derniere = end($mesures);                               // Q18 : dernière mesure
$vingt = array_reverse(array_slice($mesures, -20));      // Q19 : 20 dernières, récente en 1er

// Q21 : min, max, moyenne
$distances = array_column($mesures, 2);
$min = min($distances);
$max = max($distances);
$moy = round(array_sum($distances) / count($distances), 1);

// Q22 : couleur selon un seuil
$seuil = 15;
if ($derniere[2] < $seuil) { $couleur = "red"; } else { $couleur = "green"; }

// Q24 : âge de la dernière mesure en secondes
$t = DateTime::createFromFormat("d/m/Y H:i:s", $derniere[0] . " " . $derniere[1]);
$age = time() - $t->getTimestamp();
?>
<!DOCTYPE html>
<html>
<head>
    <meta charset="utf-8">
    <meta http-equiv="refresh" content="5">   <!-- Q20 : recharge toutes les 5 s -->
    <link href="style.css" rel="stylesheet" type="text/css">
    <title>Mesures SAE</title>
</head>
<body>
    <h1>Capteur de distance SRF04</h1>

    <!-- Q18 + Q22 : dernière mesure en gros, rouge ou verte -->
    <p class="grosse" style="color: <?php echo $couleur; ?>"><?php echo $derniere[2]; ?> cm</p>
    <p>le <?php echo $derniere[0]; ?> à <?php echo $derniere[1]; ?></p>

    <!-- Q24 : alerte si plus de 10 s sans mesure -->
    <?php if ($age > 10) { ?>
        <p style="color: red; font-weight: bold;">Pas de nouvelle mesure depuis <?php echo $age; ?> s : reception.py est arrete ?</p>
    <?php } ?>

    <!-- Q21 : statistiques -->
    <p>Min : <?php echo $min; ?> cm | Max : <?php echo $max; ?> cm | Moyenne : <?php echo $moy; ?> cm</p>

    <!-- Q19 : tableau des 20 dernières mesures -->
    <table>
        <tr><th>Date</th><th>Heure</th><th>Distance (cm)</th></tr>
        <?php foreach ($vingt as $m) { ?>
        <tr><td><?php echo $m[0]; ?></td><td><?php echo $m[1]; ?></td><td><?php echo $m[2]; ?></td></tr>
        <?php } ?>
    </table>
</body>
</html>
