#include <Arduino.h>
#include <SPI.h>
#include <ModbusMaster.h>
#include <ArduinoECCX08.h>
#include <FlashStorage.h>
#include "SensorReader/ModbusReader.h"
#include "LoRaCom/LoRaCom.h"
#include "BLEPairing/BLEPairing.h"
#include <Packet/Packet.h>
#include <uECC.h>
#include <ChaChaPoly.h>
#include <HKDF.h>
#include <SHA256.h>
#include <base64.hpp>

struct NodeConfig
{
  bool valid;
  char serverPubKey[BLE_PUBKEY_MAX_LEN + 1];
};

FlashStorage(flash_config, NodeConfig);

ModbusReader *modbusReader = nullptr;
LoRaCom *loRaCom = nullptr;
BLEPairing *blePairing = nullptr;

static String serverPubKey = "";

// State machine for sleep/wake cycle
enum NodeState
{
  SLEEP,       // Waiting for hub broadcast (PKT_INIT)
  WAITING_ACK, // Sent PKT_RESPONSE, waiting for PKT_ACK
  DEEP_SLEEP,  // ACK received, in deep sleep mode - ignoring all broadcasts for 1 minute
};

static NodeState currentState = SLEEP;
static uint32_t ackWaitStartTime = 0;
static uint32_t deepSleepStartTime = 0;
static const uint32_t ACK_TIMEOUT = 10000;         // 10 seconds timeout for PKT_ACK
static const uint32_t DEEP_SLEEP_DURATION = 60000; // 1 minute deep sleep

// Node UUID - derived at runtime from provisioned board UUID
static uint8_t NODE_UUID[4] = {0x00, 0x00, 0x00, 0x00};
static String BOARD_UUID_STR = "";

static String uuidToString(const uint8_t *uuid)
{
  char buffer[9];
  snprintf(buffer, sizeof(buffer), "%02X%02X%02X%02X", uuid[0], uuid[1], uuid[2], uuid[3]);
  return String(buffer);
}

// Returns the provisioned UUID from ECCX08 slot 8 (written by init.cpp).
// Halts if ECCX08 is unavailable or UUID not provisioned — run init.cpp first.
static String readBoardUUID()
{
  const uint8_t DATA_SLOT = 8;
  uint8_t buf[32] = {0};

  if (!ECCX08.begin())
  {
    Serial.println("[UUID] ERROR: ECCX08 not found. Check hardware.");
    while (true)
    {
      delay(1000);
    }
  }
  if (!ECCX08.locked())
  {
    Serial.println("[UUID] ERROR: ECCX08 not locked. Run the init sketch first.");
    while (true)
    {
      delay(1000);
    }
  }

  ECCX08.readSlot(DATA_SLOT, buf, sizeof(buf));
  String raw;
  for (int i = 0; i < 32; i++)
  {
    if (buf[i] >= 32 && buf[i] <= 126)
      raw += (char)buf[i];
  }
  raw.trim();

  if (raw.length() != 32)
  {
    Serial.println("[UUID] ERROR: UUID not provisioned in ECCX08 slot 8. Run the init sketch first.");
    while (true)
    {
      delay(1000);
    }
  }

  return raw.substring(0, 8) + "-" +
         raw.substring(8, 12) + "-" +
         raw.substring(12, 16) + "-" +
         raw.substring(16, 20) + "-" +
         raw.substring(20, 32);
}

// Extract first 4 bytes from a UUID string into a byte array.
// Mirrors the hub's getHubId() pattern: strips dashes, parses leading hex chars.
static void uuidToNodeId(const String &uuid, uint8_t nodeId[4])
{
  memset(nodeId, 0, 4);
  String hex = uuid;
  hex.replace("-", "");
  for (uint8_t i = 0; i < 4 && (i * 2 + 1) < (uint8_t)hex.length(); i++)
  {
    auto h = [](char c) -> uint8_t
    {
      if (c >= '0' && c <= '9')
        return c - '0';
      if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
      if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
      return 0;
    };
    nodeId[i] = (h(hex.charAt(i * 2)) << 4) | h(hex.charAt(i * 2 + 1));
  }
}

static bool isBroadcastPacket(const Packet &packet)
{
  for (int i = 0; i < 4; i++)
  {
    if (packet.header.dst[i] != 0xFF)
    {
      return false;
    }
  }
  return true;
}

static int ueccRng(uint8_t *dest, unsigned size) {
  return ECCX08.random(dest, size) ? 1 : 0;
}

