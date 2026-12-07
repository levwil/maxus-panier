#include <Arduino.h>
#include <SPI.h>
#include <MFRC522.h>

#include "Keypad.h"
#include "LiquidCrystal.h"

/**
 * Liste des types de produits
 */
enum TypeProduits {
    FRAMBOISES,
    POIRE,
    POMME,
    COKE,
    LAIT
};

/**
 * Structure de données représentant un produit
 */
struct Produit {
    TypeProduits produit;
    const char* nom;
    uint32_t prixCentimes;
    int quantite;
};

/**
 * Structure de données représentant une puce RFID d'un produit
 */
struct PuceProduit {
    TypeProduits produit;
    byte uid[7];
};

/**
 * Liste des rôles d'utilisateurs
 */
enum RoleUtilisateur {
    ADMINISTRATEUR,
    COMMIS
};

/**
 * Structure de données représentant une carte d'administrateur
 */
struct CarteUtilisateurs {
    char nom[16];
    byte uid[7];
    RoleUtilisateur role;
};

/**
 * Liste des états possibles du programme
 */
enum EtatProgramme {
    PRET,
    ACCUEIL_ADMIN,
    MENU_ADMIN,
    GESTION_UTILISATEUR_ATTENTE,
    GESTION_UTILISATEUR_PRET,
    MENU_COMMIS,
    PAIEMENT_ATTENTE,
    PAIEMENT_COURS,
    PAIEMENT_TERMINE,
    ADMIN_RETIRER_ITEMS,
    ADMIN_MODIF_CHANCES_REFUS
};

/*
 * Variables et constantes
 */

// -- Configuration et état du logiciel --
uint32_t chance1SurXPaiementRefuse = 10;
uint32_t totalPanier = 0;
bool estNotificationAffichee = false;
EtatProgramme etatDuProgramme = PRET;
constexpr uint8_t PARAM_NB_MAX_UTILS = 16;
CarteUtilisateurs* gestionUtilisateurSelectionne = nullptr;
byte gestionUtilisateurUidNouveau[7] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
uint32_t entreeEnCoursNumerique = 0;

// -- Lecteur RFID --

constexpr uint8_t RFID_PIN_SS  = 48;
constexpr uint8_t RFID_PIN_RST = 49;
constexpr uint8_t SPI_PIN_SCK  = 52;
constexpr uint8_t SPI_PIN_MISO = 50;
constexpr uint8_t SPI_PIN_MOSI = 51;

MFRC522 rfid(RFID_PIN_SS, RFID_PIN_RST);

const byte uidCartePaiement[7] = {
    0x5A, 0x56, 0x6B, 0xFE, 0x29, 0x41, 0x89
};

CarteUtilisateurs cartesUtilisateurs [PARAM_NB_MAX_UTILS] = {
    {.nom = {'W', 'i', 'l', 'l', 'i', 'a', 'm', ' ', 'L', '.'}, .uid = {0x04, 0x35, 0x63, 0x92, 0x00, 0x17, 0x90}, .role = ADMINISTRATEUR},
    {.nom = {'S', 't', 'e', 'p', 'h', 'a', 'n', 'e', ' ', 'P', '.'}, .uid = {0x04, 0x3F, 0x13, 0x12, 0x27, 0x15, 0x90}, .role = ADMINISTRATEUR},
    {.nom = {'F', 'r', 'e', 'd', 'e', 'r', 'i', 'c', ' ', 'D', '.'}, .uid = {0x04, 0x1D, 0x6C, 0xF2, 0x00, 0x17, 0x90}, .role = ADMINISTRATEUR},
    {.nom = {'E', 'm', 'i', 'l', 'e', ' ', 'P', '.'}, .uid = {0x04, 0x3D, 0x05, 0x12, 0x27, 0x15, 0x90}, .role = ADMINISTRATEUR},
    {.nom = {'C', 'h', 'a', 'r', 'l', 'e', 's', ' ', 'C', '.'}, .uid = {0x04, 0x1C, 0x48, 0xD2, 0x00, 0x17, 0x90}, .role = ADMINISTRATEUR},
    {.nom = {'M', 'e', 'h', 'r', 'e', 'z', ' ', 'M', '.'}, .uid = {0x04, 0x25, 0x06, 0xD2, 0x00, 0x17, 0x90}, .role = ADMINISTRATEUR},
    {.nom = {'A', 'n', 'd', 'r', 'e', 's', ' ', 'C', '.'}, .uid = {0x04, 0x16, 0x20, 0x12, 0x27, 0x15, 0x90}, .role = ADMINISTRATEUR},
    {.nom = {'E', 't', 'i', 'e', 'n', 'n', 'e', ' ', 'D', '.'}, .uid = {0x04, 0x2D, 0x6C, 0x92, 0x00, 0x17, 0x90}, .role = ADMINISTRATEUR}
};
int nbUtilisateurs = 8;

