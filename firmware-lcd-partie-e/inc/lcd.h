//-----------------------------------------------------------------------------
// lcd.h : écran Sharp Memory LCD 128x128 du kit SLSTK2010A (partie E)
//-----------------------------------------------------------------------------
#ifndef LCD_H_
#define LCD_H_

// Configure le SPI0 (SCK P0.6, MOSI P1.0), prend la main sur l'écran (P2.7)
// et l'efface. A appeler une fois, après enter_DefaultMode_from_RESET().
void LCD_init (void);

// Redessine tout l'écran à partir de la durée de l'Echo (en µs) :
// distance en cm en gros chiffres + barre de recul type radar.
// Durée : environ 22 ms (128 lignes envoyées une par une).
void LCD_affiche (unsigned int duree_echo_us);

#endif /* LCD_H_ */
