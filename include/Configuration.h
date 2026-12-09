#pragma once
#include <stdint.h>

// ======================= BROCHES =======================
// PB : entrees des boutons de la maquette.
#define PIN_PB0 1
#define PIN_PB1 2
#define PIN_PB2 8
#define PIN_PB3 9
#define PIN_PB4 5
#define PIN_PB5 6
#define PIN_PB6 7
#define PIN_PB7 10

// PA : sorties vers les feux.
#define PIN_PA0 4
#define PIN_PA1 38
#define PIN_PA2 39
#define PIN_PA3 40
#define PIN_PA4 11
#define PIN_PA5 41
#define PIN_PA6 42
#define PIN_PA7 47

// PC : sorties vers les feux; PC7 efface les demandes memorisees.
#define PIN_PC0 12
#define PIN_PC1 13
#define PIN_PC2 14
#define PIN_PC3 15
#define PIN_PC4 16
#define PIN_PC5 17
#define PIN_PC6 18
#define PIN_PC7 21

// Autres elements.
#define PIN_BOOT 0           // Bouton BOOT integre : redemarrage logiciel.
#define PIN_URGENCE 3        // Bouton externe : GPIO3 vers GND.
#define PIN_BUZZER 48        // Buzzer actif 3,3 V, faible courant.

// ======================= DUREES ========================
#define TEMPS_FLECHES 4000
#define TEMPS_VERT 6000
#define TEMPS_PIETON 5000
#define TEMPS_JAUNE 2000
#define TEMPS_ROUGE 1000

// =================== MASQUES DES FEUX ==================
// Chaque bit correspond a un signal PA ou PC. La page Web
// utilise ces memes bits : il ne faut pas changer leur ordre.
#define F_PA0 (1u << 0)
#define F_PA1 (1u << 1)
#define F_PA2 (1u << 2)
#define F_PA3 (1u << 3)
#define F_PA4 (1u << 4)
#define F_PA5 (1u << 5)
#define F_PA6 (1u << 6)
#define F_PA7 (1u << 7)
#define F_PC0 (1u << 8)
#define F_PC1 (1u << 9)
#define F_PC2 (1u << 10)
#define F_PC3 (1u << 11)
#define F_PC4 (1u << 12)
#define F_PC5 (1u << 13)
#define F_PC6 (1u << 14)

#define TOUS_ROUGES  (F_PA3 | F_PC0 | F_PC4)
#define DEUX_FLECHES (TOUS_ROUGES | F_PA0 | F_PC3)
#define VERT_EO      (F_PC4 | F_PA1 | F_PC2)
#define JAUNE_EO     (F_PC4 | F_PA2 | F_PC1)
#define VERT_NS      (F_PA3 | F_PC0 | F_PC6)
#define JAUNE_NS     (F_PA3 | F_PC0 | F_PC5)
#define PIETONS      (F_PA4 | F_PA5 | F_PA6 | F_PA7)
