/*
#ifndef CRYPTO_MANAGER_H
#define CRYPTO_MANAGER_H

#include <Arduino.h>
#include <EEPROM.h>

// ============= Constants =============
#define CRYPTO_EEPROM_START    0
#define CRYPTO_EEPROM_SIZE     32
#define CRYPTO_MAGIC_SIGNATURE 0xDEADBEEF
#define CRYPTO_MAGIC_EMPTY     0x00000000
#define CRYPTO_KEY_SIZE        16  // AES-128

// ============= EEPROM Layout (32 bytes) =============
// Offset 0-3   : Magic Signature (uint32_t)
//                0xDEADBEEF = key stored, 0x00000000 = empty
// Offset 4-19  : AES-128 Key (16 bytes)
// Offset 20-23 : Timestamp last pairing (uint32_t)
// Offset 24-31 : Checksum/reserved (8 bytes)

#pragma pack(push, 1)
struct CryptoStorageEEPROM {
    uint32_t magic_signature;           // 0-3
    uint8_t  aes_key[CRYPTO_KEY_SIZE];  // 4-19
    uint32_t timestamp;                 // 20-23
    uint8_t  checksum[8];               // 24-31
};
#pragma pack(pop)

// ============= Crypto State Machine =============
enum CryptoState : uint8_t {
    CRYPTO_UNINITIALIZED      = 0x00,
    CRYPTO_AWAITING_CHALLENGE = 0x01,
    CRYPTO_AWAITING_SESSION_OK = 0x02,
    CRYPTO_READY              = 0x03,
    CRYPTO_ERROR              = 0x04,
    CRYPTO_RESYNC_REQUIRED    = 0x05,
};

// ============= CryptoManager Class =============
class CryptoManager {
private:
    CryptoState state;
    CryptoStorageEEPROM stored_data;
    uint32_t handshake_start_time;
    const uint32_t HANDSHAKE_TIMEOUT = 60000;  // 60 seconds

    // Private helper methods
    bool validateStoredKey();
    uint32_t calculateChecksum(const uint8_t* data, uint8_t len);

public:
    CryptoManager();

    // Lifecycle management
    void init();
    bool isReady() const;
    CryptoState getState() const;
    
    // EEPROM management
    bool loadKeyFromEEPROM();
    bool saveKeyToEEPROM(const uint8_t* key, uint32_t timestamp);
    bool clearEEPROM();
    
    // Key access
    const uint8_t* getStoredKey() const;
    uint32_t getLastPairingTime() const;

    // State transitions
    void beginHandshake();
    void setStateAwaitingSession();
    void setStateReady();
    void setStateError(const char* reason = nullptr);
    
    // Timeout checking
    bool isHandshakeTimedOut() const;
};

#endif // CRYPTO_MANAGER_H
*/