#include <Arduino.h>
#include <SPI.h>
#include <LoRa.h>
#include <ModbusMaster.h>

// --- CONFIGURATION LoRa ---
const long frequency = 868E6; // Europe
// const long frequency = 915E6; // America

// --- CONFIGURATION RS485 / SENSORS ---
const int MAX485_DE_RE = 3; 

ModbusMaster sensorNPK;
ModbusMaster sensorSOL;

void preTransmission() {
  digitalWrite(MAX485_DE_RE, HIGH);
}

void postTransmission() {
  digitalWrite(MAX485_DE_RE, LOW);
}

void setup() {
  Serial.begin(115200); 
  
  unsigned long start = millis();
  while (!Serial && millis() - start < 3000);

  Serial.println("\n--- Starting LoRa + RS485 Multi-Sensors System ---");

  pinMode(MAX485_DE_RE, OUTPUT);
  digitalWrite(MAX485_DE_RE, LOW);

  Serial1.begin(9600); 

  if (!LoRa.begin(frequency)) {
    Serial.println("❌ Critical error: LoRa HS !");
    while (1); 
  }
  
  LoRa.setSpreadingFactor(7);
  LoRa.setSignalBandwidth(125E3);
  LoRa.setCodingRate4(5);
  LoRa.setSyncWord(0x12);
  LoRa.enableCrc();
  LoRa.setPreambleLength(8);
  
  Serial.println("✅ LoRa started (SF7, BW125)");

  // Modbus initialization
  // Sensor 1 : NPK (ID 1)
  sensorNPK.begin(1, Serial1);
  sensorNPK.preTransmission(preTransmission);
  sensorNPK.postTransmission(postTransmission);

  // Sensor 2 : Sol (ID 2)
  sensorSOL.begin(2, Serial1);
  sensorSOL.preTransmission(preTransmission);
  sensorSOL.postTransmission(postTransmission);
}

void loop() {
  Serial.println("\n--- Starting reading cycle ---");

  String val_n = "null";
  String val_p = "null";
  String val_k = "null";
  String val_temp = "null";
  String val_hum = "null";
  String val_ph = "null";

  uint8_t result;

  // -----------------------------------------------------------
  // STEP 1 : Reading NPK Sensor (ID 1)
  // -----------------------------------------------------------
  result = sensorNPK.readHoldingRegisters(0x001E, 3);
  
  if (result == sensorNPK.ku8MBSuccess) {
    val_n = String(sensorNPK.getResponseBuffer(0));
    val_p = String(sensorNPK.getResponseBuffer(1));
    val_k = String(sensorNPK.getResponseBuffer(2));
    Serial.println("✅ NPK reading successful");
  } else {
    Serial.print("⚠️ NPK error (Code "); Serial.print(result, HEX); Serial.println(")");
  }
  
  delay(200); 

  // -----------------------------------------------------------
  // STEP 2 : Reading Sol Sensor Temp/Hum/PH (ID 2)
  // -----------------------------------------------------------
  result = sensorSOL.readHoldingRegisters(0x0000, 3);

  if (result == sensorSOL.ku8MBSuccess) {
    val_temp = String(sensorSOL.getResponseBuffer(0) / 10.0, 1);
    val_hum  = String(sensorSOL.getResponseBuffer(1) / 10.0, 1);
    val_ph   = String(sensorSOL.getResponseBuffer(2) / 10.0, 1);
    Serial.println("✅ Sol Temp/Hum/PH reading successful");
  } else {
    Serial.print("⚠️ Sol error (Code "); Serial.print(result, HEX); Serial.println(")");
  }

  // -----------------------------------------------------------
  // STEP 3 : Building JSON payload
  // -----------------------------------------------------------
  // Compact format to save battery and LoRa antenna time
  // Example: {"n":50,"p":10,"k":20,"t":22.5,"h":60.0,"ph":7.0}
  // If an error occurs, the value will be "null" (ex: "n":null)
  
  String payload = "{";
  payload += "\"n\":" + val_n + ",";
  payload += "\"p\":" + val_p + ",";
  payload += "\"k\":" + val_k + ",";
  payload += "\"t\":" + val_temp + ",";
  payload += "\"h\":" + val_hum + ",";
  payload += "\"ph\":" + val_ph;
  payload += "}";

  Serial.print("Envoi LoRa : ");
  Serial.println(payload);

  // -----------------------------------------------------------
  // STEP 4 : LoRa transmission
  // -----------------------------------------------------------
  LoRa.beginPacket();
  LoRa.write(0xff);
  LoRa.write(0xff);
  LoRa.write(0x00);
  LoRa.write(0x00);
  
  LoRa.print(payload);
  int status = LoRa.endPacket();

  if (status) {
    Serial.println("🚀 Transmission successful !");
  } else {
    Serial.println("❌ LoRa transmission failed");
  }

  // 10 seconds pause before the next measurement
  // (For LoRaWAN or battery, we would ideally put it in deep sleep here)
  delay(10000);
}