Produit produits[] = {
    {.produit = FRAMBOISES, .nom = "Framboises", .prixCentimes = 599, .quantite = 0},
    {.produit = POIRE, .nom = "Poire", .prixCentimes = 99, .quantite = 0},
    {.produit = POMME, .nom = "Pomme", .prixCentimes = 149, .quantite = 0},
    {.produit = COKE, .nom = "Coke", .prixCentimes = 299, .quantite = 0},
    {.produit = LAIT, .nom = "Lait", .prixCentimes = 649, .quantite = 0}
};

PuceProduit pucesProduits [] = {
    {.produit = FRAMBOISES, .uid = {0x04, 0x86, 0x8C, 0x5B, 0xB7, 0x2A, 0x81}},
    {.produit = POIRE, .uid = {0x04, 0x64, 0xCC, 0x5B, 0xB7, 0x2A, 0x81}},
    {.produit = POIRE, .uid = {0x04, 0x99, 0x78, 0x5B, 0xB7, 0x2A, 0x81}},
    {.produit = POIRE, .uid = {0x04, 0xB1, 0xD2, 0x5A, 0xB7, 0x2A, 0x81}},
    {.produit = POIRE, .uid = {0x04, 0x7B, 0x3F, 0x5C, 0xB7, 0x2A, 0x81}},
    {.produit = POIRE, .uid = {0x04, 0x69, 0x21, 0x5D, 0xB7, 0x2A, 0x81}},
    {.produit = POIRE, .uid = {0x04, 0x39, 0x27, 0x5D, 0xB7, 0x2A, 0x81}},
    {.produit = POMME, .uid = {0x04, 0x2D, 0xA7, 0x5C, 0xB7, 0x2A, 0x81}},
    {.produit = POMME, .uid = {0x04, 0x2B, 0x3F, 0x5C, 0xB7, 0x2A, 0x81}},
    {.produit = COKE, .uid = {0x04, 0xE5, 0x58, 0x5D, 0xB7, 0x2A, 0x81}},
    {.produit = LAIT, .uid = {0x04, 0x14, 0xD5, 0x5B, 0xB7, 0x2A, 0x81}}
};

char uidStringDernierePuceLue[30];
byte uidDernierePuceLue[10];
byte grandeurUidDernierePuceLue;
unsigned long msDernierePuceLue = 0;

// -- Clavier matriciel 4x4 --

constexpr byte CLAVIER_NB_LIGNES = 4;
constexpr byte CLAVIER_NB_COLS = 4;

char clavierTouches[CLAVIER_NB_LIGNES][CLAVIER_NB_COLS] = {
    {'1', '2', '3', 'F'},
    {'4', '5', '6', 'E'},
    {'7', '8', '9', 'D'},
    {'A', '0', 'B', 'C'}
};
byte clavierPinsLignes[CLAVIER_NB_LIGNES] = {33, 32, 31, 30};
byte clavierPinsCols[CLAVIER_NB_COLS] = {37, 36, 35, 34};

Keypad clavier = Keypad(
    makeKeymap(clavierTouches),
    clavierPinsLignes,
    clavierPinsCols,
    CLAVIER_NB_LIGNES,
    CLAVIER_NB_COLS
);