// Extrait les 64 octets bruts (X||Y) d'une clé P-256 au format PEM SubjectPublicKeyInfo.
// Retourne 128 hex chars, ou "" en cas d'erreur.
static String extractRawKeyFromPEM(const String &pem)
{
  String b64 = pem;
  b64.replace("-----BEGIN PUBLIC KEY-----", "");
  b64.replace("-----END PUBLIC KEY-----", "");
  b64.replace("\\n", ""); // séquence littérale backslash+n envoyée par BLE
  b64.replace("\r", "");
  b64.replace("\n", "");
  b64.replace(" ", "");
  b64.trim();

  if (b64.length() == 0)
    return "";

  uint8_t der[128] = {0};
  unsigned int derLen = decode_base64((const unsigned char *)b64.c_str(), der);

  Serial.print("[PEM] DER décodé: ");
  Serial.print(derLen);
  Serial.println(" octets");

  // P-256 SubjectPublicKeyInfo = 91 octets DER : les 64 derniers = X||Y (sans le préfixe 0x04)
  if (derLen < 64)
  {
    Serial.println("[PEM] Erreur: DER trop court pour P-256");
    return "";
  }

  const uint8_t *keyBytes = der + (derLen - 64);
  String hex = "";
  for (uint8_t i = 0; i < 64; i++)
  {
    if (keyBytes[i] < 0x10)
      hex += '0';
    hex += String(keyBytes[i], HEX);
  }
  return hex;
}

static void hexToBytes(const String &hex, uint8_t *out, uint8_t len)
{
  for (uint8_t i = 0; i < len; i++)
  {
    auto h = [](char c) -> uint8_t
    {
      if (c >= '0' && c <= '9')
        return c - '0';
      if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
      if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
      return 0;
    };
    out[i] = (h(hex.charAt(i * 2)) << 4) | h(hex.charAt(i * 2 + 1));
  }
}

static uint8_t encryptPayload(
    const uint8_t *plaintext, uint8_t plaintextLen,
    const String &serverPubKeyHex,
    uint8_t *out, uint8_t outMaxLen)
{
  const uint8_t OVERHEAD = 64 + 12 + 16;
  if (serverPubKeyHex.length() != 128) {
    Serial.println("[ENCRYPT] Clé serveur invalide");
    return 0;
  }
  if ((uint16_t)plaintextLen + OVERHEAD > outMaxLen) {
    Serial.println("[ENCRYPT] Payload trop grand");
    return 0;
  }

  uint8_t serverPub[64];
  hexToBytes(serverPubKeyHex, serverPub, 64);

  // 1. Générer une paire éphémère P-256 en RAM
  uint8_t ephPriv[32];
  uint8_t ephPub[64];
  const struct uECC_Curve_t* curve = uECC_secp256r1();
  if (!uECC_make_key(ephPub, ephPriv, curve)) {
    Serial.println("[ENCRYPT] Échec génération clé éphémère");
    return 0;
  }

  // 2. ECDH
  uint8_t sharedSecret[32];
  if (!uECC_shared_secret(serverPub, ephPriv, sharedSecret, curve)) {
    Serial.println("[ENCRYPT] Échec ECDH");
    return 0;
  }

  // 3. HKDF-SHA256
  uint8_t keyNonce[44];
  hkdf<SHA256>(keyNonce, sizeof(keyNonce),
               sharedSecret, 32,
               nullptr, 0,
               (const uint8_t *)"sk-enc", 6);

  // 4. ChaCha20-Poly1305
  uint8_t ciphertext[PACKET_MAX_PAYLOAD];
  uint8_t tag[16];
  ChaChaPoly cipher;
  cipher.setKey(keyNonce, 32);
  cipher.setIV(keyNonce + 32, 12);
  cipher.encrypt(ciphertext, plaintext, plaintextLen);
  cipher.computeTag(tag, sizeof(tag));

  // 5. Assemblage : ephPub(64) | nonce(12) | ciphertext | tag(16)
  uint8_t pos = 0;
  memcpy(out + pos, ephPub, 64);               pos += 64;
  memcpy(out + pos, keyNonce + 32, 12);        pos += 12;
  memcpy(out + pos, ciphertext, plaintextLen); pos += plaintextLen;
  memcpy(out + pos, tag, 16);                  pos += 16;
  return pos;
}

