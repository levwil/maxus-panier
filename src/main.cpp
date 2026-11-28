#include <Arduino.h>
#include <SPI.h>
#include <MFRC522.h>

#include "Keypad.h"
#include "LiquidCrystal.h"

enum TypeProduits {
    FRAMBOISES,
    POIRE,
    POMME,
    COKE,
    LAIT
};

struct Produit {
    TypeProduits produit;
    const char* name;
    uint32_t priceCents;
    int count;
};

struct PuceProduit {
    TypeProduits produit;
    byte uid[7];
};

struct CarteAdministrateur {
    const char* name;
    const byte uid[7];
};

enum EtatProgramme {
    PRET,
    ADMIN,
    PAIEMENT_ATTENTE,
    PAIEMENT_COURS,
    PAIEMENT_TERMINE
};

// RC522 - SPI (Arduino Mega)
constexpr uint8_t RFID_SS_PIN  = 48;
constexpr uint8_t RFID_RST_PIN = 49;
constexpr uint8_t SPI_SCK_PIN  = 52;
constexpr uint8_t SPI_MISO_PIN = 50;
constexpr uint8_t SPI_MOSI_PIN = 51;

char uidStringDernierePuceLue[30];
byte uidDernierePuceLue[10];
byte grandeurUidDernierePuceLue;
unsigned long msDernierePuceLue = 0;
uint32_t totalPanier = 0;
bool estNotificationAffichee = false;
EtatProgramme etatDuProgramme = PRET;

// Remplacer par les AdminCards
const byte uidCarteAdmin[7] = {
    0x04, 0x35, 0x63, 0x92, 0x00, 0x17, 0x90
};

const byte uidCartePaiement[7] = {
    0x05, 0x80, 0xCF, 0x17, 0x6B, 0x53, 0x00
};