// -- Affichage LCD 16x4 charactères --
constexpr uint8_t LCD_PIN_RS = 27;
constexpr uint8_t LCD_PIN_E = 26;
constexpr uint8_t LCD_PIN_DATA0 = 25;
constexpr uint8_t LCD_PIN_DATA1 = 24;
constexpr uint8_t LCD_PIN_DATA2 = 23;
constexpr uint8_t LCD_PIN_DATA3 = 22;
LiquidCrystal lcd(27, 26, 25, 24, 23, 22);

/*
 * Fonctions
 */

/**
 * Convertir des bytes en format hexadécimal lisible à l'humain
 * @param data Bytes originaux
 * @param length Nombre de bytes
 * @param outBuffer Référence vers le string de sortie
 */
void convertirBytesToHex(const uint8_t* data, size_t length, char* outBuffer) {
    static const char hexChars[] = "0123456789ABCDEF";

    if (length == 0) {
        outBuffer[0] = '\0';
        return;
    }

    if (length > 10) {
        length = 10;
    }

    size_t pos = 0;

    for (size_t i = 0; i < length; ++i) {
        outBuffer[pos++] = hexChars[(data[i] >> 4) & 0x0F];
        outBuffer[pos++] = hexChars[data[i] & 0x0F];

        if (i < length - 1) {
            outBuffer[pos++] = ' ';
        }
    }

    outBuffer[pos] = '\0';
}

/**
 * Formater un montant en cents en dollars
 * @param montantCents Montant en cents
 * @param buffer Buffer de sortie
 * @param tailleBuffer Taille du buffer de sortie
 */
void formaterMontant(uint32_t montantCents, char* buffer, size_t tailleBuffer) {
    snprintf(buffer, tailleBuffer, "%lu.%02lu $",
             montantCents / 100,
             montantCents % 100);
}

/**
 * Afficher un message sur l'écran LCD
 * @param ligne1 Texte à afficher sur la première ligne du LCD
 * @param ligne2 Texte à afficher sur la deuxième ligne du LCD
 * @param ligne3 Texte à afficher sur la troisième ligne du LCD
 * @param ligne4 Texte à afficher sur la quatrième ligne du LCD
 */
void afficherMessageLCD(const char* ligne1 = "", const char* ligne2 = "", const char* ligne3 = "", const char* ligne4 = "") {
    lcd.begin(16,4);
    lcd.clear();
    lcd.setCursor(0,0);
    lcd.print(ligne1);
    lcd.setCursor(0,1);
    lcd.print(ligne2);
    lcd.setCursor(0,2);
    lcd.print(ligne3);
    lcd.setCursor(0,3);
    lcd.print(ligne4);
}

/**
 * Afficher l'écran d'accueil des administrateurs
 */
void afficherAccueilAdmin() {
    afficherMessageLCD(
        "",
        "1 - Menu commis",
        "2 - Menu admin.",
        "C - Sortie");

    etatDuProgramme = ACCUEIL_ADMIN;
    estNotificationAffichee = false;
}

/**
 * Afficher le menu du commis
 */
void afficherMenuCommis() {
    afficherMessageLCD(
        "Menu commis",
        "1 - Retirer item",
        "2 - Annuler txn.",
        "C - Sortie");

    etatDuProgramme = MENU_COMMIS;
    estNotificationAffichee = false;
}

/**
 * Afficher le menu des fonctions administratives
 */
void afficherMenuAdmin() {
    afficherMessageLCD(
        "",
        "1 - Gestion util",
        "2 - Mod. refus",
        "C - Sortie");

    etatDuProgramme = MENU_ADMIN;
    estNotificationAffichee = false;
}

/**
 * Afficher l'écran du mode de retrait d'articles
 */
void afficherModeRetrait() {
    afficherMessageLCD(
        "Scanner",
        "article a",
        "retirer...");

    etatDuProgramme = ADMIN_RETIRER_ITEMS;
    estNotificationAffichee = false;
}

/**
 * Afficher l'écran d'attente de scan d'un carte utilisateur
 */
void afficherGestionUtilisateurAttente() {
    afficherMessageLCD(
        "Scannez une",
        "carte RFID pour",
        "l'utilisateur...");

    etatDuProgramme = GESTION_UTILISATEUR_ATTENTE;
    estNotificationAffichee = false;
}

