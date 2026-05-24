#pragma once
#include <Arduino.h>
#include <ArduinoBLE.h>

// BLE registration flow:
//   1. Mobile reads BOARDID_CHAR  → node UUID (factory-provisioned via init script)
//   2. Mobile calls POST /node/register on backend
//   3. Backend returns server public key (hex)
//   4. Mobile writes that key into PUBKEY_CHAR
//   5. Node stores the key (getPubKey()) for future ECDSA verification

#define BLE_SERVICE_UUID      "e7c0b000-7a91-4f3d-9bee-2c1c5fa8b3a1"
#define BLE_BOARDID_CHAR_UUID "e7c0b001-7a91-4f3d-9bee-2c1c5fa8b3a1"
#define BLE_PUBKEY_CHAR_UUID  "e7c0b002-7a91-4f3d-9bee-2c1c5fa8b3a1"
#define BLE_LOCAL_NAME        "SK-Node"
#define BLE_PUBKEY_MAX_LEN    200

class BLEPairing {
public:
    explicit BLEPairing(const String& boardId);

    bool begin();
    void poll();

    bool isPubKeyReceived() const;
    String getPubKey() const;
    void clearPubKey();

private:
    String _boardId;
    bool   _pubKeyReceived;
    String _pubKey;

    BLEService        _service;
    BLECharacteristic _boardIdChar;
    BLECharacteristic _pubKeyChar;
};
