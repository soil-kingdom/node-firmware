#include "BLEPairing/BLEPairing.h"

BLEPairing::BLEPairing(const String& boardId)
    : _boardId(boardId),
      _pubKeyReceived(false),
      _service(BLE_SERVICE_UUID),
      _boardIdChar(BLE_BOARDID_CHAR_UUID, BLERead, 40),
      _pubKeyChar(BLE_PUBKEY_CHAR_UUID, BLEWriteWithoutResponse | BLEWrite, BLE_PUBKEY_MAX_LEN)
{
}

bool BLEPairing::begin() {
    if (!BLE.begin()) {
        Serial.println("[BLE] Failed to initialize (NINA firmware too old?)");
        return false;
    }

    _service.addCharacteristic(_boardIdChar);
    _service.addCharacteristic(_pubKeyChar);
    BLE.addService(_service);

    _boardIdChar.writeValue(_boardId.c_str());

    BLE.setLocalName(BLE_LOCAL_NAME);
    BLE.setAdvertisedService(_service);
    BLE.advertise();

    Serial.print("[BLE] Advertising as " BLE_LOCAL_NAME " — board ID: ");
    Serial.println(_boardId);

    return true;
}

void BLEPairing::poll() {
    BLE.poll();

    if (!_pubKeyChar.written()) return;

    int len = _pubKeyChar.valueLength();
    if (len <= 0 || len > BLE_PUBKEY_MAX_LEN) {
        Serial.print("[BLE] Ignoring public key with invalid length: ");
        Serial.println(len);
        return;
    }

    char buf[BLE_PUBKEY_MAX_LEN + 1] = {0};
    memcpy(buf, _pubKeyChar.value(), len);
    _pubKey = String(buf);
    _pubKeyReceived = true;

    Serial.print("[BLE] Public key received (");
    Serial.print(len);
    Serial.print(" bytes): ");
    Serial.println(_pubKey);
}

bool BLEPairing::isPubKeyReceived() const {
    return _pubKeyReceived;
}

String BLEPairing::getPubKey() const {
    return _pubKey;
}

void BLEPairing::clearPubKey() {
    _pubKeyReceived = false;
    _pubKey = "";
}
