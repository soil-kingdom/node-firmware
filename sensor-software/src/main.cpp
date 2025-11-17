#include <Arduino.h>
#include <ModbusMaster.h>

// Pin DE+RE de ton module MAX485 (à adapter selon ton câblage)
#define RS485_DE_RE 2

// Instance Modbus
ModbusMaster node;

void preTransmission() {
  digitalWrite(RS485_DE_RE, HIGH);  // activer l'émission
}

void postTransmission() {
  digitalWrite(RS485_DE_RE, LOW);   // retour en réception
}

void setup() {
  pinMode(RS485_DE_RE, OUTPUT);
  digitalWrite(RS485_DE_RE, LOW);   // démarrer en réception

  Serial.begin(115200);
  delay(1000);
  Serial.println("Demarrage communication RS485...");

  // Serial1 = pins 22 (RX=D13) et 23 (TX=D14)
  Serial1.begin(9600, SERIAL_8N1);

  // Adresse Modbus du capteur (à adapter : souvent 1)
  node.begin(1, Serial1);

  // callbacks DE/RE
  node.preTransmission(preTransmission);
  node.postTransmission(postTransmission);
}

void loop() {
  // Lire 2 registres à partir de l'adresse 0x0000 (exemple)
  uint8_t result = node.readHoldingRegisters(0x0000, 2);

  if (result == node.ku8MBSuccess) {
    uint16_t reg0 = node.getResponseBuffer(0);
    uint16_t reg1 = node.getResponseBuffer(1);

    Serial.print("Registre 0 : ");
    Serial.println(reg0);
    Serial.print("Registre 1 : ");
    Serial.println(reg1);
  } else {
    Serial.print("Erreur Modbus : ");
    Serial.println(result, HEX);
  }

  delay(1000);
}
