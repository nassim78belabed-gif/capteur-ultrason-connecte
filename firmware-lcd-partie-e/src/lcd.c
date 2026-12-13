//-----------------------------------------------------------------------------
// lcd.c : affichage de la distance sur le Sharp Memory LCD 128x128 (LS013B7DH03)
//         du kit SLSTK2010A - SAE S3 partie E "A vous de jouer"
//
// Branchements internes au kit (User Guide UG239) :
//   P0.6 = SPI0 SCK  (horloge, 1 MHz maxi)
//   P1.0 = SPI0 MOSI (données)
//   P0.1 = CS de l'écran (ACTIF A 1, contrairement à un CS SPI classique)
//   P2.7 = DISP_EN   (1 = l'EFM8 pilote l'écran, 0 = le board controller)
//
// Protocole repris du driver Silicon Labs (kits/common/drivers/efm8_memory_lcd/disp.c),
// mais en version simplifiée "polling" : le driver Silicon Labs utilise le Timer 2
// et son interruption, déjà pris ici par le tick de 100 µs du Trigger.
//
// Ecriture d'une ligne :  CS=1, [commande][adresse ligne][16 octets de pixels][0x00][0x00], CS=0
//   - commande : 0x80 (écriture) + 0x40 si VCOM (à inverser régulièrement, sinon
//     l'écran s'abîme à cause d'une tension continue sur les cristaux liquides)
//   - adresse  : numéro de ligne 1..128, envoyé bit de poids faible en premier
//   - pixels   : 1 bit par pixel, bit à 1 = blanc, bit à 0 = noir (MSB = pixel de gauche)
//
// RAM : seulement 512 octets sur l'EFM8SB1 -> pas d'image complète en mémoire
// (128 x 128 / 8 = 2048 octets). On calcule et on envoie l'écran ligne par ligne,
// avec un seul tampon de 16 octets.
//-----------------------------------------------------------------------------
#include <SI_EFM8SB1_Register_Enums.h>
#include "../inc/lcd.h"

SI_SBIT(DISP_CS, SFR_P0, 1);              // CS de l'écran (actif à 1)
SI_SBIT(DISP_EN, SFR_P2, 7);              // 1 = l'EFM8 pilote l'écran

#define CMD_ECRITURE   0x80               // commande "écriture de ligne(s)"
#define CMD_EFFACE     0x20               // commande "tout effacer"
#define BIT_VCOM       0x40               // bit VCOM de la commande

#define DUREE_MAX_US   17400              // 300 cm x 58 µs : au-delà, hors de portée du SRF04

static unsigned char xdata ligne[16];     // les 128 pixels de la ligne en cours (1 = blanc)
static bit vcom = 0;                      // état du VCOM, inversé à chaque rafraîchissement

//=============================================================================
// Partie bas niveau : SPI
//=============================================================================

// Petite attente (environ 10 µs) : temps de mise en place / de maintien du CS
static void attente_cs (void)
{
  volatile unsigned char i;
  for (i = 0; i < 30; i++);
}

// Envoie un octet sur le SPI0 et attend la fin de l'envoi
static void spi_octet (unsigned char octet)
{
  SPI0DAT = octet;                        // lance l'envoi (8 coups d'horloge sur P0.6)
  while (SPI0CN0_SPIF == 0);              // attend la fin
  SPI0CN0_SPIF = 0;                       // efface le drapeau (pas automatique)
}

// Inverse l'ordre des bits d'un octet (bit 0 <-> bit 7, ...) :
// l'écran attend l'adresse de ligne bit de poids faible en premier.
static unsigned char inverse_bits (unsigned char x)
{
  x = (x & 0xF0) >> 4 | (x & 0x0F) << 4;
  x = (x & 0xCC) >> 2 | (x & 0x33) << 2;
  x = (x & 0xAA) >> 1 | (x & 0x55) << 1;
  return x;
}

// Envoie le tampon "ligne" sur la ligne y de l'écran (0 = en haut, 127 = en bas)
static void envoi_ligne (unsigned char y)
{
  unsigned char i;

  DISP_CS = 1;                            // sélectionne l'écran
  attente_cs();
  spi_octet(CMD_ECRITURE | (vcom ? BIT_VCOM : 0));
  spi_octet(inverse_bits(y + 1));         // lignes numérotées de 1 à 128
  for (i = 0; i < 16; i++)
  {
    spi_octet(ligne[i]);                  // 16 octets = 128 pixels
  }
  spi_octet(0x00);                        // 2 octets "vides" de fin de transfert
  spi_octet(0x00);
  attente_cs();
  DISP_CS = 0;                            // désélectionne l'écran
}

//=============================================================================
// Partie dessin : on noircit des pixels dans le tampon "ligne"
//=============================================================================

// Noircit les pixels x0 à x1 (inclus) de la ligne en cours
static void trait (unsigned char x0, unsigned char x1)
{
  unsigned char x;
  for (x = x0; x <= x1; x++)
  {
    ligne[x >> 3] &= ~(0x80 >> (x & 7));  // octet x/8, bit x%8 (MSB = gauche) -> 0 = noir
  }
}

