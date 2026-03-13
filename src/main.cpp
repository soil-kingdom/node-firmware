#include <Arduino.h>
#include <SPI.h>
#include <LoRa.h>
#include <ModbusMaster.h>
#include "SensorReader/ModbusReader.h"
#include "LoRaCom/LoRaCom.h"

ModbusReader* modbusReader = nullptr;
LoRaCom* loRaCom = nullptr;

void setup() {
  Serial.begin(115200); 
  
  unsigned long start = millis();
  while (!Serial && millis() - start < 3000);

  Serial.println("\n--- Starting LoRa + RS485 Multi-Sensors System ---");

  Serial1.begin(9600);
  modbusReader = new ModbusReader();
  loRaCom = new LoRaCom();
}

void loop() {
  Serial.println("\n--- Starting reading cycle ---");

  modbusReader->read();
  String payload = modbusReader->toPayload();

  Serial.print("Envoi LoRa : ");
  Serial.println(payload);

  loRaCom->send(payload);

  delay(10000);
}