/**
 * Afficher l'écran de modification des chances de refus
 */
void afficherModificationChancesRefus() {
    afficherMessageLCD(
        "Chance refus :",
        "1 sur x",
        "B - Confirmer",
        "C - Annuler");

    etatDuProgramme = ADMIN_MODIF_CHANCES_REFUS;
    estNotificationAffichee = false;
}

/**
 * Afficher l'écran de paiement
 */
void afficherEcranPaiement() {
    char totalPanierStr[16];
    formaterMontant(totalPanier, totalPanierStr, sizeof(totalPanierStr));

    afficherMessageLCD(
        "Paiement",
        totalPanierStr,
        "",
        "C - Annuler");

    etatDuProgramme = PAIEMENT_ATTENTE;
    estNotificationAffichee = false;
}

/**
 * Réinitialiser le programme
 *
 * Vide le panier et retourne à l'écran d'accueil
 */
void reinitialiser() {
    Serial.println("(système) Réinitialisation en cours");

    for (Produit& p : produits) {
        p.quantite = 0;
    }

    totalPanier = 0;

    afficherMessageLCD(
        "  Bienvenue au  ",
        " Magasin Maxus! ",
        "",
        " Systeme pret.  ");

    estNotificationAffichee = false;
    etatDuProgramme = PRET;
}

/**
 * Afficher l'écran "prêt" avec le total du panier
 */
void afficherEcranDefaut() {
    char totalPanierStr[16];
    formaterMontant(totalPanier, totalPanierStr, sizeof(totalPanierStr));

    afficherMessageLCD("Total panier :",
        totalPanierStr,
        "",
        "B - Paiement");

    estNotificationAffichee = false;
    etatDuProgramme = PRET;
}

/**
 * Trouver et retourne un produit de la base de données selon le UID de la puce spécifié
 * @param uid UID de la puce RFID
 * @param uidSize Grandeur du UID
 * @return La référence vers le produit dans la base de données
 */
Produit* trouverProduit(const byte* uid, byte uidSize) {
    if (uidSize != 7) return nullptr;

    for (PuceProduit& pt : pucesProduits) {
        if (memcmp(pt.uid, uid, 7) == 0) {
            for (Produit& p : produits) {
                if (p.produit == pt.produit) {
                    return &p;
                }
            }
        }
    }

    return nullptr;
}

/**
 * Recalculer le total du panier
 */
void recalculerTotal() {
    totalPanier = 0;
    for (const Produit& p : produits) {
        totalPanier += p.quantite * p.prixCentimes;
    }
}

/**
 * Modifier la quantité d'un produit dans le panier
 * @param produit Produit à modifier
 * @param variation Variation de la quantité (+1 ou -1)
 */
void modifierQuantiteProduit(Produit* produit, int variation) {
    produit->quantite += variation;
    recalculerTotal();

    char prixProduit[16];
    formaterMontant(produit->prixCentimes, prixProduit, sizeof(prixProduit));

    char stringPrixProduit[32];

    if (variation < 0) {
        snprintf(stringPrixProduit, sizeof(stringPrixProduit),
                 "Reste %d @ %s", produit->quantite, prixProduit);

        afficherMessageLCD(
            "Article retire:",
            produit->nom,
            stringPrixProduit,
            "C - Sortir");
    } else {
        snprintf(stringPrixProduit, sizeof(stringPrixProduit),
                 "%d @ %s", produit->quantite, prixProduit);

        afficherMessageLCD(produit->nom, stringPrixProduit);
    }
}

/**
 * Trouver et retourne les détails d'un utilisateur selon le UID de badge spécifié
 * @param uid UID de la puce RFID
 * @param uidSize Grandeur du UID
 * @return La référence vers l'utilisateur dans la base de donnée
 */
CarteUtilisateurs* trouverUtilisateur(const byte* uid, byte uidSize) {
    if (uidSize != 7) return nullptr;

    for (CarteUtilisateurs& c : cartesUtilisateurs) {
        if (memcmp(c.uid, uid, 7) == 0) {
            return &c;
        }
    }

    return nullptr;
}

