#include "LoRaCom/LoRaCom.h"

#include <RH_RF95.h>

#ifdef ARDUINO_SAMD_VARIANT_COMPLIANCE
#define COMSerial Serial1
#define ShowSerial Serial
static RH_RF95<Uart> rf95(COMSerial);
#else
#define COMSerial Serial1
#define ShowSerial Serial
static RH_RF95<HardwareSerial> rf95(COMSerial);
#endif

const float LoRaCom::frequency = 868.0f;

LoRaCom::LoRaCom() {
    COMSerial.begin(9600);

    if (!rf95.init()) {
        ShowSerial.println("Critical error: RF95 init failed !");
        while (1) {
        }
    }

    if (!rf95.setFrequency(frequency)) {
        ShowSerial.println("Critical error: RF95 frequency setup failed !");
        while (1) {
        }
    }

    rf95.setModemConfig(RH_RF95<Uart>::Bw125Cr45Sf128);
    rf95.setTxPower(13, false);

    ShowSerial.println("RF95 started (868 MHz, BW125, SF7)");
}

void LoRaCom::send(String payload) {
    uint8_t* data = (uint8_t*)payload.c_str();
    uint8_t len = payload.length();

    if (rf95.send(data, len)) {
        rf95.waitPacketSent();
        Serial.println("Transmission successful !");
    } else {
        Serial.println("RF95 transmission failed");
    }     
}

void LoRaCom::send(const Packet& packet) {
    uint8_t buf[PACKET_MAX_TOTAL];
    uint8_t len = packet.toBytes(buf, sizeof(buf));
    if (len == 0) {
        Serial.println("RF95 packet transmission failed: serialization error");
        return;
    }

    if (rf95.send(buf, len)) {
        rf95.waitPacketSent();
        Serial.println("Packet transmission successful !");
    } else {
        Serial.println("RF95 packet transmission failed");
    }
}

bool LoRaCom::receive(Packet& packet) {
    if (!rf95.available()) {
        return false;
    }

    uint8_t buf[RH_RF95_MAX_MESSAGE_LEN];
    uint8_t len = sizeof(buf);

    if (!rf95.recv(buf, &len)) {
        Serial.println("Failed to read packet bytes");
        return false;
    }

    Serial.print("Received packet with RSSI ");
    Serial.println(rf95.lastRssi());

    if (len <= 0) {
        Serial.println("Failed to read empty packet");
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

    if (!Packet::fromBytes(buf, len, packet)) {
        Serial.println("Failed to parse packet");
        return false;
    }

    Serial.println("Packet parsed successfully !");
    packet.debugPrint();
    return true;
}