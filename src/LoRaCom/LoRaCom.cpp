#include "LoRaCom/LoRaCom.h"

LoRaCom::LoRaCom() {
    if (!LoRa.begin(frequency)) {
        Serial.println("Critical error: LoRa HS !");
        while (1); 
    }
    
    LoRa.setSpreadingFactor(SPREADING_FACTOR);
    LoRa.setSignalBandwidth(SIGNAL_BANDWIDTH);
    LoRa.setCodingRate4(CODING_RATE);
    LoRa.setSyncWord(SYNC_WORD);
    LoRa.enableCrc();
    LoRa.setPreambleLength(PREAMBLE_LENGTH);
    
    Serial.println("LoRa started (SF7, BW125)");
}

void LoRaCom::send(String payload) {
    LoRa.beginPacket();
    LoRa.write(0xff);
    LoRa.write(0xff);
    LoRa.write(0x00);
    LoRa.write(0x00);
    
    LoRa.print(payload);
    int status = LoRa.endPacket();

    if (status) {
        Serial.println("Transmission successful !");
    } else {
        Serial.println("LoRa transmission failed");
    }     
}