/**
 * Changer le rôle de l'utilisateur spécifié pour l'autre rôle disponible
 * @param utilisateur L'utilisateur auquel changer le rôle
 */
void basculeRoleUtilisateur(CarteUtilisateurs* utilisateur) {
    utilisateur->role = utilisateur->role == ADMINISTRATEUR ? COMMIS : ADMINISTRATEUR;
}

/**
 * Ajouter un utilisateur sans nom
 * @param uid UID de la puce RFID/NFC de l'utilisateur
 * @param role Rôle de l'utilisateur
 * @return Si l'ajout a réussi
 */
bool ajoutUtilisateur(const byte* uid, const RoleUtilisateur role) {
    if (nbUtilisateurs >= PARAM_NB_MAX_UTILS)
        return false;

    CarteUtilisateurs& carte = cartesUtilisateurs[nbUtilisateurs];

    memcpy(carte.uid, uid, sizeof(carte.uid));
    carte.role = role;
    strcpy(carte.nom, "Utilisateur");

    nbUtilisateurs++;

    return true;
}

/**
 * Supprimer l'utilisateur sélectionné
 */
void supprimerUtilisateur() {
    for (int i = 0; i < nbUtilisateurs; ++i) {
        if (memcmp(cartesUtilisateurs[i].uid, gestionUtilisateurSelectionne->uid, 7) == 0) {

            for (int j = i; j < nbUtilisateurs - 1; ++j) {
                cartesUtilisateurs[j] = cartesUtilisateurs[j + 1];
            }

            nbUtilisateurs--;
            cartesUtilisateurs[nbUtilisateurs] = {};
            cartesUtilisateurs[nbUtilisateurs].role = COMMIS;

            return;
        }
    }
}

/**
 * Déconnecter l'utilisateur et retourner au panier
 */
void deconnecterUtilisateur() {
    Serial.println("(utilisateur) Déconnexion");
    gestionUtilisateurSelectionne = nullptr;
    afficherEcranDefaut();
}

/*
 * Fonction SETUP Arduino
 */
void setup() {
    // On attends le démarrage de l'Arduino et de sa sortie série
    Serial.begin(115200);
    delay(500);

    // On active le SS de l'Arduino pour le protocole SPI
    pinMode(SS, OUTPUT);
    digitalWrite(SS, HIGH);

    // On désactive le SS du RFID pour démarrer
    pinMode(RFID_PIN_SS, OUTPUT);
    digitalWrite(RFID_PIN_SS, HIGH);

    // Démarrage du protocole SPI
    SPIClass::begin();

    // Initialisation du lecteur RFID
    rfid.PCD_Init();
    delay(100);
    rfid.PCD_DumpVersionToSerial();

    // Initialisation de l'affichage LCD et premier message
    reinitialiser();
}

/*
 * Fonction LOOP Arduino
 */
