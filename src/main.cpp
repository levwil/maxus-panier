#include <Arduino.h>
#include <SPI.h>
#include <MFRC522.h>

#include "Keypad.h"
#include "LiquidCrystal.h"

// RC522 - SPI (Arduino Mega)
constexpr uint8_t RFID_SS_PIN  = 48;
constexpr uint8_t RFID_RST_PIN = 49;
constexpr uint8_t SPI_SCK_PIN  = 52;
constexpr uint8_t SPI_MISO_PIN = 50;
constexpr uint8_t SPI_MOSI_PIN = 51;

char lastUidRead[30];
byte lastUidReadByte[10];
byte lastUidReadSize;
unsigned long lastUidReadTime = 0;
uint32_t totalPanier = 0;
bool isNotificationShown = false;
bool isAdmin = false;
bool isCheckout = false;

// Remplacer par les AdminCards
const byte busCard[7] = {
    0x04, 0x35, 0x63, 0x92, 0x00, 0x17, 0x90
};

const byte creditCard[7] = {
    0x05, 0x80, 0xCF, 0x17, 0x6B, 0x53, 0x00
};

enum Produits {
    FRAMBOISES,
    POIRE,
    POMME,
    COKE,
    LAIT
};

struct Product {
    Produits produit;
    const char* name;
    uint32_t priceCents;
    int count;
};

struct ProductTags {
    Produits produit;
    byte uid[7];
};

struct AdminCard {
    const char* name;
    const byte uid[7];
};

Product products[] = {
    {.produit = FRAMBOISES, .name = "Framboises", .priceCents = 599, .count = 0},
    {.produit = POIRE, .name = "Poire", .priceCents = 99, .count = 0},
    {.produit = POMME, .name = "Pomme", .priceCents = 149, .count = 0},
    {.produit = COKE, .name = "Coke", .priceCents = 299, .count = 0},
    {.produit = LAIT, .name = "Lait", .priceCents = 649, .count = 0}
};

