#include <Arduino.h>
#include <SPI.h>
#include <LoRa.h>
#include <ModbusMaster.h>
#include "SensorReader/ModbusReader.h"
#include "LoRaCom/LoRaCom.h"
#include "LoRaCom/Packet.h"

ModbusReader *modbusReader = nullptr;
LoRaCom *loRaCom = nullptr;

void setup()
{
  Serial.begin(115200);

  unsigned long start = millis();
  while (!Serial && millis() - start < 3000)
    ;

  Serial.println("\n--- Starting LoRa + RS485 Multi-Sensors System ---");

  Serial1.begin(9600);
  modbusReader = new ModbusReader();
  loRaCom = new LoRaCom();

  // TODO : check eeprom private key and hub public key
  Packet initPacket(PKT_INIT, (uint8_t *)"\x00\x00\x00\x01", (uint8_t *)"\xFF\xFF\xFF\xFF", 0);
  initPacket.debugPrint();
  loRaCom->send(initPacket);
}

void loop()
{
  /*
  Serial.println("\n--- Starting reading cycle ---");

  modbusReader->read();
  String payload = modbusReader->toPayload();

  Serial.print("Envoi LoRa : ");
  Serial.println(payload);

  loRaCom->send(payload);

  delay(10000);
  */
  Packet receivedPacket = loRaCom->receive();
  if (receivedPacket.header.type == PKT_CHALLENGE)
  {
    receivedPacket.debugPrint();
    Serial.println("Received PKT_CHALLENGE from hub, starting handshake...");
    String challengePayload((char*)receivedPacket.payload, receivedPacket.header.payloadLen);
    Serial.print("Challenge payload: ");
    Serial.println(challengePayload);
  }
}