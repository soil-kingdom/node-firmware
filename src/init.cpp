#include <Arduino.h>
#include <ArduinoECCX08.h>

void displayError(const String& error) {
  Serial.println();
  Serial.println(F("=== ERROR ==="));
  Serial.println(error);
  Serial.println();
  while (true) { delay(1000); }
}

String formatToUUID(const String& raw32) {
  if (raw32.length() != 32) return raw32;
  return raw32.substring(0, 8) + "-" +
         raw32.substring(8, 12) + "-" +
         raw32.substring(12, 16) + "-" +
         raw32.substring(16, 20) + "-" +
         raw32.substring(20, 32);
}

void setup() {
  Serial.begin(9600); 
  while (!Serial) { 
    delay(10);
  }
  delay(1000);

  Serial.println(F("Initializing secure element..."));

  if (!ECCX08.begin()) {
    displayError(F("Secure element ATECC608 not found. Check your board model."));
  }

  const uint8_t KEY_SLOT = 0;
  const uint8_t DATA_SLOT = 8; 
  uint8_t publicKeyRaw[64] = {0};

  if (!ECCX08.locked()) {
    Serial.println(F("New/Unconfigured board detected!"));
    Serial.println(F("Writing and locking standard Arduino TLS profile..."));
    
    if (!ECCX08.writeConfiguration(ECCX08_DEFAULT_TLS_CONFIG)) {
      displayError(F("Failed to write ECCX08 configuration."));
    }

    if (!ECCX08.lock()) {
      displayError(F("Failed to lock ECCX08 configuration."));
    }

    Serial.println(F("SUCCESS: Device is now configured!"));
    Serial.println(F("IMPORTANT: Please UNPLUG and REPLUG the USB cable now, then restart."));
    
    while (true) { delay(1000); }
  }

  if (!ECCX08.generatePrivateKey(KEY_SLOT, publicKeyRaw)) {
    displayError(F("Failed to generate private key in Slot 0."));
  }

  String publicKeyHex;
  for (uint8_t i = 0; i < sizeof(publicKeyRaw); i++) {
    if (publicKeyRaw[i] < 16) publicKeyHex += '0';
    publicKeyHex += String(publicKeyRaw[i], HEX);
  }
  publicKeyHex.toUpperCase();

  uint8_t secureBuffer[32] = {0};
  ECCX08.readSlot(DATA_SLOT, secureBuffer, sizeof(secureBuffer));
  
  String cleanData = "";
  for(int i = 0; i < 32; i++) {
    if (secureBuffer[i] >= 32 && secureBuffer[i] <= 126) {
      cleanData += (char)secureBuffer[i];
    }
  }
  cleanData.trim();

  Serial.println();
  Serial.println(F("=== DEVICE CONFIGURATION ==="));
  Serial.print(F("Public key: "));
  Serial.println(publicKeyHex);
  
  if (cleanData.length() == 32 && secureBuffer[0] != 0xFF) {
    Serial.print(F("Current UUID (loaded from Crypto-Memory): "));
    Serial.println(formatToUUID(cleanData));
    Serial.println(F("Warning: Entering a new UUID will overwrite the current one."));
  } else {
    Serial.println(F("No UUID found in secure memory."));
  }

  Serial.println();
  Serial.println(F("Please enter the UUID for this board (Press Enter to validate):"));

  while (Serial.available() > 0) {
    Serial.read();
  }

  String inputUuid = "";
  bool entryComplete = false;

  while (!entryComplete) {
    if (Serial.available() > 0) {
      char c = Serial.read();
      
      if (c == '\n' || c == '\r') {
        if (inputUuid.length() > 0) {
          entryComplete = true; 
        }
      } 
      else if (c >= 32 && c <= 126) {
        if (inputUuid.length() < 36) { 
          inputUuid += c;
          Serial.print(c); 
        }
      }
    }
    delay(5); 
  }
  
  Serial.println(); 
  inputUuid.trim();

  String compressedUuid = inputUuid;
  compressedUuid.replace("-", "");
  
  if (compressedUuid.length() != 32) {
    Serial.println(F("Error: Invalid UUID format. Must contain 32 hex characters."));
    return;
  }

  uint8_t writeBuffer[32] = {0};
  memcpy(writeBuffer, compressedUuid.c_str(), 32);

  if (!ECCX08.writeSlot(DATA_SLOT, writeBuffer, sizeof(writeBuffer))) {
    displayError(F("Failed to write UUID into secure storage slot. Block size rejected."));
  }

  Serial.println(F("SUCCESS: UUID successfully saved to ATECC608 secure memory!"));
  Serial.print(F("Active UUID: "));
  Serial.println(formatToUUID(compressedUuid));
  Serial.println(F("============================"));
}

void loop() {
}