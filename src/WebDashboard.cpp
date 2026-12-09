// Auteur : a completer par l'equipe ATR.
#include "WebDashboard.h"
#include "ConfigurationWeb.h"
#include <WiFi.h>
#include <LittleFS.h>

WebDashboard::WebDashboard() : serveur_(80) {}

void WebDashboard::envoyerFichier(const char *chemin, const char *mime) {
    File fichier = LittleFS.open(chemin, "r");
    if (!fichier || fichier.isDirectory()) {
        serveur_.send(503, "text/plain; charset=utf-8",
                      "Fichiers Web absents : utiliser Upload Filesystem Image dans PlatformIO.");
        if (fichier) fichier.close();
        return;
    }
    serveur_.sendHeader("Cache-Control", "no-cache");
    serveur_.streamFile(fichier, mime);
    fichier.close();
}

bool WebDashboard::commencer(EtatCallback etat, DemandeCallback demande) {
    lireEtat_ = etat;
    ajouterDemande_ = demande;

    WiFi.mode(WIFI_AP);
    if (!WiFi.softAP(ConfigurationWeb::NOM_WIFI, ConfigurationWeb::MOT_DE_PASSE)) {
        Serial.println("WEB : erreur de creation du point d'acces Wi-Fi.");
        return false;
    }

    if (!LittleFS.begin(false)) {
        Serial.println("WEB : LittleFS absent. Envoyez les fichiers avec Upload Filesystem Image.");
    }

    serveur_.on("/", HTTP_GET, [this]() {
        envoyerFichier("/index.html", "text/html; charset=utf-8");
    });
    serveur_.on("/assets/style.css", HTTP_GET, [this]() {
        envoyerFichier("/assets/style.css", "text/css; charset=utf-8");
    });
    serveur_.on("/assets/app.js", HTTP_GET, [this]() {
        envoyerFichier("/assets/app.js", "text/javascript; charset=utf-8");
    });
    serveur_.on("/api/status", HTTP_GET, [this]() {
        serveur_.sendHeader("Cache-Control", "no-store");
        serveur_.send(200, "application/json; charset=utf-8", lireEtat_());
    });
    serveur_.on("/api/request", HTTP_POST, [this]() {
        String idTexte = serveur_.arg("id");
        if (idTexte.length() != 1 || idTexte[0] < '0' || idTexte[0] > '7') {
            serveur_.send(400, "application/json", "{\"ok\":false,\"error\":\"Demande invalide\"}");
            return;
        }
        const uint8_t id = static_cast<uint8_t>(idTexte[0] - '0');
        if (!ajouterDemande_(id)) {
            serveur_.send(503, "application/json", "{\"ok\":false,\"error\":\"File pleine\"}");
            return;
        }
        serveur_.send(202, "application/json", "{\"ok\":true}");
    });
    serveur_.onNotFound([this]() {
        serveur_.send(404, "text/plain; charset=utf-8", "Ressource introuvable.");
    });
    serveur_.begin();
    Serial.printf("WEB : Wi-Fi %s | adresse http://%s\n",
                  ConfigurationWeb::NOM_WIFI, WiFi.softAPIP().toString().c_str());
    return true;
}

void WebDashboard::traiter() {
    serveur_.handleClient();
}
