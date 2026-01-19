# Sensor Software - LoRa Multi-Sensor Monitor

## Description du projet

Ce projet permet de collecter des données agronomiques avancées à l'aide de **deux capteurs industriels RS485** (NPK et Température/Humidité/PH) et de les transmettre via le protocole LoRa.

Le système est conçu avec une architecture **"Fail-Safe"** :
* Les capteurs fonctionnent indépendamment sur le même bus Modbus.
* Si un capteur est défaillant, débranché ou en erreur, le système continue de fonctionner et transmet les données du capteur survivant.
* Les données manquantes sont signalées comme `null` dans le JSON transmis.

## Principe de fonctionnement (Multi-Capteurs)

Le système utilise le standard **RS485** qui permet de relier plusieurs capteurs sur les **mêmes fils de données** (montage en parallèle).

* **Bus Partagé :** Tous les capteurs sont branchés sur les mêmes bornes A et B.
* **Adressage Unique (ID) :** Pour les différencier, chaque capteur a une adresse mémoire unique :
    * **Capteur NPK** = Adresse **1**
    * **Capteur Sol** = Adresse **2** (qui était à l'origine à l'**adresse 1** qu'on a donc modifié)
* **Interrogation Séquentielle :** L'Arduino interroge l'adresse 1, attend la réponse, puis interroge l'adresse 2. Cela évite tout conflit de communication ("collision").

## Matériel requis

* **Arduino MKR WAN 1310** - Carte de contrôle + Radio LoRa
* **Module Adaptateur MAX485** (TTL vers RS485)
* **Capteur 1 :** Capteur NPK (Azote, Phosphore, Potassium) - *Adresse ID: 1*
* **Capteur 2 :** Capteur Sol 3-en-1 (Température, Humidité, PH) - *Adresse ID: 2*
* **Alimentation 12V DC** (Pour les capteurs)
* **3x Résistances 10kΩ** (Pour le pont diviseur de protection RX)
* Antenne LoRa (868 MHz Europe / 915 MHz Amérique)

## Connexions (Câblage Physique)

### 1. Alimentation & Masse Commune
* **Alim 12V (+)** → Fils **MARRONS** des deux capteurs.
* **Alim 12V (- / GND)** → Relier ensemble :
    * Fils **NOIRS** des deux capteurs
    * GND de l'Arduino MKR
    * GND du Module MAX485
    * Masse du pont diviseur (voir point 3)

### 2. Module MAX485 vers Arduino
* **VCC** → 5V (Arduino)
* **GND** → GND
* **DI** (Data In) → Pin **14 (TX)** (Arduino MKR)
* **DE & RE** (Reliés ensemble) → Pin **3** (Arduino MKR)

### 3. Protection RX (Pont Diviseur de Tension)
*Pour protéger la Pin 13 (RX) de l'Arduino qui ne supporte que 3.3V :*
1.  Sortie **RO** du module → Entrée **Résistance 1**.
2.  Sortie **Résistance 1** → Connectée à la Pin **13 (RX)** de l'Arduino **ET** à l'entrée de la **Résistance 2**.
3.  Sortie **Résistance 2** → Entrée **Résistance 3**.
4.  Sortie **Résistance 3** → **GND**.

### 4. Bus RS485 (Vers Capteurs)
* **Borne A** du module → Tous les fils **JAUNES** (ou A) des capteurs.
* **Borne B** du module → Tous les fils **BLEUS** (ou B) des capteurs.

## Installation

### 1. Prérequis logiciels
* **VS Code + PlatformIO** (Recommandé) ou Arduino IDE.
* Bibliothèque **LoRa** (Sandeep Mistry).
* Bibliothèque **ModbusMaster** (Doc Walker / 4-20ma).

### 2. Configuration PlatformIO (`platformio.ini`)

```ini
[env:mkrwan1310]
platform = atmelsam
board = mkrwan1310
framework = arduino
monitor_speed = 115200
lib_deps = 
    sandeepmistry/LoRa @ ^0.8.0
    4-20ma/ModbusMaster @ ^2.0.1
```

### 3. CompilationBash

```bash
pio run --target upload
pio device monitor
```

## Configuration LoRa

Le système utilise le mode "Fire and Forget" (envoi sans confirmation).- Fréquence : 868 MHz (Europe) / 915 MHz (Amérique)
- SF (Spreading Factor) : 7
- BW (Bandwidth) : 125 kHz
- CR : 4/5
- Sync Word : 0x12

## Format des données (JSON)

Les données sont envoyées toutes les **10 secondes**. Le format est optimisé pour être compact.

**Exemple de payload complet :**

```json
{"n":50,"p":15,"k":30,"t":22.5,"h":45.2,"ph":7.1}
``` 

**Exemple avec un capteur HS (ex: NPK débranché) :**

```json
{"n":null,"p":null,"k":null,"t":22.5,"h":45.2,"ph":7.1}
```

Légende des clés :
- `n` : Azote (mg/kg)
- `p` : Phosphore (mg/kg)
- `k` : Potassium (mg/kg)
- `t` : Température (°C)
- `h` : Humidité Sol (%)
- `ph` : Niveau PH

## Protocole Modbus RS485

Le code agit comme un **Maître Modbus**.

CapteurID ModbusRegistre DépartNombre de registresContenuNPK10x001E3N, P, KSOL20x00003Temp, Hum, PH

*Note : Les valeurs du capteur SOL sont divisées par 10 par le code (ex: lecture 256 = 25.6°C).*