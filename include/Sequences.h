#pragma once
#include "Configuration.h"

// Chapitre 5 : une structure regroupe les informations d'une phase.
struct Phase {
    uint16_t feux;
    uint32_t duree;
    const char *nom;
};

// Construit les etapes pour une demande PB0 a PB7.
// Le tableau doit contenir au moins 4 elements.
inline int preparerPhases(uint8_t bouton, Phase phases[4]) {
    if (bouton > 7) return 0;
    int n = 0;

    if (bouton == 0 || bouton == 2) {
        phases[n++] = {DEUX_FLECHES, TEMPS_FLECHES, "DEUX FLECHES"};
        phases[n++] = {VERT_EO, TEMPS_VERT, "VERT EST-OUEST"};
        phases[n++] = {JAUNE_EO, TEMPS_JAUNE, "JAUNE EST-OUEST"};
    } else if (bouton == 1 || bouton == 3) {
        phases[n++] = {VERT_NS, TEMPS_VERT, "VERT NORD-SUD"};
        phases[n++] = {JAUNE_NS, TEMPS_JAUNE, "JAUNE NORD-SUD"};
    } else if (bouton == 4 || bouton == 6) {
        uint16_t pieton = (bouton == 4) ? F_PA4 : F_PA6;
        phases[n++] = {uint16_t(VERT_NS | pieton), TEMPS_PIETON, "PIETON O/E + VERT N/S"};
        phases[n++] = {VERT_NS, TEMPS_VERT - TEMPS_PIETON, "VERT N/S - PIETON ROUGE"};
        phases[n++] = {JAUNE_NS, TEMPS_JAUNE, "JAUNE NORD-SUD"};
    } else {
        uint16_t pieton = (bouton == 5) ? F_PA5 : F_PA7;
        phases[n++] = {uint16_t(VERT_EO | pieton), TEMPS_PIETON, "PIETON N/S + VERT E/O"};
        phases[n++] = {VERT_EO, TEMPS_VERT - TEMPS_PIETON, "VERT E/O - PIETON ROUGE"};
        phases[n++] = {JAUNE_EO, TEMPS_JAUNE, "JAUNE EST-OUEST"};
    }
    phases[n++] = {TOUS_ROUGES, TEMPS_ROUGE, "TOUS ROUGES"};
    return n;
}

inline bool feuxPermis(uint16_t m) {
    if (m == TOUS_ROUGES || m == DEUX_FLECHES ||
        m == VERT_EO || m == JAUNE_EO ||
        m == VERT_NS || m == JAUNE_NS) return true;
    if (m == (VERT_NS | F_PA4) || m == (VERT_NS | F_PA6)) return true;
    if (m == (VERT_EO | F_PA5) || m == (VERT_EO | F_PA7)) return true;
    return false;
}
