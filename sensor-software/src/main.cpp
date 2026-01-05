#include <Arduino.h>

// Le capteur est branché sur Serial1 (Pins 13/14 du MKR 1310)

void setup() {
  // Serial USB pour l'affichage sur le PC
  Serial.begin(115200);

  // Serial1 pour communiquer avec le Plant Monitor
  // La doc précise 9600 baud
  Serial1.begin(9600);

  // Attente que le port USB soit prêt (optionnel)
  while (!Serial && millis() < 3000);

  Serial.println("--- Test MonkMakes Plant Monitor ---");
  
  // Allumer la LED intégrée du capteur pour dire bonjour (commande 'L')
  Serial1.print('L'); 
  delay(1000);
  Serial1.print('l'); // Eteindre la LED
}

// Fonction utilitaire pour envoyer une commande et lire la réponse
void askSensor(char command, String label, String unit) {
  // Vider le buffer de réception avant d'envoyer (au cas où)
  while(Serial1.available()) { Serial1.read(); }

  // Envoyer la commande (juste une lettre, pas de println)
  Serial1.print(command);

  // Attendre la réponse (Timeout simple)
  unsigned long start = millis();
  while (!Serial1.available()) {
    if (millis() - start > 1000) {
      Serial.print("Erreur : Timeout pour ");
      Serial.println(label);
      return;
    }
  }

  // Lire la réponse jusqu'au saut de ligne
  // Le capteur répond sous la forme "t=20.5\n"
  String response = Serial1.readStringUntil('\n');
  
  // Nettoyer la réponse (enlever les espaces ou retours chariots restants)
  response.trim();

  // Affichage brut pour debug
  // Serial.print("Raw: "); Serial.println(response);

  // Parsing simple : on cherche le signe "="
  int separatorIndex = response.indexOf('=');
  if (separatorIndex != -1) {
    String valueStr = response.substring(separatorIndex + 1);
    Serial.print(label);
    Serial.print(": ");
    Serial.print(valueStr);
    Serial.print(" ");
    Serial.println(unit);
  } else {
    // Cas où la réponse n'est pas au format attendu
    Serial.print(label);
    Serial.print(": Réponse inconnue -> ");
    Serial.println(response);
  }
}

void loop() {
  Serial.println("-----------------------------");

  // Demander l'Humidité du sol (Water/Moisture) -> Commande 'w'
  askSensor('w', "Humidité Sol", "%");
  delay(200);

  // Demander la Température -> Commande 't'
  askSensor('t', "Température ", "°C");
  delay(200);

  // Demander l'Humidité de l'air -> Commande 'h'
  askSensor('h', "Humidité Air", "%");
  delay(200);

  // Attendre avant la prochaine mesure
  delay(2000);
}