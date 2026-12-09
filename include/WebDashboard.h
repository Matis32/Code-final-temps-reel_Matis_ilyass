#pragma once
#include <Arduino.h>
#include <WebServer.h>
#include <functional>

// Sert les fichiers Web et accepte les demandes via la queue FreeRTOS.
// Aucun endpoint ne modifie directement les GPIO.
class WebDashboard {
public:
    using EtatCallback = std::function<String()>;
    using DemandeCallback = std::function<bool(uint8_t)>;

    WebDashboard();
    bool commencer(EtatCallback etat, DemandeCallback demande);
    void traiter();

private:
    WebServer serveur_;
    EtatCallback lireEtat_;
    DemandeCallback ajouterDemande_;
    void envoyerFichier(const char *chemin, const char *mime);
};