static Packet buildResponsePacket(const Packet &initPacket)
{
  modbusReader->read();
  String plaintext = modbusReader->toPayload(BOARD_UUID_STR, millis());

  const uint8_t *rawData = (const uint8_t *)plaintext.c_str();
  uint8_t rawLen = (uint8_t)min((int)plaintext.length(), PACKET_MAX_PAYLOAD);

  Serial.println("[PACKET] Payload avant chiffrement:");
  Serial.println(plaintext);
  Serial.print("[PACKET] Taille: ");
  Serial.print(rawLen);
  Serial.println(" octets");

  Serial.print("[ENCRYPT] Clé publique stockée: ");
  if (serverPubKey.length() == 0)
  {
    Serial.println("(aucune)");
  }
  else
  {
    Serial.println(serverPubKey);
  }

  uint8_t packetBuffer[PACKET_MAX_PAYLOAD];
  uint8_t packetLen;

  if (serverPubKey.length() == 128)
  {
    packetLen = encryptPayload(rawData, rawLen, serverPubKey, packetBuffer, PACKET_MAX_PAYLOAD);
    if (packetLen == 0)
    {
      Serial.println("[ENCRYPT] Échec du chiffrement, réponse annulée");
      return Packet();
    }
    // Encodage base64 du payload chiffré
    uint8_t b64Buffer[PACKET_MAX_PAYLOAD + 4];
    unsigned int b64Len = encode_base64(packetBuffer, packetLen, b64Buffer);

    if (b64Len > PACKET_MAX_PAYLOAD)
    {
      Serial.print("[WARN] Payload base64 tronqué: ");
      Serial.print(b64Len);
      Serial.println(" -> 240 octets");
      b64Len = PACKET_MAX_PAYLOAD;
    }

    memcpy(packetBuffer, b64Buffer, b64Len);
    packetLen = (uint8_t)b64Len;
    packetBuffer[packetLen] = '\0'; // null-terminate pour l'affichage uniquement

    Serial.print("[PACKET] Payload chiffré + base64 (");
    Serial.print(packetLen);
    Serial.println(" octets):");
    Serial.println((char *)packetBuffer);
  }
  else
  {
    Serial.println("[WARN] Pas de clé publique — envoi en clair");
    memcpy(packetBuffer, rawData, rawLen);
    packetLen = rawLen;
  }

  return Packet(PKT_RESPONSE, NODE_UUID, initPacket.header.src, initPacket.header.seq, packetBuffer, packetLen);
}

void setup()
{
  Serial.begin(115200);

  unsigned long start = millis();
  while (!Serial && millis() - start < 3000)
    ;

  Serial.println("\n--- Starting LoRa + RS485 Multi-Sensors System ---");
  randomSeed(analogRead(0));
  uECC_set_rng(ueccRng);

  String boardUUID = readBoardUUID();
  BOARD_UUID_STR = boardUUID;
  uuidToNodeId(boardUUID, NODE_UUID);


  modbusReader = new ModbusReader();
  loRaCom = new LoRaCom();

  Serial.print("Node UUID: ");
  Serial.println(boardUUID);

  blePairing = new BLEPairing(boardUUID);
  if (!blePairing->begin())
  {
    Serial.println("WARNING: BLE pairing unavailable");
  }

  NodeConfig cfg = flash_config.read();
  if (cfg.valid)
  {
    String loaded = String(cfg.serverPubKey);
    if (loaded.startsWith("-----BEGIN"))
    {
      Serial.println("[Flash] Ancien format PEM détecté, conversion...");
      loaded = extractRawKeyFromPEM(loaded);
    }
    if (loaded.length() == 128)
    {
      serverPubKey = loaded;
      Serial.println("[Flash] Clé publique chargée (hex):");
      Serial.println(serverPubKey);
    }
    else
    {
      Serial.println("[Flash] Clé invalide en flash, ignorée. Effectuez le pairing BLE.");
    }
  }
  else
  {
    Serial.println("[Flash] Aucune clé publique stockée. Effectuez le pairing BLE.");
  }

  Serial.println("Waiting for hub broadcast (PKT_INIT)...");
}

