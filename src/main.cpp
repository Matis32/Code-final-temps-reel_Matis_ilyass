#include <Arduino.h>
#include <WiFi.h>
#include <string.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <freertos/event_groups.h>
#include <esp_task_wdt.h>
#include <esp_idf_version.h>
#include <esp_err.h>
#include "Configuration.h"
#include "Sequences.h"
#include "WebDashboard.h"

// ================= REPONSES PRATIQUES =================
// 1. Les boutons PB0 a PB7 remplissent une file FIFO.
// 2. FreeRTOS fait fonctionner quatre taches sur deux coeurs.
// 3. Les interruptions sont courtes et utilisent un semaphore.
// 4. Un groupe d'evenements indique la priorite d'urgence.
// 5. GPIO3 met les voitures au rouge fixe (appui ON, appui OFF).
// 6. Le cycle reprend a la meme phase avec son temps restant.
// 7. Le bouton BOOT/GPIO0 redemarre le programme apres relachement.
// 8. Le buzzer sonne 3 s lentement puis 2 s rapidement.
// 9. Le watchdog surveille les taches; la page Web est conservee.
// =====================================================

// ================= VARIABLES =========================
const uint8_t brochesPB[8] = {
    PIN_PB0, PIN_PB1, PIN_PB2, PIN_PB3,
    PIN_PB4, PIN_PB5, PIN_PB6, PIN_PB7
};
const uint8_t brochesFeux[15] = {
    PIN_PA0, PIN_PA1, PIN_PA2, PIN_PA3,
    PIN_PA4, PIN_PA5, PIN_PA6, PIN_PA7,
    PIN_PC0, PIN_PC1, PIN_PC2, PIN_PC3,
    PIN_PC4, PIN_PC5, PIN_PC6
};

struct Demande {
    uint8_t numero;
};

// Les donnees suivantes servent uniquement a renseigner la page Web.
struct EtatWeb {
    uint16_t masque;
    char phase[64];
    uint32_t debut;
    uint32_t duree;
    int demande;
};
EtatWeb etatWeb = {TOUS_ROUGES, "EN ATTENTE", 0, 0, -1};

QueueHandle_t fileDemandes;
SemaphoreHandle_t semBoutons;
SemaphoreHandle_t semCommandes;
SemaphoreHandle_t mutexWeb;
EventGroupHandle_t evenements;

#define EVENEMENT_URGENCE (1 << 0)
#define EVENEMENT_RESET   (1 << 1)

WebDashboard pageWeb;
bool watchdogActif = false;

bool urgenceActive() {
    return (xEventGroupGetBits(evenements) & EVENEMENT_URGENCE) != 0;
}

bool resetDemande() {
    return (xEventGroupGetBits(evenements) & EVENEMENT_RESET) != 0;
}

// ================= COMMANDE DES FEUX ==================
// Une seule tache commande ces sorties : la tache Carrefour.
void appliquerFeux(uint16_t masque) {
    if (!feuxPermis(masque)) masque = TOUS_ROUGES;

    // Eteindre les verts et jaunes avant de modifier les rouges.
    for (int i = 0; i < 15; i++) {
        if (i != 3 && i != 8 && i != 12) {
            digitalWrite(brochesFeux[i], LOW);
        }
    }
    digitalWrite(PIN_PA3, HIGH);
    digitalWrite(PIN_PC0, HIGH);
    digitalWrite(PIN_PC4, HIGH);

    for (int i = 0; i < 15; i++) {
        digitalWrite(brochesFeux[i], (masque & (1u << i)) ? HIGH : LOW);
    }
    if (xSemaphoreTake(mutexWeb, pdMS_TO_TICKS(50)) == pdTRUE) {
        etatWeb.masque = masque;
        xSemaphoreGive(mutexWeb);
    }
}

void afficherPhase(const char *nom, uint32_t temps, int numero) {
    if (xSemaphoreTake(mutexWeb, pdMS_TO_TICKS(50)) == pdTRUE) {
        strncpy(etatWeb.phase, nom, sizeof(etatWeb.phase) - 1);
        etatWeb.phase[sizeof(etatWeb.phase) - 1] = '\0';
        etatWeb.debut = millis();
        etatWeb.duree = temps;
        etatWeb.demande = numero;
        xSemaphoreGive(mutexWeb);
    }
}

