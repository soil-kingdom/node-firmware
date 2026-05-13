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

void LoRaCom::send(const Packet& packet) {
    LoRa.beginPacket();
    LoRa.write(0xff);
    LoRa.write(0xff);
    LoRa.write(0x00);
    LoRa.write(0x00);

    uint8_t buf[PACKET_MAX_TOTAL];
    uint8_t len = packet.toBytes(buf, sizeof(buf));
    if (len == 0) {
        Serial.println("LoRa packet transmission failed: serialization error");
        LoRa.endPacket();
        return;
    }

    LoRa.write(buf, len);
    int status = LoRa.endPacket();
    if (status) {
        Serial.println("Packet transmission successful !");
    } else {
        Serial.println("LoRa packet transmission failed");
    }
}

bool LoRaCom::receive(Packet& packet) {
    int packetSize = LoRa.parsePacket();
    if (!packetSize) {
        return false;
    }

    Serial.print("Received packet with RSSI ");
    Serial.println(LoRa.packetRssi());

    uint8_t buf[PACKET_MAX_TOTAL];
    int len = LoRa.readBytes(buf, packetSize);
    if (len <= 0) {
        Serial.println("Failed to read packet bytes");
        return false;
    }

    Serial.print("Raw packet size: ");
    Serial.println(len);
    Serial.print("Raw packet bytes: ");
    for (int i = 0; i < len; i++) {
        if (buf[i] < 0x10) Serial.print("0");
        Serial.print(buf[i], HEX);
        Serial.print(" ");
    }
    Serial.println();

    if (len < 4) {
        Serial.println("Failed to parse packet: missing 4-byte transport header");
        return false;
    }

    Serial.print("Transport marker: ");
    for (int i = 0; i < 4; i++) {
        if (buf[i] < 0x10) Serial.print("0");
        Serial.print(buf[i], HEX);
        if (i < 3) Serial.print(" ");
    }
    Serial.println();

    if (!Packet::fromBytes(buf + 4, len - 4, packet)) {
        Serial.println("Failed to parse packet");
        return false;
    }

    Serial.println("Packet parsed successfully !");
    packet.debugPrint();
    return true;
}