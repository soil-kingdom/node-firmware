#include <Arduino.h>
#include <SPI.h>
#include <ModbusMaster.h>
#include <ArduinoECCX08.h>
#include <FlashStorage.h>
#include "SensorReader/ModbusReader.h"
#include "LoRaCom/LoRaCom.h"
#include "BLEPairing/BLEPairing.h"
#include <Packet/Packet.h>

struct NodeConfig {
  bool   valid;
  char   serverPubKey[BLE_PUBKEY_MAX_LEN + 1];
};

FlashStorage(flash_config, NodeConfig);

ModbusReader* modbusReader = nullptr;
LoRaCom*      loRaCom     = nullptr;
BLEPairing*   blePairing  = nullptr;

static String serverPubKey = "";

// State machine for sleep/wake cycle
enum NodeState {
  SLEEP,           // Waiting for hub broadcast (PKT_INIT)
  WAITING_ACK,     // Sent PKT_RESPONSE, waiting for PKT_ACK
  DEEP_SLEEP,      // ACK received, in deep sleep mode - ignoring all broadcasts for 1 minute
};

static NodeState currentState = SLEEP;
static uint32_t ackWaitStartTime = 0;
static uint32_t deepSleepStartTime = 0;
static const uint32_t ACK_TIMEOUT = 10000;      // 10 seconds timeout for PKT_ACK
static const uint32_t DEEP_SLEEP_DURATION = 60000;  // 1 minute deep sleep

// Node UUID - derived at runtime from provisioned board UUID
static uint8_t NODE_UUID[4] = {0x00, 0x00, 0x00, 0x00};

static String uuidToString(const uint8_t* uuid) {
  char buffer[9];
  snprintf(buffer, sizeof(buffer), "%02X%02X%02X%02X", uuid[0], uuid[1], uuid[2], uuid[3]);
  return String(buffer);
}

// Returns the provisioned UUID from ECCX08 slot 8 (written by init.cpp).
// Halts if ECCX08 is unavailable or UUID not provisioned — run init.cpp first.
static String readBoardUUID() {
  const uint8_t DATA_SLOT = 8;
  uint8_t buf[32] = {0};

  if (!ECCX08.begin()) {
    Serial.println("[UUID] ERROR: ECCX08 not found. Check hardware.");
    while (true) { delay(1000); }
  }
  if (!ECCX08.locked()) {
    Serial.println("[UUID] ERROR: ECCX08 not locked. Run the init sketch first.");
    while (true) { delay(1000); }
  }

  ECCX08.readSlot(DATA_SLOT, buf, sizeof(buf));
  String raw;
  for (int i = 0; i < 32; i++) {
    if (buf[i] >= 32 && buf[i] <= 126) raw += (char)buf[i];
  }
  raw.trim();

  if (raw.length() != 32) {
    Serial.println("[UUID] ERROR: UUID not provisioned in ECCX08 slot 8. Run the init sketch first.");
    while (true) { delay(1000); }
  }

  return raw.substring(0, 8) + "-" +
         raw.substring(8, 12) + "-" +
         raw.substring(12, 16) + "-" +
         raw.substring(16, 20) + "-" +
         raw.substring(20, 32);
}

// Extract first 4 bytes from a UUID string into a byte array.
// Mirrors the hub's getHubId() pattern: strips dashes, parses leading hex chars.
static void uuidToNodeId(const String& uuid, uint8_t nodeId[4]) {
  memset(nodeId, 0, 4);
  String hex = uuid;
  hex.replace("-", "");
  for (uint8_t i = 0; i < 4 && (i * 2 + 1) < (uint8_t)hex.length(); i++) {
    auto h = [](char c) -> uint8_t {
      if (c >= '0' && c <= '9') return c - '0';
      if (c >= 'a' && c <= 'f') return c - 'a' + 10;
      if (c >= 'A' && c <= 'F') return c - 'A' + 10;
      return 0;
    };
    nodeId[i] = (h(hex.charAt(i * 2)) << 4) | h(hex.charAt(i * 2 + 1));
  }
}

static bool isBroadcastPacket(const Packet& packet) {
  for (int i = 0; i < 4; i++) {
    if (packet.header.dst[i] != 0xFF) {
      return false;
    }
  }
  return true;
}

static Packet buildResponsePacket(const Packet& initPacket) {
  modbusReader->read();
  String sensors = modbusReader->toPayload();
  String payload = "{";
  payload += "\"uuid\":\"" + uuidToString(NODE_UUID) + "\",";
  payload += "\"sensors\":" + sensors;
  payload += "}";

  uint8_t responseBuffer[PACKET_MAX_PAYLOAD];
  uint8_t payloadLen = payload.length();
  if (payloadLen > PACKET_MAX_PAYLOAD) {
    payloadLen = PACKET_MAX_PAYLOAD;
  }
  memcpy(responseBuffer, payload.c_str(), payloadLen);

  return Packet(PKT_RESPONSE, NODE_UUID, initPacket.header.src, initPacket.header.seq, responseBuffer, payloadLen);
}

