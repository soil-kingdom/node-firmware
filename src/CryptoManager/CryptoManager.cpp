/*
#include "CryptoManager/CryptoManager.h"

// ============= Constructor =============
CryptoManager::CryptoManager() 
    : state(CRYPTO_UNINITIALIZED), handshake_start_time(0) {
    memset(&stored_data, 0, sizeof(stored_data));
}

// ============= Lifecycle Management =============

void CryptoManager::init() {
    Serial.println("[CryptoManager] Initializing...");
    
    // Try to load key from EEPROM
    if (loadKeyFromEEPROM()) {
        state = CRYPTO_READY;
        Serial.println("[CryptoManager] EEPROM contains valid key - State: READY (skipping handshake)");
        Serial.print("[CryptoManager] Last pairing at: ");
        Serial.println(getLastPairingTime());
    } else {
        state = CRYPTO_UNINITIALIZED;
        Serial.println("[CryptoManager] EEPROM empty or invalid - State: UNINITIALIZED");
        Serial.println("[CryptoManager] Ready to begin handshake (PKT_INIT)");
    }
}

bool CryptoManager::isReady() const {
    return state == CRYPTO_READY;
}

CryptoState CryptoManager::getState() const {
    return state;
}

// ============= EEPROM Management =============

bool CryptoManager::loadKeyFromEEPROM() {
    CryptoStorageEEPROM temp;
    
    // Read from EEPROM
    EEPROM.get(CRYPTO_EEPROM_START, temp);
    
    // Check magic signature
    if (temp.magic_signature != CRYPTO_MAGIC_SIGNATURE) {
        Serial.println("[CryptoManager] EEPROM magic signature mismatch");
        return false;
    }
    
    // Validate stored key
    if (!validateStoredKey()) {
        Serial.println("[CryptoManager] Stored key validation failed");
        return false;
    }
    
    // Copy to member variable
    memcpy(&stored_data, &temp, sizeof(CryptoStorageEEPROM));
    
    Serial.println("[CryptoManager] Key loaded from EEPROM successfully");
    return true;
}

bool CryptoManager::saveKeyToEEPROM(const uint8_t* key, uint32_t timestamp) {
    if (!key) {
        Serial.println("[CryptoManager] Cannot save null key");
        return false;
    }
    
    // Prepare data
    CryptoStorageEEPROM temp;
    temp.magic_signature = CRYPTO_MAGIC_SIGNATURE;
    memcpy(temp.aes_key, key, CRYPTO_KEY_SIZE);
    temp.timestamp = timestamp;
    
    // Calculate and store checksum
    uint32_t checksum = calculateChecksum(key, CRYPTO_KEY_SIZE);
    memcpy(temp.checksum, &checksum, 4);
    
    // Write to EEPROM
    EEPROM.put(CRYPTO_EEPROM_START, temp);
    
    // Copy to member variable
    memcpy(&stored_data, &temp, sizeof(CryptoStorageEEPROM));
    
    Serial.println("[CryptoManager] Key saved to EEPROM successfully");
    Serial.print("[CryptoManager] Timestamp: ");
    Serial.println(timestamp);
    
    return true;
}

bool CryptoManager::clearEEPROM() {
    CryptoStorageEEPROM temp;
    memset(&temp, 0, sizeof(temp));
    temp.magic_signature = CRYPTO_MAGIC_EMPTY;
    
    EEPROM.put(CRYPTO_EEPROM_START, temp);
    memset(&stored_data, 0, sizeof(stored_data));
    
    Serial.println("[CryptoManager] EEPROM cleared");
    return true;
}

// ============= Key Access =============

const uint8_t* CryptoManager::getStoredKey() const {
    if (state == CRYPTO_READY) {
        return stored_data.aes_key;
    }
    return nullptr;
}

uint32_t CryptoManager::getLastPairingTime() const {
    return stored_data.timestamp;
}

// ============= State Transitions =============

void CryptoManager::beginHandshake() {
    state = CRYPTO_AWAITING_CHALLENGE;
    handshake_start_time = millis();
    Serial.println("[CryptoManager] Handshake started - State: AWAITING_CHALLENGE");
    Serial.println("[CryptoManager] Waiting for PKT_CHALLENGE from hub...");
}

void CryptoManager::setStateAwaitingSession() {
    state = CRYPTO_AWAITING_SESSION_OK;
    Serial.println("[CryptoManager] State: AWAITING_SESSION_OK");
    Serial.println("[CryptoManager] Waiting for PKT_SESSION_OK from hub...");
}

void CryptoManager::setStateReady() {
    state = CRYPTO_READY;
    Serial.println("[CryptoManager] State: READY - Session established!");
}

void CryptoManager::setStateError(const char* reason) {
    state = CRYPTO_ERROR;
    Serial.print("[CryptoManager] State: ERROR");
    if (reason) {
        Serial.print(" - ");
        Serial.print(reason);
    }
    Serial.println();
}

// ============= Timeout Checking =============

bool CryptoManager::isHandshakeTimedOut() const {
    if (state != CRYPTO_AWAITING_CHALLENGE && state != CRYPTO_AWAITING_SESSION_OK) {
        return false;
    }
    
    uint32_t elapsed = millis() - handshake_start_time;
    if (elapsed > HANDSHAKE_TIMEOUT) {
        Serial.print("[CryptoManager] Handshake timeout! Elapsed: ");
        Serial.print(elapsed);
        Serial.println(" ms");
        return true;
    }
    
    return false;
}

// ============= Private Helper Methods =============

bool CryptoManager::validateStoredKey() {
    // Verify magic signature
    if (stored_data.magic_signature != CRYPTO_MAGIC_SIGNATURE) {
        return false;
    }
    
    // Verify key is not all zeros
    bool all_zero = true;
    for (int i = 0; i < CRYPTO_KEY_SIZE; i++) {
        if (stored_data.aes_key[i] != 0) {
            all_zero = false;
            break;
        }
    }
    
    if (all_zero) {
        Serial.println("[CryptoManager] Stored key is all zeros - invalid");
        return false;
    }
    
    // Optional: Verify checksum
    uint32_t stored_checksum = 0;
    memcpy(&stored_checksum, stored_data.checksum, 4);
    uint32_t calculated = calculateChecksum(stored_data.aes_key, CRYPTO_KEY_SIZE);
    
    if (stored_checksum != calculated) {
        Serial.println("[CryptoManager] Checksum mismatch");
        return false;
    }
    
    return true;
}

uint32_t CryptoManager::calculateChecksum(const uint8_t* data, uint8_t len) {
    uint32_t checksum = 0;
    for (uint8_t i = 0; i < len; i++) {
        checksum += data[i];
        checksum = (checksum << 1) | (checksum >> 31);  // Rotate left
    }
    return checksum;
}
*/