//----- Gros chiffres façon afficheur 7 segments (28 x 48 pixels) -------------
//
//      aaaa
//     f    b          bit 0 = a, bit 1 = b, ... bit 6 = g
//     f    b
//      gggg
//     e    c
//     e    c
//      dddd
//
#define CH_L   28                         // largeur d'un chiffre
#define CH_H   48                         // hauteur d'un chiffre
#define EP     6                          // épaisseur des segments
#define TIRET  10                         // index du motif '-' dans la table
#define VIDE   11                         // index du motif "rien" (zéro non significatif)

static const unsigned char code segments[12] =
{
  0x3F, 0x06, 0x5B, 0x4F, 0x66,           // 0 1 2 3 4
  0x6D, 0x7D, 0x07, 0x7F, 0x6F,           // 5 6 7 8 9
  0x40, 0x00                              // '-'  rien
};

// Dessine la ligne y (0..47) d'un gros chiffre placé en x0
static void chiffre (unsigned char y, unsigned char x0, unsigned char c)
{
  unsigned char s = segments[c];
  unsigned char xd = x0 + CH_L - 1;       // bord droit du chiffre

  if ((s & 0x01) && y < EP)                       trait(x0, xd);                 // a
  if ((s & 0x02) && y <= CH_H / 2)                trait(xd - EP + 1, xd);        // b
  if ((s & 0x04) && y >= CH_H / 2)                trait(xd - EP + 1, xd);        // c
  if ((s & 0x08) && y >= CH_H - EP)               trait(x0, xd);                 // d
  if ((s & 0x10) && y >= CH_H / 2)                trait(x0, x0 + EP - 1);        // e
  if ((s & 0x20) && y <= CH_H / 2)                trait(x0, x0 + EP - 1);        // f
  if ((s & 0x40) && y >= CH_H / 2 - EP / 2
                 && y <  CH_H / 2 + EP / 2)       trait(x0, xd);                 // g
}

//----- Petit texte 5 x 7 pixels, affiché en taille x2 (10 x 14) --------------
// Seulement les caractères utilisés, pour économiser la mémoire (8 Ko de flash).
static const char code lettres[] = "ACDEILNOPRSTcm!";
static const unsigned char code police[][7] =
{ // une ligne de 5 pixels par octet (bit 4 = pixel de gauche)
  {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11},   // A
  {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E},   // C
  {0x1E,0x11,0x11,0x11,0x11,0x11,0x1E},   // D
  {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F},   // E
  {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E},   // I
  {0x10,0x10,0x10,0x10,0x10,0x10,0x1F},   // L
  {0x11,0x19,0x15,0x13,0x11,0x11,0x11},   // N
  {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E},   // O
  {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10},   // P
  {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11},   // R
  {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E},   // S
  {0x1F,0x04,0x04,0x04,0x04,0x04,0x04},   // T
  {0x00,0x00,0x0E,0x10,0x10,0x11,0x0E},   // c
  {0x00,0x00,0x1A,0x15,0x15,0x11,0x11},   // m
  {0x04,0x04,0x04,0x04,0x04,0x00,0x04}    // !
};

// Dessine la ligne y (0..13) du texte txt, à partir de x0 (12 pixels par caractère)
static void texte (unsigned char y, char *txt, unsigned char x0)
{
  unsigned char i, col, motif;

  while (*txt)
  {
    motif = 0;                            // espace (ou caractère inconnu) = rien
    for (i = 0; lettres[i]; i++)
    {
      if (lettres[i] == *txt) { motif = police[i][y >> 1]; break; }
    }
    for (col = 0; col < 5; col++)
    {
      if (motif & (0x10 >> col)) trait(x0 + 2 * col, x0 + 2 * col + 1);
    }
    x0 += 12;
    txt++;
  }
}

//----- Barre de recul : 8 barres de plus en plus hautes ----------------------
#define NB_BARRES  8
#define BARRE_BAS  125                    // ligne du bas des barres

// Dessine la ligne y des barres ; les "nb" premières sont pleines, les autres vides
static void barres (unsigned char y, unsigned char nb)
{
  unsigned char i, x0, haut;

  for (i = 0; i < NB_BARRES; i++)
  {
    x0   = 2 + 16 * i;                    // 12 pixels de large, 4 d'écart
    haut = BARRE_BAS - 8 - 4 * i + 1;     // hauteur 8, 12, ... 36 pixels
    if (y >= haut && y <= BARRE_BAS)
    {
      if (i < nb || y == haut || y == BARRE_BAS)
        trait(x0, x0 + 11);               // barre pleine, ou bords haut et bas
      else
      {
        trait(x0, x0);                    // barre vide : bords gauche et droit
        trait(x0 + 11, x0 + 11);
      }
    }
  }
}

//=============================================================================
// Fonctions publiques
//=============================================================================