// ================= BUZZER =============================
// Buzzer ACTIF a deux broches. Pas de tache supplementaire.
void sonPieton(uint32_t tempsEcoule) {
    bool son = false;
    if (tempsEcoule < TEMPS_PIETON) {
        if (tempsEcoule < 3000) {
            son = (tempsEcoule % 500) < 120;  // 2 bips/seconde.
        } else {
            son = ((tempsEcoule - 3000) % 200) < 90; // 5 bips/seconde.
        }
    }
    digitalWrite(PIN_BUZZER, son ? HIGH : LOW);
}

// ================= INTERRUPTIONS ======================
void IRAM_ATTR interruptionPB() {
    BaseType_t reveiller = pdFALSE;
    xSemaphoreGiveFromISR(semBoutons, &reveiller);
    if (reveiller == pdTRUE) portYIELD_FROM_ISR();
}

void IRAM_ATTR interruptionCommande() {
    BaseType_t reveiller = pdFALSE;
    xSemaphoreGiveFromISR(semCommandes, &reveiller);
    if (reveiller == pdTRUE) portYIELD_FROM_ISR();
}

// ================= TACHE BOUTONS : COEUR 0 =============
void vTaskBoutons(void *parametre) {
    (void)parametre;
    if (watchdogActif) esp_task_wdt_add(NULL);
    bool dejaLu[8] = {false};
    uint8_t lecturesBasses[8] = {0};

    while (true) {
        // Une interruption reveille la tache; lecture de secours toutes les 25 ms.
        xSemaphoreTake(semBoutons, pdMS_TO_TICKS(25));
        bool unBoutonActif = false;
        bool placeDisponible = true;

        for (int i = 0; i < 8; i++) {
            bool appuye = digitalRead(brochesPB[i]) == HIGH;
            if (appuye) unBoutonActif = true;
            if (appuye && !dejaLu[i]) {
                Demande demande = {(uint8_t)i};
                if (xQueueSend(fileDemandes, &demande, 0) == pdTRUE) {
                    dejaLu[i] = true;
                    Serial.printf("PB%d ajoute a la file\n", i);
                } else {
                    placeDisponible = false;  // Ne pas effacer un bouton oublie.
                }
            }
            if (!appuye) {
                if (lecturesBasses[i] < 3) lecturesBasses[i]++;
                if (lecturesBasses[i] >= 3) dejaLu[i] = false;
            } else {
                lecturesBasses[i] = 0;
            }
        }

        if (unBoutonActif && placeDisponible) {
            // PC7 a LOW efface les bascules qui gardent les boutons en memoire.
            digitalWrite(PIN_PC7, LOW);
            vTaskDelay(pdMS_TO_TICKS(60));
            digitalWrite(PIN_PC7, HIGH);
        }
        if (watchdogActif) esp_task_wdt_reset();
    }
}

// ================= TACHE URGENCE / BOOT : COEUR 0 ======
void vTaskCommandes(void *parametre) {
    (void)parametre;
    if (watchdogActif) esp_task_wdt_add(NULL);
    int dernierUrgence = HIGH, etatUrgence = HIGH;
    int dernierBoot = HIGH, etatBoot = HIGH;
    uint32_t tempsUrgence = millis(), tempsBoot = millis();

    while (true) {
        uint32_t maintenant = millis();
        int luUrgence = digitalRead(PIN_URGENCE);
        int luBoot = digitalRead(PIN_BOOT);

        if (luUrgence != dernierUrgence) tempsUrgence = maintenant;
        dernierUrgence = luUrgence;
        if (luUrgence != etatUrgence && maintenant - tempsUrgence >= 30) {
            etatUrgence = luUrgence;
            if (etatUrgence == LOW && !resetDemande()) {
                if (urgenceActive()) {
                    xEventGroupClearBits(evenements, EVENEMENT_URGENCE);
                    Serial.println("URGENCE : fin, reprise de la circulation");
                } else {
                    xEventGroupSetBits(evenements, EVENEMENT_URGENCE);
                    Serial.println("URGENCE : tous rouges fixes");
                }
            }
        }

        if (luBoot != dernierBoot) tempsBoot = maintenant;
        dernierBoot = luBoot;
        if (luBoot != etatBoot && maintenant - tempsBoot >= 30) {
            etatBoot = luBoot;
            if (etatBoot == HIGH && !resetDemande()) {
                xEventGroupSetBits(evenements, EVENEMENT_RESET);
                Serial.println("BOOT relache : redemarrage");
                // Attendre les feux rouges et garder GPIO0 relache.
                vTaskDelay(pdMS_TO_TICKS(200));
                Serial.flush();
                ESP.restart();
            }
        }

        if (watchdogActif) esp_task_wdt_reset();
        xSemaphoreTake(semCommandes, pdMS_TO_TICKS(10));
    }
}