void loop()
{
  Packet receivedPacket;

  if (blePairing)
  {
    blePairing->poll();

    if (blePairing->isPubKeyReceived())
    {
      String received = blePairing->getPubKey();
      blePairing->clearPubKey();

      Serial.println("[BLE] Clé reçue:");
      Serial.println(received);

      String keyHex = received;
      if (received.startsWith("-----BEGIN"))
      {
        Serial.println("[BLE] Format PEM détecté, extraction de la clé brute...");
        keyHex = extractRawKeyFromPEM(received);
      }

      if (keyHex.length() != 128)
      {
        Serial.print("[BLE] Clé invalide (longueur ");
        Serial.print(keyHex.length());
        Serial.println("), ignorée");
      }
      else
      {
        serverPubKey = keyHex;
        NodeConfig cfg;
        cfg.valid = true;
        serverPubKey.toCharArray(cfg.serverPubKey, sizeof(cfg.serverPubKey));
        flash_config.write(cfg);
        Serial.println("[Flash] Clé publique sauvegardée (hex):");
        Serial.println(serverPubKey);
      }
    }
  }

  // State machine: SLEEP -> receive PKT_INIT -> send PKT_RESPONSE -> WAITING_ACK -> receive PKT_ACK -> DEEP_SLEEP -> after 1min -> SLEEP

  if (currentState == SLEEP)
  {
    // In SLEEP state, listening for hub broadcast (PKT_INIT)
    if (loRaCom->receive(receivedPacket))
    {
      if (receivedPacket.header.type == PKT_INIT && isBroadcastPacket(receivedPacket))
      {
        Serial.println("[STATE MACHINE] PKT_INIT broadcast received from hub - waking up");

        // Build and send response packet
        Packet responsePacket = buildResponsePacket(receivedPacket);
        responsePacket.debugPrint();
        loRaCom->send(responsePacket);

        // Transition to WAITING_ACK state
        currentState = WAITING_ACK;
        ackWaitStartTime = millis();
        Serial.println("[STATE MACHINE] Transitioning to WAITING_ACK state");
      }
      else
      {
        Serial.print("[STATE MACHINE] Ignoring packet type 0x");
        Serial.print(receivedPacket.header.type, HEX);
        Serial.println(" in SLEEP state");
      }
    }
  }
  else if (currentState == WAITING_ACK)
  {
    // In WAITING_ACK state, listening for hub ACK
    if (loRaCom->receive(receivedPacket))
    {
      if (receivedPacket.header.type == PKT_ACK)
      {
        Serial.println("[STATE MACHINE] PKT_ACK received from hub!");
        receivedPacket.debugPrint();

        // Check if this ACK is for us by verifying the UUID in the payload
        if (receivedPacket.header.payloadLen >= 4)
        {
          // Extract UUID from payload
          uint8_t ackUUID[4];
          memcpy(ackUUID, receivedPacket.payload, 4);

          Serial.print("[ACK VALIDATION] ACK UUID: ");
          Serial.println(uuidToString(ackUUID));
          Serial.print("[ACK VALIDATION] Our UUID: ");
          Serial.println(BOARD_UUID_STR);

          // Check if the ACK is for this node
          if (memcmp(ackUUID, NODE_UUID, 4) == 0)
          {
            Serial.println("[ACK VALIDATION] ACK is for us! Acknowledgment confirmed.");

            // Transition to DEEP_SLEEP state (ignore all broadcasts for 1 minute)
            currentState = DEEP_SLEEP;
            deepSleepStartTime = millis();
            Serial.println("[STATE MACHINE] Transitioning to DEEP_SLEEP state for 1 minute");
          }
          else
          {
            Serial.println("[ACK VALIDATION] ACK is not for us, ignoring.");
          }
        }
        else
        {
          Serial.println("[ACK VALIDATION] ERROR: ACK payload too short, ignoring.");
        }
      }
      else
      {
        Serial.print("[STATE MACHINE] Ignoring packet type 0x");
        Serial.print(receivedPacket.header.type, HEX);
        Serial.println(" while waiting for ACK");
      }
    }

    // Check for ACK timeout
    if (millis() - ackWaitStartTime > ACK_TIMEOUT)
    {
      Serial.println("[STATE MACHINE] ACK timeout! Returning to SLEEP state");
      currentState = SLEEP;
    }
  }
  else if (currentState == DEEP_SLEEP)
  {
    // In DEEP_SLEEP state, ignore all broadcasts for 1 minute
    uint32_t deepSleepElapsed = millis() - deepSleepStartTime;

    if (deepSleepElapsed > DEEP_SLEEP_DURATION)
    {
      // 1 minute elapsed, return to active SLEEP state
      Serial.println("[STATE MACHINE] Deep sleep duration elapsed (1 minute)");
      currentState = SLEEP;
      Serial.println("[STATE MACHINE] Transitioning back to SLEEP state - ready to receive broadcasts");
    }
    else
    {
      // Still in deep sleep, ignore any incoming packets
      if (loRaCom->receive(receivedPacket))
      {
        uint32_t remainingTime = DEEP_SLEEP_DURATION - deepSleepElapsed;
        Serial.print("[STATE MACHINE] In DEEP_SLEEP, ignoring all packets. Remaining sleep: ");
        Serial.print(remainingTime / 1000);
        Serial.println(" seconds");
      }
    }
  }
}