void loop() {
    unsigned long msActuel = millis();

    // Obtention de la valeur actuelle du clavier
    char key = clavier.getKey();

    if (key != NO_KEY) {
        Serial.print("(système) Touche appuyée au clavier : ");
        Serial.println(key);
    }

    // Menu commis - Retrait item
    if (etatDuProgramme == MENU_COMMIS && key == '1') {
        Serial.println("(admin/commis) Début retrait articles");
        afficherModeRetrait();
        return;
    }

    // Menu commis - Annulation de la transaction
    if (etatDuProgramme == MENU_COMMIS && key == '2') {
        Serial.println("(admin/commis) Annulation de la transaction");
        Serial.println("(admin) Déconnexion");
        reinitialiser();
        return;
    }

    // Menu commis - Sortie du menu administrateur
    if ((etatDuProgramme == MENU_COMMIS || etatDuProgramme == ADMIN_RETIRER_ITEMS) && key == 'C') {
        deconnecterUtilisateur();
        return;
    }

    // Menu commis - Bloquer tout action inattendue
    if (etatDuProgramme == MENU_COMMIS) return;

    // Menu modification des chances de refus de transaction - Gestion des touches de chiffre
    if (etatDuProgramme == ADMIN_MODIF_CHANCES_REFUS && key != NO_KEY && key != 'A' && key != 'B' && key != 'C' && key != 'D' && key != 'E' && key != 'F') {
        /*
         * % s'assure que le nouveau nombre ne dépasse pas 999 999
         * * décale tous les chiffres existant vers la gauche pour laisser la place au nouveau chiffre
         * (key - '0') = nouveau chiffre (le calcul fonctionne selon le code dans la table ASCII des caractères)
         */
        entreeEnCoursNumerique = (entreeEnCoursNumerique % 100000) * 10 + (key - '0');

        // On affiche le nouveau nombre
        char stringChanceRefus[32];
        snprintf(stringChanceRefus, sizeof(stringChanceRefus), "1 sur %lu",
                 entreeEnCoursNumerique);

        afficherMessageLCD(
            "Chance refus :",
            stringChanceRefus,
            "B - Confirmer",
            "C - Annuler");

        return;
    } else if (etatDuProgramme == ADMIN_MODIF_CHANCES_REFUS && (key == 'B' || key == 'C')) {
        // Menu modification des chances de refus de transaction - Autres actions
        switch (key) {
            // B - Sauvegarder
            case 'B':
                // On sauvegarde toute entrée sauf 0
                if (entreeEnCoursNumerique == 0) return;
                Serial.print("(admin) Nouvelle probabilité de refus de transaction : 1 sur ");
                Serial.println(entreeEnCoursNumerique);
                chance1SurXPaiementRefuse = entreeEnCoursNumerique;
                deconnecterUtilisateur();
                return;
            // C - Annulation
            case 'C':
                Serial.println("(admin) Modification des probabilités de refus de transaction annulée");
                deconnecterUtilisateur();
                return;
        }
    }
    // Menu modification des chances de refus de transaction - Autres actions
    else if (etatDuProgramme == ADMIN_MODIF_CHANCES_REFUS) return;

    // Accueil admin - Détection du prochain menu
    if (etatDuProgramme == ACCUEIL_ADMIN) {
        switch (key) {
            case '1':
                afficherMenuCommis();
                break;

            case '2':
                afficherMenuAdmin();
                break;

            case 'C':
                deconnecterUtilisateur();
                break;

            default:
                break;
        }

        return;
    }

    // Menu administrateur - Détection du prochain menu
    if (etatDuProgramme == MENU_ADMIN) {
        switch (key) {
            case '1':
                Serial.println("(admin) Entrée dans la gestion d'utilisateurs, en attente de la carte à gérer...");
                afficherGestionUtilisateurAttente();
                break;

            case '2':
                Serial.println("(admin) Entrée dans le menu de modification de la probabilité de refus de transaction");
                entreeEnCoursNumerique=0;
                afficherModificationChancesRefus();
                break;

            case 'C':
                deconnecterUtilisateur();
                break;

            default:
                return;
        }
    }

    // Menu de gestion d'un utilisateur prêt - Gestion des actions/prochain menu
    if (etatDuProgramme == GESTION_UTILISATEUR_PRET) {
        switch (key) {
            case '1':
                if (gestionUtilisateurSelectionne != nullptr && gestionUtilisateurSelectionne->role == COMMIS) {
                    basculeRoleUtilisateur(gestionUtilisateurSelectionne);
                    Serial.print("(admin) ");
                    Serial.print(gestionUtilisateurSelectionne->nom);
                    Serial.println(" est maintenant administrateur.");
                } else if (gestionUtilisateurSelectionne != nullptr && gestionUtilisateurSelectionne->role == ADMINISTRATEUR) {
                    return;
                } else {
                    ajoutUtilisateur(gestionUtilisateurUidNouveau, ADMINISTRATEUR);
                    Serial.println("(admin) Nouvel administrateur ajouté");
                }
                break;

            case '2':
                if (gestionUtilisateurSelectionne != nullptr && gestionUtilisateurSelectionne->role == ADMINISTRATEUR) {
                    basculeRoleUtilisateur(gestionUtilisateurSelectionne);
                    Serial.print("(admin) ");
                    Serial.print(gestionUtilisateurSelectionne->nom);
                    Serial.println(" est maintenant commis.");
                } else if (gestionUtilisateurSelectionne != nullptr && gestionUtilisateurSelectionne->role == COMMIS) {
                    return;
                } else {
                    ajoutUtilisateur(gestionUtilisateurUidNouveau, COMMIS);
                    Serial.println("(admin) Nouveau commis ajouté");
                }
                break;

            case '3':
                if (gestionUtilisateurSelectionne == nullptr) return;

                Serial.print("(admin) ");
                Serial.print(gestionUtilisateurSelectionne->nom);
                Serial.println(" a été retiré de la liste des utilisateurs");
                supprimerUtilisateur();
                break;

            case 'C':
                break;

            default:
                return;
        }

        deconnecterUtilisateur();
        return;
    }

    // Panier prêt - Démarrage du processus de paiement
    if (etatDuProgramme == PRET && key == 'B') {
        Serial.println("(client) Démarrage du paiement, en attente de la carte de paiement...");

        afficherEcranPaiement();
    }

    // Paiement en attente - Annulation du paiement
    if (etatDuProgramme == PAIEMENT_ATTENTE && key == 'C') {
        Serial.println("(client) Annulation du paiement");
        afficherMessageLCD("Paiement", "annule");

        delay(2000);

        afficherEcranDefaut();
    }

    // Retour au total du panier après 2 seconds de la dernière notification non bloquante
    if (msActuel > msDernierePuceLue + 2000 && estNotificationAffichee && etatDuProgramme == PRET)
        afficherEcranDefaut();

    // Lecture RFID - Détecter la présence d'une carte
    if (!rfid.PICC_IsNewCardPresent()) {
        return;
    }

    // Lecture RFID - Lecture du UID
    if (!rfid.PICC_ReadCardSerial()) {
        return;
    }

    // Lecture RFID - considérer la lecture comme invalide si elle est trop proche de la dernière
    if (msActuel - msDernierePuceLue < 100UL) {
        msDernierePuceLue = msActuel;

        rfid.PICC_HaltA();
        rfid.PCD_StopCrypto1();

        return;
    }

    // Lecture RFID - Stockage des valeurs de la carte
    memcpy(uidDernierePuceLue, rfid.uid.uidByte, rfid.uid.size);
    grandeurUidDernierePuceLue = rfid.uid.size;

    convertirBytesToHex(
        uidDernierePuceLue,
        grandeurUidDernierePuceLue,
        uidStringDernierePuceLue
    );

    msDernierePuceLue = millis();

    // Lecture RFID - Fin de la communication avec le lecteur
    rfid.PICC_HaltA();
    rfid.PCD_StopCrypto1();

    Serial.print("(RFID) Puce lue :");
    Serial.println(uidStringDernierePuceLue);

    // Paiement en attente - Fin du paiement si carte détectée
    if (etatDuProgramme == PAIEMENT_ATTENTE &&
        grandeurUidDernierePuceLue == 7 &&
        memcmp(uidDernierePuceLue, uidCartePaiement, 7) == 0) {
        Serial.println("(client) Carte de paiement détectée, en attente de la réponse...");

        etatDuProgramme = PAIEMENT_COURS;

        afficherMessageLCD("Traitement du", "paiement en", "cours...");

        delay(3000);

        // Refus aléatoire de transaction
        if (msActuel%chance1SurXPaiementRefuse == 0) {
            Serial.println("(système) Transaction refusée");
            afficherMessageLCD("Paiement", "refuse.");
            delay(5000);

            afficherEcranDefaut();
            return;
        }

        Serial.println("(système) Transaction acceptée");
        afficherMessageLCD("Paiement", "accepte.");
        delay(5000);

        reinitialiser();

        return;
    }

    // Paiement en attente - Blocage de toute action inattendue
    if (etatDuProgramme == PAIEMENT_ATTENTE || etatDuProgramme == PAIEMENT_COURS || etatDuProgramme == PAIEMENT_TERMINE)
        return;

    CarteUtilisateurs* utilisateurScanne = trouverUtilisateur(uidDernierePuceLue, grandeurUidDernierePuceLue);

    // Gestion utilisateur - Scan du badge de l'utilisateur
    if (etatDuProgramme == GESTION_UTILISATEUR_ATTENTE) {
        if (grandeurUidDernierePuceLue != 7) {
            Serial.println("(admin) Longueur UID incompatible");
            afficherMessageLCD(
                "Carte invalide",
                "UID incompatible",
                "Scannez une",
                "autre carte...");
            return;
        }

        gestionUtilisateurSelectionne = utilisateurScanne;

        if (gestionUtilisateurSelectionne != nullptr) {

            Serial.print("(admin) Carte utilisateur détectée : ");
            Serial.println(gestionUtilisateurSelectionne->nom);

            if (gestionUtilisateurSelectionne->role == COMMIS) {
                afficherMessageLCD(
                    gestionUtilisateurSelectionne->nom,
                    "1 - Promouvoir  ",
                    "3 - Supprimer   ",
                    "C - Sortie      ");
                etatDuProgramme = GESTION_UTILISATEUR_PRET;
            } else if (gestionUtilisateurSelectionne->role == ADMINISTRATEUR) {
                afficherMessageLCD(
                    gestionUtilisateurSelectionne->nom,
                    "2 - Retrograder ",
                    "3 - Supprimer   ",
                    "C - Sortie      ");
                etatDuProgramme = GESTION_UTILISATEUR_PRET;
            } else {
                Serial.println("(système) Utilisateur impossible à modifier");
                afficherMessageLCD(
                    gestionUtilisateurSelectionne->nom,
                    "Gestion imposs.",
                    "",
                    "Desole");
                delay(2000);
                deconnecterUtilisateur();
            }
        } else {
            Serial.println("(admin) Nouvelle carte d'utilisateur scannée");
            memcpy(gestionUtilisateurUidNouveau, uidDernierePuceLue, 7);
            afficherMessageLCD(
                "Nouv utilisateur",
                "1 - Aj. admin.",
                "2 - Aj. commis",
                "C - Annuler");
            etatDuProgramme = GESTION_UTILISATEUR_PRET;
        }

        return;
    }

    // Panier prêt - Affichage du menu pour l'utilisateur en présence de sa carte d'accès
    if (utilisateurScanne != nullptr) {
        Serial.print("(utilisateur) Utilisateur connecté : ");
        Serial.println(utilisateurScanne->nom);

        if (utilisateurScanne->role == COMMIS) {
            afficherMenuCommis();
        } else if (utilisateurScanne->role == ADMINISTRATEUR) {
            afficherAccueilAdmin();
        } else {
            Serial.println("(système) Aucune action disponible pour l'utilisateur, déconnexion.");
            afficherMessageLCD(
                utilisateurScanne->nom,
                "                ",
                "Aucune action   ",
                "disponible...   ");

            estNotificationAffichee = true;
        }

        return;
    }

    // Trouver le produit scannée
    Produit* produitScanne = trouverProduit(
        uidDernierePuceLue,
        grandeurUidDernierePuceLue
    );

    // Produit introuvable
    if (produitScanne == nullptr) {
        Serial.println("(système) Produit non reconnu");

        afficherMessageLCD("Produit", "introuvable");

        estNotificationAffichee = true;

        return;
    }
    Serial.print("(système) Produit scanné : ");
    Serial.println(produitScanne->nom);

    // Produit trouvé - Mode retrait
    if (etatDuProgramme == ADMIN_RETIRER_ITEMS) {
        if (produitScanne->quantite <= 0) {
            Serial.println("(système) Produit absent du panier, impossible d'en retirer un");
            afficherMessageLCD("Article absent", "du panier.", "", "C - Sortir");
        } else {
            Serial.println("(système) Article retiré du panier (quantité - 1)");
            modifierQuantiteProduit(produitScanne, -1);
        }
    }
    // Produit trouvé - Mode client (ajout)
    else {
        Serial.println("(système) Article ajouté au panier (quantité + 1)");
        modifierQuantiteProduit(produitScanne, 1);
    }

    estNotificationAffichee = true;
}