void setup() {
  Serial.begin(115200); 
  
  unsigned long start = millis();
  while (!Serial && millis() - start < 3000);

  Serial.println("\n--- Starting LoRa + RS485 Multi-Sensors System ---");

  String boardUUID = readBoardUUID();
  uuidToNodeId(boardUUID, NODE_UUID);

  Serial1.begin(9600);
  modbusReader = new ModbusReader();
  loRaCom      = new LoRaCom();

  Serial.print("Node UUID: ");
  Serial.println(uuidToString(NODE_UUID));

  blePairing = new BLEPairing(boardUUID);
  if (!blePairing->begin()) {
    Serial.println("WARNING: BLE pairing unavailable");
  }

  NodeConfig cfg = flash_config.read();
  if (cfg.valid) {
    serverPubKey = String(cfg.serverPubKey);
    Serial.print("[Flash] Server public key loaded: ");
    Serial.println(serverPubKey);
  } else {
    Serial.println("[Flash] No server public key stored yet.");
  }

  Serial.println("Waiting for hub broadcast (PKT_INIT)...");
}

void loop() {
  Packet receivedPacket;

  if (blePairing) {
    blePairing->poll();

    if (blePairing->isPubKeyReceived()) {
      serverPubKey = blePairing->getPubKey();

      NodeConfig cfg;
      cfg.valid = true;
      serverPubKey.toCharArray(cfg.serverPubKey, sizeof(cfg.serverPubKey));
      flash_config.write(cfg);

      Serial.print("[Flash] Server public key saved: ");
      Serial.println(serverPubKey);

      blePairing->clearPubKey();
    }
  }

  // State machine: SLEEP -> receive PKT_INIT -> send PKT_RESPONSE -> WAITING_ACK -> receive PKT_ACK -> DEEP_SLEEP -> after 1min -> SLEEP
  
  if (currentState == SLEEP) {
    // In SLEEP state, listening for hub broadcast (PKT_INIT)
    if (loRaCom->receive(receivedPacket)) {
      if (receivedPacket.header.type == PKT_INIT && isBroadcastPacket(receivedPacket)) {
        Serial.println("[STATE MACHINE] PKT_INIT broadcast received from hub - waking up");
        
        // Build and send response packet
        Packet responsePacket = buildResponsePacket(receivedPacket);
        responsePacket.debugPrint();
        loRaCom->send(responsePacket);
        
        // Transition to WAITING_ACK state
        currentState = WAITING_ACK;
        ackWaitStartTime = millis();
        Serial.println("[STATE MACHINE] Transitioning to WAITING_ACK state");
      } else {
        Serial.print("[STATE MACHINE] Ignoring packet type 0x");
        Serial.print(receivedPacket.header.type, HEX);
        Serial.println(" in SLEEP state");
      }
    }
  }
  else if (currentState == WAITING_ACK) {
    // In WAITING_ACK state, listening for hub ACK
    if (loRaCom->receive(receivedPacket)) {
      if (receivedPacket.header.type == PKT_ACK) {
        Serial.println("[STATE MACHINE] PKT_ACK received from hub!");
        receivedPacket.debugPrint();
        
        // Check if this ACK is for us by verifying the UUID in the payload
        if (receivedPacket.header.payloadLen >= 4) {
          // Extract UUID from payload
          uint8_t ackUUID[4];
          memcpy(ackUUID, receivedPacket.payload, 4);
          
          Serial.print("[ACK VALIDATION] ACK UUID: ");
          Serial.println(uuidToString(ackUUID));
          Serial.print("[ACK VALIDATION] Our UUID: ");
          Serial.println(uuidToString(NODE_UUID));
          
          // Check if the ACK is for this node
          if (memcmp(ackUUID, NODE_UUID, 4) == 0) {
            Serial.println("[ACK VALIDATION] ACK is for us! Acknowledgment confirmed.");
            
            // Transition to DEEP_SLEEP state (ignore all broadcasts for 1 minute)
            currentState = DEEP_SLEEP;
            deepSleepStartTime = millis();
            Serial.println("[STATE MACHINE] Transitioning to DEEP_SLEEP state for 1 minute");
          } else {
            Serial.println("[ACK VALIDATION] ACK is not for us, ignoring.");
          }
        } else {
          Serial.println("[ACK VALIDATION] ERROR: ACK payload too short, ignoring.");
        }
      } else {
        Serial.print("[STATE MACHINE] Ignoring packet type 0x");
        Serial.print(receivedPacket.header.type, HEX);
        Serial.println(" while waiting for ACK");
      }
    }
    
    // Check for ACK timeout
    if (millis() - ackWaitStartTime > ACK_TIMEOUT) {
      Serial.println("[STATE MACHINE] ACK timeout! Returning to SLEEP state");
      currentState = SLEEP;
    }
  }
  else if (currentState == DEEP_SLEEP) {
    // In DEEP_SLEEP state, ignore all broadcasts for 1 minute
    uint32_t deepSleepElapsed = millis() - deepSleepStartTime;
    
    if (deepSleepElapsed > DEEP_SLEEP_DURATION) {
      // 1 minute elapsed, return to active SLEEP state
      Serial.println("[STATE MACHINE] Deep sleep duration elapsed (1 minute)");
      currentState = SLEEP;
      Serial.println("[STATE MACHINE] Transitioning back to SLEEP state - ready to receive broadcasts");
    } else {
      // Still in deep sleep, ignore any incoming packets
      if (loRaCom->receive(receivedPacket)) {
        uint32_t remainingTime = DEEP_SLEEP_DURATION - deepSleepElapsed;
        Serial.print("[STATE MACHINE] In DEEP_SLEEP, ignoring all packets. Remaining sleep: ");
        Serial.print(remainingTime / 1000);
        Serial.println(" seconds");
      }
    }
  }
}