Produit produits[] = {
    {.produit = FRAMBOISES, .name = "Framboises", .priceCents = 599, .count = 0},
    {.produit = POIRE, .name = "Poire", .priceCents = 99, .count = 0},
    {.produit = POMME, .name = "Pomme", .priceCents = 149, .count = 0},
    {.produit = COKE, .name = "Coke", .priceCents = 299, .count = 0},
    {.produit = LAIT, .name = "Lait", .priceCents = 649, .count = 0}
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
CarteAdministrateur cartesAdministrateur [] = {
    {.name = "William Levesque", .uid = {0x04, 0x35, 0x63, 0x92, 0x00, 0x17, 0x90}}
};

// Keypad

constexpr byte CLAVIER_NB_LGNS = 4;
constexpr byte CLAVIER_NB_COLS = 4;

char clavierTouches[CLAVIER_NB_LGNS][CLAVIER_NB_COLS] = {
    {'1', '2', '3', 'F'},
    {'4', '5', '6', 'E'},
    {'7', '8', '9', 'D'},
    {'A', '0', 'B', 'C'}
};
byte clavierPinsLgns[CLAVIER_NB_LGNS] = {33, 32, 31, 30};
byte clavierPinsCols[CLAVIER_NB_COLS] = {37, 36, 35, 34};

Keypad clavier = Keypad(
    makeKeymap(clavierTouches),
    clavierPinsLgns,
    clavierPinsCols,
    CLAVIER_NB_LGNS,
    CLAVIER_NB_COLS
);

MFRC522 rfid(RFID_SS_PIN, RFID_RST_PIN);

LiquidCrystal lcd(27, 26, 25, 24, 23, 22);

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

void reinitialiser() {
    for (Produit& p : produits) {
        p.count = 0;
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

void afficherEcranDefaut() {
    char totalPanierStr[16];

    snprintf(totalPanierStr, sizeof(totalPanierStr), "%lu.%02lu $",
             totalPanier / 100,
             totalPanier % 100);

    afficherMessageLCD("Total panier :",
        totalPanierStr,
        "",
        "B - Paiement");

    estNotificationAffichee = false;
    etatDuProgramme = PRET;
}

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

void setup() {
    Serial.begin(115200);
    delay(500);

    // Keep the Mega in SPI master mode
    pinMode(SS, OUTPUT);
    digitalWrite(SS, HIGH);

    // Deselect RFID reader
    pinMode(RFID_SS_PIN, OUTPUT);
    digitalWrite(RFID_SS_PIN, HIGH);

    // Initialize hardware SPI (D50, D51, D52)
    SPIClass::begin();

    rfid.PCD_Init();
    delay(100);

    rfid.PCD_DumpVersionToSerial();

    reinitialiser();
}

void loop() {
    unsigned long msActuel = millis();

    char key = clavier.getKey();

    if (key != NO_KEY) {
        Serial.print("Touche appuyée au clavier :");
        Serial.println(key);
    }

    if (etatDuProgramme == ADMIN && key == '1') {
        Serial.println("(admin) Réinitialisation");
        reinitialiser();
        return;
    }

    if (etatDuProgramme == ADMIN && key == 'C') {
        Serial.println("(admin) Déconnexion et sortie du panneau administrateur.");
        afficherEcranDefaut();
        return;
    }

    if (etatDuProgramme == ADMIN) return;

    if (etatDuProgramme == PRET && key == 'B') {
        char totalPanierStr[16];

        snprintf(totalPanierStr, sizeof(totalPanierStr), "%lu.%02lu $",
                 totalPanier / 100,
                 totalPanier % 100);

        afficherMessageLCD(
            "Paiement",
            totalPanierStr,
            "",
            "C - Annuler");

        etatDuProgramme = PAIEMENT_ATTENTE;
        estNotificationAffichee = false;
    }

    if (etatDuProgramme == PAIEMENT_ATTENTE && key == 'C') {
        lcd.begin(16,4);
        lcd.clear();
        lcd.setCursor(0,0);
        lcd.print("Paiement ");
        lcd.setCursor(0,1);
        lcd.print("annule.");

        delay(2000);

        afficherEcranDefaut();
    }

    if (msActuel > msDernierePuceLue + 2000 && estNotificationAffichee) {
        lcd.begin(16,4);
        lcd.clear();
        lcd.setCursor(0,0);
        lcd.print("Total panier :");
        lcd.setCursor(0,1);
        lcd.print(totalPanier / 100);
        lcd.print(".");

        if (totalPanier % 100 < 10)
            lcd.print("0");

        lcd.print(totalPanier % 100);
        lcd.print(" $");

        lcd.setCursor(0,3);
        lcd.print("B - Paiement");
        estNotificationAffichee = false;
    }

    // Check for a new card
    if (!rfid.PICC_IsNewCardPresent()) {
        return;
    }

    // Read the card UID
    if (!rfid.PICC_ReadCardSerial()) {
        return;
    }

    // Debounce
    if (msActuel - msDernierePuceLue < 100UL) {
        msDernierePuceLue = msActuel;

        rfid.PICC_HaltA();
        rfid.PCD_StopCrypto1();

        return;
    }

    memcpy(uidDernierePuceLue, rfid.uid.uidByte, rfid.uid.size);
    grandeurUidDernierePuceLue = rfid.uid.size;

    convertirBytesToHex(
        uidDernierePuceLue,
        grandeurUidDernierePuceLue,
        uidStringDernierePuceLue
    );

    msDernierePuceLue = millis();

    // Finish communication with the RFID tag
    rfid.PICC_HaltA();
    rfid.PCD_StopCrypto1();

    if (etatDuProgramme == PAIEMENT_ATTENTE &&
        memcmp(uidDernierePuceLue, uidCartePaiement, 7) == 0) {

        etatDuProgramme = PAIEMENT_COURS;

        afficherMessageLCD("Traitement du", "paiement en", "cours...");

        delay(3000);

        // Refus aléatoire de transaction
        if (msActuel%2 == 0) {
            afficherMessageLCD("Paiement", "refuse.");
            delay(5000);

            afficherEcranDefaut();
            return;
        }

        afficherMessageLCD("Paiement", "accepte.");
        delay(5000);

        reinitialiser();

        return;
    }

    if (etatDuProgramme == PAIEMENT_ATTENTE || etatDuProgramme == PAIEMENT_COURS || etatDuProgramme == PAIEMENT_TERMINE)
        return;

    if (grandeurUidDernierePuceLue == sizeof(uidCarteAdmin) &&
        memcmp(uidDernierePuceLue, uidCarteAdmin, sizeof(uidCarteAdmin)) == 0) {

        afficherMessageLCD(
            "Menu commis",
            "",
            "1 - Annuler txn.",
            "C - Sortie");

        etatDuProgramme = ADMIN;
        estNotificationAffichee = false;

        return;
    }

    Produit* produitScanne = trouverProduit(
        uidDernierePuceLue,
        grandeurUidDernierePuceLue
    );

    // Unknown product
    if (produitScanne == nullptr) {
        Serial.println(F("Tag scanné non-reconnu"));
        Serial.print(F("UID: "));
        Serial.println(uidStringDernierePuceLue);

        afficherMessageLCD("Produit", "introuvable");

        estNotificationAffichee = true;

        return;
    }

    // Increment product count
    produitScanne->count++;

    char stringPrixProduit[32];

    snprintf(stringPrixProduit, sizeof(stringPrixProduit), "%lu @ %lu.%02lu $",
             static_cast<unsigned long>(produitScanne->count),
             (produitScanne->priceCents / 100),
             (produitScanne->priceCents % 100));

    lcd.print(stringPrixProduit);

    // Recalculate cart total
    totalPanier = 0;

    for (const Produit& p : produits) {
        totalPanier += p.count * p.priceCents;
    }

    // Serial output
    Serial.print("Produit scannée : ");
    Serial.print(uidStringDernierePuceLue);
    Serial.print(" | ");
    Serial.print(produitScanne->name);
    Serial.print(" | ");
    Serial.println(stringPrixProduit);

    afficherMessageLCD(produitScanne->name, stringPrixProduit);

    estNotificationAffichee = true;
}