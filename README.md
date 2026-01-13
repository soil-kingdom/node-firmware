# Sensor Software - LoRa Plant Monitor

## Description du projet

Ce projet permet de collecter des données environnementales à l'aide d'un capteur d'humidité MonkMakes Plant Monitor et de les transmettre via le protocole LoRa. Les données sont envoyées au format JSON pour faciliter leur traitement côté récepteur.

## Matériel requis

- **Arduino MKR WAN 1310** - Carte avec module LoRa intégré
- **Capteur MonkMakes Plant Monitor** - Capteur d'humidité du sol, température et humidité ambiante
- Câble USB pour la programmation et l'alimentation
- Antenne LoRa (868 MHz pour l'Europe, 915 MHz pour l'Amérique du Nord)

## Connexions

### Capteur MonkMakes Plant Monitor
- **VCC** → 5V (MKR WAN 1310)
- **GND** → GND
- **TX** → RX (Serial1 - Pin 13 sur MKR WAN 1310)
- **RX** → TX (Serial1 - Pin 14 sur MKR WAN 1310)

### Antenne LoRa
- Connecter l'antenne sur le connecteur u.FL de la carte MKR WAN 1310

## Installation

### 1. Prérequis logiciels

- [PlatformIO](https://platformio.org/) installé dans VS Code
- Ou [Arduino IDE](https://www.arduino.cc/en/software) avec les bibliothèques suivantes :
  - Arduino SAMD Boards (pour MKR WAN 1310)
  - LoRa by Sandeep Mistry

### 2. Configuration PlatformIO

Le fichier `platformio.ini` doit contenir :

```ini
[env:mkrwan1310]
platform = atmelsam
board = mkrwan1310
framework = arduino
lib_deps = 
    sandeepmistry/LoRa@^0.8.0
monitor_speed = 115200
```

### 3. Compilation et téléversement

```bash
# Avec PlatformIO
pio run --target upload

# Pour voir les logs série
pio device monitor
```

## Configuration LoRa

Le code est configuré pour la bande européenne **868 MHz**. Si vous êtes en Amérique du Nord, modifiez la fréquence dans `main.cpp` :

```cpp
const long frequency = 915E6; // Pour l'Amérique du Nord
```

### Paramètres LoRa configurés

- **Fréquence** : 868 MHz (Europe) / 915 MHz (Amérique)
- **Spreading Factor (SF)** : 7
- **Bandwidth (BW)** : 125 kHz
- **Coding Rate (CR)** : 4/5
- **Sync Word** : 0x12
- **CRC** : Activé
- **Preamble Length** : 8

## Format des données

Les données sont envoyées au format JSON via LoRa toutes les **5 secondes** :

```json
{
  "moisture": "55",
  "temperature": "22.5",
  "humidity": "60"
}
```

### Mesures collectées

- **moisture** : Humidité du sol (0-100, valeur arbitraire)
- **temperature** : Température ambiante (°C)
- **humidity** : Humidité relative de l'air (%)

## Protocole de communication

### En-tête LoRa

Chaque paquet commence par un en-tête de 4 octets :
```
0xFF 0xFF 0x00 0x00
```

Suivi par le payload JSON.

### Commandes capteur MonkMakes

Le capteur répond aux commandes série suivantes :
- `'w'` : Demande la valeur d'humidité du sol
- `'t'` : Demande la température
- `'h'` : Demande l'humidité ambiante
- `'L'` / `'l'` : Allumer/éteindre la LED du capteur

## Utilisation

1. **Connecter le matériel** selon le schéma de connexion
2. **Téléverser le code** sur la carte MKR WAN 1310
3. **Ouvrir le moniteur série** (115200 bauds) pour voir les logs
4. **Observer les données** envoyées toutes les 5 secondes

### Exemple de sortie série

```
--- Démarrage LoRa Sender ---
LoRa démarré avec succès !
Configuration LoRa terminée :
  - SF: 7
  - BW: 125 kHz
  - CR: 4/5
  - Sync: 0x12
Lecture des capteurs...
Envoi LoRa : {"moisture":"55","temperature":"22.5","humidity":"60"}
Envoi réussi !
```

## Dépannage

### Le module LoRa ne démarre pas
- Vérifier que l'antenne est bien connectée
- Vérifier l'alimentation (USB doit fournir suffisamment de courant)
- Essayer de réinitialiser la carte

### Le capteur ne répond pas
- Vérifier les connexions TX/RX (elles doivent être croisées)
- Vérifier l'alimentation du capteur (5V)
- Vérifier que le capteur est bien configuré à 9600 bauds

### Messages "ERR" dans les données
- Le capteur ne répond pas dans le délai d'1 seconde
- Vérifier les connexions série
- Augmenter le timeout dans la fonction `getSensorValue()` si nécessaire

## Améliorations possibles

- Ajouter un mode veille (deep sleep) pour économiser la batterie
- Implémenter un protocole de confirmation de réception
- Ajouter plus de capteurs (luminosité, pression, etc.)
- Crypter les données transmises
- Ajuster la fréquence d'envoi selon les besoins

## Licence

Ce projet est fourni tel quel pour un usage éducatif et personnel.

## Auteur

Développé pour la surveillance environnementale avec Arduino MKR WAN 1310 et capteur MonkMakes Plant Monitor.
