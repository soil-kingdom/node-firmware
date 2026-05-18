#include <Arduino.h>
#include <SPI.h>
#include <ModbusMaster.h>
#include "SensorReader/ModbusReader.h"
#include "LoRaCom/LoRaCom.h"
#include <Packet/Packet.h>

ModbusReader *modbusReader = nullptr;
LoRaCom *loRaCom = nullptr;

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

// Read the real unique chip ID from SAMD21 (MKR WAN 1310)
// The SAMD21 stores a 128-bit unique ID in the auxiliary memory space
static void getChipUUID(uint8_t uuid[4])
{
  // Read 4 bytes from the SAMD21's unique ID area (using first 32 bits)
  // Memory area: 0x0080A040 + offsets
  uint32_t chipId0 = *(volatile uint32_t *)0x0080A040;

  // Convert to 4 bytes (big-endian)
  uuid[0] = (chipId0 >> 24) & 0xFF;
  uuid[1] = (chipId0 >> 16) & 0xFF;
  uuid[2] = (chipId0 >> 8) & 0xFF;
  uuid[3] = chipId0 & 0xFF;
}

// Node UUID - read at runtime from chip
static uint8_t NODE_UUID[4] = {0x00, 0x00, 0x00, 0x00};

static String uuidToString(const uint8_t *uuid)
{
  char buffer[9];
  snprintf(buffer, sizeof(buffer), "%02X%02X%02X%02X", uuid[0], uuid[1], uuid[2], uuid[3]);
  return String(buffer);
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

static Packet buildResponsePacket(const Packet &initPacket)
{
  modbusReader->read();
  String sensors = modbusReader->toPayload();
  String payload = "{";
  payload += "\"uuid\":\"" + uuidToString(NODE_UUID) + "\",";
  payload += "\"sensors\":" + sensors;
  payload += "}";

  uint8_t responseBuffer[PACKET_MAX_PAYLOAD];
  uint8_t payloadLen = payload.length();
  if (payloadLen > PACKET_MAX_PAYLOAD)
  {
    payloadLen = PACKET_MAX_PAYLOAD;
  }
  memcpy(responseBuffer, payload.c_str(), payloadLen);

  return Packet(PKT_RESPONSE, NODE_UUID, initPacket.header.src, initPacket.header.seq, responseBuffer, payloadLen);
}

void setup()
{
  Serial.begin(115200);

  unsigned long start = millis();
  while (!Serial && millis() - start < 3000)
    ;

  Serial.println("\n--- Starting LoRa + RS485 Multi-Sensors System ---");

  // Read the real UUID from the SAMD21 chip
  getChipUUID(NODE_UUID);

  modbusReader = new ModbusReader();
  loRaCom = new LoRaCom();

  Serial.print("Node UUID: ");
  Serial.println(uuidToString(NODE_UUID));
  Serial.println("Waiting for hub broadcast (PKT_INIT)...");
}

void loop()
{
  /*
  Packet receivedPacket;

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
  */
  Serial.println("\n[DEBUG] Reading sensors...");

  modbusReader->read();
  String payload = modbusReader->toPayload();

  Serial.print("[DEBUG] Sensor payload: ");
  Serial.println(payload);
  Serial.println("[DEBUG] End of sensor read cycle");

  delay(5000);
}