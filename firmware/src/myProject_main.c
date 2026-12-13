//-----------------------------------------------------------------------------
// Includes
//-----------------------------------------------------------------------------
#include <SI_EFM8SB1_Register_Enums.h>                // SFR declarations
#include <string.h>                                   // pour strlen()

SI_SBIT(TRIG, SFR_P0, 6);                 // Trigger du SRF04 sur P0.6

extern volatile unsigned int compteur;    // déclaré dans Interrupts.c (+1 toutes les 100 µs)
extern volatile unsigned int val_echo;    // durée de l'Echo en µs, déclarée dans Interrupts.c
extern volatile bit nouvelle_mesure;      // 1 = nouvelle valeur de val_echo disponible

unsigned int duree_echo;                  // copie de val_echo pour le traitement

unsigned char DizMille, Mille, Cent, Diz, Unite;   // les 5 chiffres de val_echo

char chaine_echo[7] = "$00000";           // "$" + 5 chiffres + '\0' de fin

extern void enter_DefaultMode_from_RESET(void);

//-----------------------------------------------------------------------------
// envoi_caractere : envoie un caractère sur la ligne série (UART0, TX = P0.4)
//-----------------------------------------------------------------------------
void envoi_caractere (char caractere)
{
  SBUF0 = caractere;          // écrire dans SBUF0 lance l'envoi
  while (SCON0_TI == 0);      // attend la fin de l'envoi (TI passe à 1)
  SCON0_TI = 0;               // remet le drapeau TI à 0 (pas automatique)
}

//-----------------------------------------------------------------------------
// envoi_chaine : envoie dans l'ordre tous les caractères d'une chaîne
//-----------------------------------------------------------------------------
void envoi_chaine (char *ch)
{
  unsigned char i;
  unsigned char longueur = strlen(ch);   // nombre de caractères (sans le '\0')

  for (i = 0; i < longueur; i++)
  {
    envoi_caractere(ch[i]);              // envoie le caractère numéro i
  }
}

//-----------------------------------------------------------------------------
// SiLabs_Startup() Routine
// ----------------------------------------------------------------------------
// This function is called immediately after reset, before the initialization
// code is run in SILABS_STARTUP.A51 (which runs before main() ). This is a
// useful place to disable the watchdog timer, which is enable by default
// and may trigger before main() in some instances.
//-----------------------------------------------------------------------------
void SiLabs_Startup (void)
{
  // Disable the watchdog here
}

//-----------------------------------------------------------------------------
// main() Routine
// ----------------------------------------------------------------------------
// Note: the software watchdog timer is not disabled by default in this
// example, so a long-running program will reset periodically unless
// the timer is disabled or your program periodically writes to it.
//
// Review the "Watchdog Timer" section under the part family's datasheet
// for details. To find the datasheet, select your part in the
// Simplicity Launcher and click on "Data Sheet".
//-----------------------------------------------------------------------------
int main (void)
{
  enter_DefaultMode_from_RESET();

  while (1)
  {
    if (compteur == 0) TRIG = 1;          // Trigger à 1
    else               TRIG = 0;          // Trigger à 0 dès 100 µs

    if (compteur >= 500) compteur = 0;    // 500 x 100 µs = 50 ms -> nouvelle mesure

    if (compteur == 250)                  // milieu de la période (25 ms)
    {
      envoi_chaine(chaine_echo);          // "$DizMille Mille Cent Diz Unite" toutes les 50 ms
      envoi_caractere('\r');              // retour chariot  } une mesure par ligne
      envoi_caractere('\n');              // saut de ligne   } dans TeraTerm
    }

    if (nouvelle_mesure)                  // une nouvelle durée d'Echo est prête
    {
      nouvelle_mesure = 0;
      duree_echo = val_echo;              // copie de la durée (en µs)

      // D-1.2 : découpage en 5 chiffres
      Unite    = duree_echo % 10;            // chiffre des unités
      Diz      = (duree_echo / 10) % 10;     // chiffre des dizaines
      Cent     = (duree_echo / 100) % 10;    // chiffre des centaines
      Mille    = (duree_echo / 1000) % 10;   // chiffre des milliers
      DizMille = duree_echo / 10000;         // chiffre des dizaines de milliers

      // D-1.4 : remplissage de la chaîne "$DizMille Mille Cent Diz Unite"
      chaine_echo[0] = '$';
      chaine_echo[1] = DizMille + '0';     // chiffre -> caractère ('0' = 0x30)
      chaine_echo[2] = Mille    + '0';
      chaine_echo[3] = Cent     + '0';
      chaine_echo[4] = Diz      + '0';
      chaine_echo[5] = Unite    + '0';    // point d'arrêt ici pour vérifier
    }
  }
}