// ================= TACHE CARREFOUR : COEUR 1 ===========
// Seule cette tache ecrit sur les feux et sur le buzzer.
void attendreFinUrgence() {
    appliquerFeux(TOUS_ROUGES);
    digitalWrite(PIN_BUZZER, LOW);
    afficherPhase("VEHICULE URGENCE - ROUGES FIXES", 0, -1);
    while (urgenceActive() && !resetDemande()) {
        if (watchdogActif) esp_task_wdt_reset();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    if (resetDemande()) return;

    // Une seconde de securite avant de reprendre la phase memorisee.
    appliquerFeux(TOUS_ROUGES);
    afficherPhase("REPRISE - TOUS ROUGES", TEMPS_ROUGE, -1);
    uint32_t debut = millis();
    while (millis() - debut < TEMPS_ROUGE) {
        if (urgenceActive() || resetDemande()) break;
        if (watchdogActif) esp_task_wdt_reset();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void executerPhase(const Phase &phase, int bouton) {
    uint32_t restant = phase.duree;
    bool avecPieton = (phase.feux & PIETONS) != 0;

    while (restant > 0 && !resetDemande()) {
        if (urgenceActive()) {
            attendreFinUrgence();
            continue;  // On reprend avec le temps RESTANT.
        }

        appliquerFeux(phase.feux);
        afficherPhase(phase.nom, restant, bouton);
        uint32_t debut = millis();
        uint32_t dejaEcoule = phase.duree - restant;

        while (millis() - debut < restant) {
            if (urgenceActive() || resetDemande()) break;
            if (avecPieton) {
                sonPieton(dejaEcoule + millis() - debut);
            }
            if (watchdogActif) esp_task_wdt_reset();
            vTaskDelay(pdMS_TO_TICKS(10));
        }

        digitalWrite(PIN_BUZZER, LOW);
        uint32_t ecoule = millis() - debut;
        restant = (ecoule >= restant) ? 0 : restant - ecoule;
    }
}

void vTaskCarrefour(void *parametre) {
    (void)parametre;
    if (watchdogActif) esp_task_wdt_add(NULL);
    appliquerFeux(TOUS_ROUGES);
    afficherPhase("EN ATTENTE", 0, -1);

    while (true) {
        if (resetDemande()) {
            appliquerFeux(TOUS_ROUGES);
            digitalWrite(PIN_BUZZER, LOW);
            afficherPhase("REDEMARRAGE - TOUS ROUGES", 0, -1);
            if (watchdogActif) esp_task_wdt_reset();
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }
        if (urgenceActive()) {
            attendreFinUrgence();
            afficherPhase("EN ATTENTE", 0, -1);
            continue;
        }

        Demande demande;
        if (xQueueReceive(fileDemandes, &demande, pdMS_TO_TICKS(50)) == pdTRUE) {
            Phase phases[4];
            int nombre = preparerPhases(demande.numero, phases);
            Serial.printf("TRAITEMENT PB%d\n", demande.numero);
            for (int i = 0; i < nombre; i++) {
                executerPhase(phases[i], demande.numero);
                if (resetDemande()) break;
            }
            if (!resetDemande()) {
                appliquerFeux(TOUS_ROUGES);
                afficherPhase("EN ATTENTE", 0, -1);
            }
        }
        if (watchdogActif) esp_task_wdt_reset();
    }
}

// ================= PAGE WEB (NON MODIFIEE) =============
// Les fonctions de la page ont les memes noms et reponses JSON.
String etatJSON() {
    EtatWeb copie = {TOUS_ROUGES, "EN ATTENTE", 0, 0, -1};
    if (xSemaphoreTake(mutexWeb, pdMS_TO_TICKS(100)) == pdTRUE) {
        copie = etatWeb;
        xSemaphoreGive(mutexWeb);
    }
    uint32_t passe = millis() - copie.debut;
    uint32_t restant = (passe < copie.duree) ? copie.duree - passe : 0;
    char json[600];
    snprintf(json, sizeof(json),
        "{\"online\":true,\"mask\":%u,\"phase\":\"%s\","
        "\"duration_ms\":%lu,\"remaining_ms\":%lu,\"queue_length\":%u}",
        (unsigned)copie.masque, copie.phase,
        (unsigned long)copie.duree, (unsigned long)restant,
        (unsigned)uxQueueMessagesWaiting(fileDemandes));
    return String(json);
}

bool envoyerDemandeWeb(uint8_t numero) {
    if (numero > 7 || resetDemande()) return false;
    Demande demande = {numero};
    return xQueueSend(fileDemandes, &demande, 0) == pdTRUE;
}

void vTaskWeb(void *parametre) {
    (void)parametre;
    if (!pageWeb.commencer(etatJSON, envoyerDemandeWeb)) {
        Serial.println("Serveur Web indisponible");
        vTaskDelete(NULL);
    }
    if (watchdogActif) esp_task_wdt_add(NULL);
    while (true) {
        pageWeb.traiter();
        if (watchdogActif) esp_task_wdt_reset();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

// ================= WATCHDOG ===========================
void demarrerWatchdog() {
#if ESP_IDF_VERSION_MAJOR >= 5
    esp_task_wdt_config_t config = {};
    config.timeout_ms = 10000;
    config.idle_core_mask = 0;
    config.trigger_panic = true;
    esp_err_t resultat = esp_task_wdt_init(&config);
    if (resultat == ESP_ERR_INVALID_STATE) {
        resultat = esp_task_wdt_reconfigure(&config);
    }
#else
    esp_err_t resultat = esp_task_wdt_init(10, true);
#endif
    watchdogActif = resultat == ESP_OK;
    if (!watchdogActif) Serial.println("Attention : watchdog non initialise");
}

// ================= SETUP / LOOP =======================
void setup() {
    Serial.begin(115200);
    delay(200);

    for (int i = 0; i < 15; i++) {
        digitalWrite(brochesFeux[i], LOW);
        pinMode(brochesFeux[i], OUTPUT);
    }
    digitalWrite(PIN_PA3, HIGH);
    digitalWrite(PIN_PC0, HIGH);
    digitalWrite(PIN_PC4, HIGH);
    for (int i = 0; i < 8; i++) pinMode(brochesPB[i], INPUT);
    digitalWrite(PIN_PC7, HIGH);
    pinMode(PIN_PC7, OUTPUT);
    pinMode(PIN_BOOT, INPUT_PULLUP);
    pinMode(PIN_URGENCE, INPUT_PULLUP);
    digitalWrite(PIN_BUZZER, LOW);
    pinMode(PIN_BUZZER, OUTPUT);

    fileDemandes = xQueueCreate(24, sizeof(Demande));
    semBoutons = xSemaphoreCreateBinary();
    semCommandes = xSemaphoreCreateBinary();
    mutexWeb = xSemaphoreCreateMutex();
    evenements = xEventGroupCreate();
    if (!fileDemandes || !semBoutons || !semCommandes || !mutexWeb || !evenements) {
        Serial.println("ERREUR : memoire FreeRTOS insuffisante");
        while (true) delay(1000);
    }

    // Au demarrage, effacer les anciens boutons memorises.
    digitalWrite(PIN_PC7, LOW);
    delay(60);
    digitalWrite(PIN_PC7, HIGH);

    for (int i = 0; i < 8; i++) {
        attachInterrupt(brochesPB[i], interruptionPB, RISING);
    }
    attachInterrupt(PIN_URGENCE, interruptionCommande, FALLING);
    attachInterrupt(PIN_BOOT, interruptionCommande, FALLING);
    demarrerWatchdog();

    BaseType_t t1 = xTaskCreatePinnedToCore(vTaskBoutons, "Boutons", 4096, NULL, 2, NULL, 0);
    BaseType_t t2 = xTaskCreatePinnedToCore(vTaskCommandes, "Commandes", 4096, NULL, 4, NULL, 0);
    BaseType_t t3 = xTaskCreatePinnedToCore(vTaskCarrefour, "Carrefour", 6144, NULL, 3, NULL, 1);
    BaseType_t t4 = xTaskCreatePinnedToCore(vTaskWeb, "Web", 8192, NULL, 1, NULL, 0);
    if (t1 != pdPASS || t2 != pdPASS || t3 != pdPASS || t4 != pdPASS) {
        Serial.println("ERREUR : impossible de creer toutes les taches");
        // Le carrefour devra etre controle seulement avec toutes les taches.
        xEventGroupSetBits(evenements, EVENEMENT_RESET);
        while (true) delay(1000);
    }

    Serial.println("ATR : 4 taches FreeRTOS, 2 coeurs");
    Serial.println("GPIO0 = reset; GPIO3 = vehicule urgence; GPIO48 = buzzer");
}

void loop() {
    vTaskDelay(pdMS_TO_TICKS(1000));
}
//I am alive
