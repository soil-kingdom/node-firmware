#include <Arduino.h>
#include <SPI.h>
#include <LoRa.h>

// Fréquence : 868E6 pour l'Europe, 915E6 pour l'Amérique
const long frequency = 868E6; 

void setup() {
  Serial.begin(115200);   // USB
  Serial1.begin(9600);    // Capteur Plant Monitor

  // Attente USB (optionnel, utile pour le debug)
  // while (!Serial);

  Serial.println("--- Démarrage LoRa Sender ---");

  // Initialisation LoRa
  if (!LoRa.begin(frequency)) {
    Serial.println("Erreur : Impossible de démarrer le module LoRa !");
    while (1); // On bloque ici si le LoRa ne marche pas
  }
  Serial.println("LoRa démarré avec succès !");

  LoRa.setSpreadingFactor(7);
  LoRa.setSignalBandwidth(125E3);
  LoRa.setCodingRate4(5);
  LoRa.setSyncWord(0x12);
  LoRa.enableCrc();
  LoRa.setPreambleLength(8);

  Serial.println("Configuration LoRa terminée :");
  Serial.println("  - SF: 7");
  Serial.println("  - BW: 125 kHz");
  Serial.println("  - CR: 4/5");
  Serial.println("  - Sync: 0x12");
  
  // Petit clignotement capteur pour dire qu'on est prêt
  Serial1.print('L'); delay(500); Serial1.print('l');
}

// Fonction qui demande une valeur et la RETOURNE sous forme de texte
String getSensorValue(char command) {
  // Vider le buffer
  while(Serial1.available()) { Serial1.read(); }
  
  Serial1.print(command);
  
  unsigned long start = millis();
  while (!Serial1.available()) {
    if (millis() - start > 1000) return "ERR"; // Timeout
  }

  String response = Serial1.readStringUntil('\n');
  response.trim();
  
  // On extrait juste la valeur après le "="
  int separatorIndex = response.indexOf('=');
  if (separatorIndex != -1) {
    return response.substring(separatorIndex + 1);
  }
  return "ERR";
}

void loop() {
  Serial.println("Lecture des capteurs...");

  // 1. Récupération des données
  String moisture = getSensorValue('w');
  String temp = getSensorValue('t');
  String humidity = getSensorValue('h');

  // 2. Création du message à envoyer en JSON
  // Format JSON : {"moisture":"55","temperature":"22.5","humidity":"60"}
  String payload = "{\"moisture\":\"" + moisture + "\",\"temperature\":\"" + temp + "\",\"humidity\":\"" + humidity + "\"}";

  Serial.print("Envoi LoRa : ");
  Serial.println(payload);

  // 3. Emission LoRa
  LoRa.beginPacket();
  LoRa.write(0xff);
  LoRa.write(0xff);
  LoRa.write(0x00);
  LoRa.write(0x00);

  LoRa.print(payload);
  int rr = LoRa.endPacket();
  if (rr == 1) {
    Serial.println("Envoi réussi !");
  } else {
    Serial.println("Erreur d'envoi LoRa !");
  }

  // Attendre 5 secondes avant le prochain envoi
  delay(5000);
}