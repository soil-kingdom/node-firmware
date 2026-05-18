#include <Arduino.h>
#include <ArduinoECCX08.h>
#include <FlashStorage.h> 

struct SecureData {
  char uuid[37];
};

FlashStorage(secureStorage, SecureData);

void displayError(const String& error) {
  Serial.println();
  Serial.println(F("=== ERROR ==="));
  Serial.println(error);
  Serial.println();
  while (true) { delay(1000); }
}

void setup() {
  Serial.begin(9600); 
  delay(3000); 

  Serial.println(F("Initializing secure element..."));

  if (!ECCX08.begin()) {
    displayError(F("Secure element ATECC608 not found."));
  }

  const uint8_t KEY_SLOT = 0;
  uint8_t publicKeyRaw[64] = {0};
  
  if (!ECCX08.generatePrivateKey(KEY_SLOT, publicKeyRaw)) {
    displayError(F("Failed to read public key from Slot 0."));
  }

  String publicKeyHex;
  for (uint8_t i = 0; i < sizeof(publicKeyRaw); i++) {
    if (publicKeyRaw[i] < 16) publicKeyHex += '0';
    publicKeyHex += String(publicKeyRaw[i], HEX);
  }
  publicKeyHex.toUpperCase();

  SecureData data = secureStorage.read();
  String savedUuid = String(data.uuid);
  savedUuid.trim();

  Serial.println();
  Serial.println(F("=== DEVICE CONFIGURATION ==="));
  Serial.print(F("Public key: "));
  Serial.println(publicKeyHex);

  if (savedUuid.length() == 0) {
    Serial.println();
    Serial.println(F("No UUID found in memory."));
    Serial.println(F("Please enter the UUID for this board in the serial monitor:"));

    while (Serial.available() == 0) {
      delay(100);
    }

    String inputUuid = Serial.readStringUntil('\n');
    inputUuid.trim();

    if (inputUuid.length() > 36) {
      inputUuid = inputUuid.substring(0, 36);
    }

    inputUuid.toCharArray(data.uuid, sizeof(data.uuid));
    secureStorage.write(data);
    savedUuid = inputUuid;

    Serial.println(F("SUCCESS: UUID successfully saved to persistent memory!"));
  } else {
    Serial.print(F("Current UUID (loaded from memory): "));
    Serial.println(savedUuid);
  }

  Serial.println(F("============================"));
}

void loop() {
}