ProductTags productTags [] = {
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
AdminCard adminCards [] = {
    {.name = "William Levesque", .uid = {0x04, 0x35, 0x63, 0x92, 0x00, 0x17, 0x90}}
};

// Keypad

constexpr byte ROWS = 4;
constexpr byte COLS = 4;

char keys[ROWS][COLS] = {
    {'1', '2', '3', 'F'},
    {'4', '5', '6', 'E'},
    {'7', '8', '9', 'D'},
    {'A', '0', 'B', 'C'}
};
byte rowPins[ROWS] = {33, 32, 31, 30};
byte colPins[COLS] = {37, 36, 35, 34};

Keypad keypad = Keypad(
    makeKeymap(keys),
    rowPins,
    colPins,
    ROWS,
    COLS
);

MFRC522 rfid(RFID_SS_PIN, RFID_RST_PIN);

LiquidCrystal lcd(27, 26, 25, 24, 23, 22);

void displayMessage(const char* ligne1 = "", const char* ligne2 = "", const char* ligne3 = "", const char* ligne4 = "") {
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

void bytesToHex(const uint8_t* data, size_t length, char* outBuffer) {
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

Product* findProduct(const byte* uid, byte uidSize) {
    if (uidSize != 7) return nullptr;

    for (ProductTags& productTag : productTags) {
        if (memcmp(productTag.uid, uid, 7) == 0) {
            for (Product& product : products) {
                if (product.produit == productTag.produit) {
                    return &product;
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
    SPI.begin();

    rfid.PCD_Init();
    delay(100);

    rfid.PCD_DumpVersionToSerial();

    Serial.println(F("Scan PICC to see UID, SAK, type, and data blocks..."));


    // Display ver. 2
    lcd.begin(16,4);
    lcd.clear();
    lcd.setCursor(0,0);
    lcd.print("Attente d\'items");
}

void loop() {
    unsigned long currentMillis = millis();

    char key = keypad.getKey();

    if (key != NO_KEY) {
        Serial.println(key);
    }

    if (isAdmin && key == '1') {

        for (Product& product : products) {
            product.count = 0;
        }

        totalPanier = 0;

        lcd.begin(16,4);
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Panier supprime!");
        lcd.setCursor(0,2);
        lcd.print("Total panier :");
        lcd.setCursor(0,3);
        lcd.print("0.00 $");

        isNotificationShown = true;
        lastUidReadTime = currentMillis;

        Serial.println(F("Panier supprime !"));

        isAdmin=false;

        return;
    }

    if (isAdmin && key == 'C') {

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

        isNotificationShown=false;
        isAdmin = false;

        return;
    }

    if (isAdmin) return;

    if (key == 'B' && !isCheckout) {
        isCheckout = true;
        isNotificationShown=false;

        lcd.begin(16,4);
        lcd.clear();
        lcd.setCursor(0,0);
        lcd.print("Paiement");
        lcd.setCursor(0,1);
        lcd.print(totalPanier / 100);
        lcd.print(".");

        if (totalPanier % 100 < 10)
            lcd.print("0");

        lcd.print(totalPanier % 100);
        lcd.print(" $");
        lcd.setCursor(0,3);
        lcd.print("C - Annuler");
    }

    if (key == 'C' && isCheckout) {
        isCheckout = false;
        isNotificationShown=false;

        lcd.begin(16,4);
        lcd.clear();
        lcd.setCursor(0,0);
        lcd.print("Paiement ");
        lcd.setCursor(0,1);
        lcd.print("annule.");

        delay(2000);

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
    }

    if (currentMillis > lastUidReadTime + 2000 && isNotificationShown) {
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
        isNotificationShown=false;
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
    if (currentMillis - lastUidReadTime < 100UL) {
        lastUidReadTime = currentMillis;

        rfid.PICC_HaltA();
        rfid.PCD_StopCrypto1();

        return;
    }

    memcpy(lastUidReadByte, rfid.uid.uidByte, rfid.uid.size);
    lastUidReadSize = rfid.uid.size;

    bytesToHex(
        lastUidReadByte,
        lastUidReadSize,
        lastUidRead
    );

    lastUidReadTime = millis();

    // Finish communication with the RFID tag
    rfid.PICC_HaltA();
    rfid.PCD_StopCrypto1();

    if (isCheckout &&
        memcmp(lastUidReadByte, creditCard, 7) == 0) {

        lcd.begin(16,4);
        lcd.clear();
        lcd.setCursor(0,0);
        lcd.print("Traitement...");
        delay(3000);

        if (currentMillis%2 == 0) {
            lcd.begin(16,4);
            lcd.clear();
            lcd.setCursor(0,0);
            lcd.print("Paiement");
            lcd.setCursor(0,1);
            lcd.print("refuse.");
            delay(5000);

            lcd.begin(16,4);
            lcd.clear();
            lcd.setCursor(0,0);
            lcd.print("Paiement");
            lcd.setCursor(0,1);
            lcd.print(totalPanier / 100);
            lcd.print(".");

            if (totalPanier % 100 < 10)
                lcd.print("0");

            lcd.print(totalPanier % 100);
            lcd.print(" $");
            lcd.setCursor(0,3);
            lcd.print("C - Annuler");
            return;
        }
        lcd.begin(16,4);
        lcd.clear();
        lcd.setCursor(0,0);
        lcd.print("Accepte.");
        delay(5000);

        for (Product& product : products) {
            product.count = 0;
        }

        totalPanier = 0;

        lcd.begin(16,4);
        lcd.clear();
        lcd.setCursor(0,0);
        lcd.print("Attente d\'items");

        isNotificationShown = false;
        isCheckout = false;

    }

    if (isCheckout) return;

    // Reset cart using bus card
    if (lastUidReadSize == sizeof(busCard) &&
        memcmp(lastUidReadByte, busCard, sizeof(busCard)) == 0) {

        lcd.begin(16,4);
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Menu commis");
        lcd.setCursor(0,2);
        lcd.print("1 - Vider");
        lcd.setCursor(0,3);
        lcd.print("C - Annuler");

        isNotificationShown = false;
        isAdmin=true;

        return;
    }

    Product* product = findProduct(
        lastUidReadByte,
        lastUidReadSize
    );

    // Unknown product
    if (product == nullptr) {
        Serial.println(F("No product found!"));

        lcd.begin(16,4);
        lcd.clear();
        lcd.setCursor(0,0);
        lcd.print("Produit");
        lcd.setCursor(0,1);
        lcd.print("introuvable!");


        Serial.print(F("UID: "));
        Serial.println(lastUidRead);
        isNotificationShown = true;

        return;
    }

    // Increment product count
    product->count++;

    // Recalculate cart total
    totalPanier = 0;

    for (const Product& product : products) {
        totalPanier += product.count * product.priceCents;
    }

    // Serial output
    Serial.print(F("UID: "));
    Serial.println(lastUidRead);

    Serial.print(F("Product: "));
    Serial.println(product->name);

    Serial.print(F("Price : "));
    Serial.print(product->priceCents / 100);
    Serial.print(".");

    if (product->priceCents % 100 < 10)
        Serial.print("0");

    Serial.println(product->priceCents % 100);

    lcd.begin(16,4);
    lcd.clear();
    lcd.setCursor(0,0);
    lcd.print(product->name);
    lcd.setCursor(0,1);
    lcd.print(product->count);
    lcd.print(" @ ");
    lcd.print(product->priceCents / 100);
    lcd.print(".");

    if (product->priceCents % 100 < 10)
        lcd.print("0");

    lcd.print(product->priceCents % 100);
    lcd.print(" $");
    isNotificationShown = true;
}