void LCD_init (void)
{
  volatile unsigned int t;

  SFRPAGE = 0x00;

  // --- Crossbar : SPI0 -> SCK sur P0.6, MISO sur P0.7, MOSI sur P1.0 ---
  // Le crossbar donne les broches au SPI dans l'ordre, sur la 1re broche non "sautée"
  // après l'UART (P0.4/P0.5). On saute P0.0 à P0.3 (GPIO : BC_EN, CS écran, capsense).
  // P0.7 ne doit PAS être sautée, sinon MISO prendrait P1.0 et MOSI tomberait sur
  // P1.1 (la LED). MISO sur P0.7 ne gêne pas l'Echo : c'est une entrée, INT0/INT1
  // lisent toujours la broche.
  XBR2 &= ~XBR2_XBARE__BMASK;             // crossbar coupé pendant le changement
  P0SKIP = P0SKIP_B0__SKIPPED | P0SKIP_B1__SKIPPED | P0SKIP_B2__SKIPPED
         | P0SKIP_B3__SKIPPED;            // P0.4 à P0.7 non sautées
  XBR0 |= XBR0_SPI0E__ENABLED;            // SPI0 sur les broches
  XBR2 |= XBR2_XBARE__ENABLED;            // crossbar réactivé

  P0MDOUT |= P0MDOUT_B1__PUSH_PULL        // P0.1 CS écran
           | P0MDOUT_B6__PUSH_PULL;       // P0.6 SCK
  P1MDOUT |= P1MDOUT_B0__PUSH_PULL;       // P1.0 MOSI
  P2MDOUT |= P2MDOUT_B7__PUSH_PULL;       // P2.7 DISP_EN

  // --- SPI0 maître 3 fils, mode 0 (SCK au repos à 0, lecture sur front montant) ---
  SPI0CKR = 12;                           // f_SCK = 24,5 MHz / (2 x (12+1)) = 942 kHz (< 1 MHz)
  SPI0CFG = SPI0CFG_MSTEN__MASTER_ENABLED;
  SPI0CN0 = SPI0CN0_NSSMD__3_WIRE | SPI0CN0_SPIEN__ENABLED;

  // --- Prise en main de l'écran ---
  DISP_CS = 0;
  DISP_EN = 1;                            // l'EFM8 pilote l'écran (et non plus le board controller)
  for (t = 0; t < 20000; t++);            // environ 10 ms

  DISP_CS = 1;                            // commande "tout effacer"
  attente_cs();
  spi_octet(CMD_EFFACE);
  spi_octet(0x00);
  attente_cs();
  DISP_CS = 0;
}

void LCD_affiche (unsigned int duree_echo_us)
{
  unsigned char y, i, nb;
  unsigned int d;                         // distance en cm
  unsigned char ch[3];                    // centaines, dizaines, unités (index dans segments[])
  char *titre;

  // --- Distance et contenu à afficher ---
  if (duree_echo_us == 0 || duree_echo_us > DUREE_MAX_US)
  {
    titre = "TROP LOIN";                  // pas d'écho exploitable
    ch[0] = ch[1] = ch[2] = TIRET;        // affiche "---"
    nb = 0;
  }
  else
  {
    d = duree_echo_us / 58;               // 58 µs par cm (aller-retour du son à 343 m/s)

    ch[0] = d / 100;                      // centaines
    ch[1] = (d / 10) % 10;                // dizaines
    ch[2] = d % 10;                       // unités
    if (ch[0] == 0)
    {
      ch[0] = VIDE;                       // pas de zéro inutile devant
      if (ch[1] == 0) ch[1] = VIDE;
    }

    if (d < 10) titre = "STOP !";
    else        titre = "DISTANCE";

    // nombre de barres pleines : 8 à 10 cm ou moins, 0 à 150 cm ou plus
    if (d >= 150) nb = 0;
    else          nb = 1 + (150 - d) / 20;
    if (nb > NB_BARRES) nb = NB_BARRES;
  }

  // --- Calcul et envoi des 128 lignes ---
  vcom = !vcom;                           // inversion du VCOM à chaque image
  for (y = 0; y < 128; y++)
  {
    for (i = 0; i < 16; i++) ligne[i] = 0xFF;          // ligne toute blanche

    if (y >= 4 && y < 18)                              // titre (lignes 4 à 17)
    {
      i = 0;
      while (titre[i]) i++;                            // longueur du titre
      texte(y - 4, titre, (128 - 12 * i + 2) / 2);     // centré
    }

    if (y >= 26 && y < 26 + CH_H)                      // gros chiffres (lignes 26 à 73)
    {
      chiffre(y - 26, 2,  ch[0]);
      chiffre(y - 26, 34, ch[1]);
      chiffre(y - 26, 66, ch[2]);
    }

    if (y >= 60 && y < 74)                             // unité "cm" alignée en bas
    {
      texte(y - 60, "cm", 102);
    }

    barres(y, nb);                                     // barre de recul (lignes 90 à 125)

    envoi_ligne(y);
  }
}
