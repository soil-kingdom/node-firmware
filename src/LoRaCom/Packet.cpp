#include "LoRaCom/Packet.h"
#include <string.h>

Packet::Packet() {
    memset(&header, 0, sizeof(header));
    memset(payload, 0, sizeof(payload));
}

Packet::Packet(PacketType type,
               const uint8_t* src, const uint8_t* dst,
               uint8_t seq,
               const uint8_t* data, uint8_t dataLen)
{
    memset(this, 0, sizeof(*this));
    header.type       = type;
    header.seq        = seq;
    header.payloadLen = (dataLen > PACKET_MAX_PAYLOAD) ? PACKET_MAX_PAYLOAD : dataLen;
    memcpy(header.src, src, 4);
    memcpy(header.dst, dst, 4);
    if (data && header.payloadLen > 0)
        memcpy(payload, data, header.payloadLen);
    
    Serial.print("[Packet constructor] Created packet - type=0x");
    Serial.print(type, HEX);
    Serial.print(" seq=");
    Serial.print(seq);
    Serial.print(" dataLen=");
    Serial.print(dataLen);
    Serial.print(" payloadLen=");
    Serial.print(header.payloadLen);
    Serial.print(" src=");
    for (int i = 0; i < 4; i++) {
        if (src[i] < 0x10) Serial.print("0");
        Serial.print(src[i], HEX);
        if (i < 3) Serial.print(":");
    }
    Serial.print(" dst=");
    for (int i = 0; i < 4; i++) {
        if (dst[i] < 0x10) Serial.print("0");
        Serial.print(dst[i], HEX);
        if (i < 3) Serial.print(":");
    }
    Serial.println();
}

uint8_t Packet::toBytes(uint8_t* buf, uint8_t bufLen) const {
    uint8_t total = PACKET_HEADER_SIZE + header.payloadLen;
    
    Serial.print("[Packet::toBytes] Serializing packet - type=0x");
    Serial.print(header.type, HEX);
    Serial.print(" seq=");
    Serial.print(header.seq);
    Serial.print(" payloadLen=");
    Serial.print(header.payloadLen);
    Serial.print(" total_size=");
    Serial.println(total);
    
    if (bufLen < total) {
        Serial.print("[Packet::toBytes] ERROR: Buffer too small! ");
        Serial.print("bufLen(");
        Serial.print(bufLen);
        Serial.print(") < total(");
        Serial.print(total);
        Serial.println(")");
        return 0;
    }
    
    memcpy(buf, &header, PACKET_HEADER_SIZE);
    if (header.payloadLen > 0) {
        memcpy(buf + PACKET_HEADER_SIZE, payload, header.payloadLen);
    }
    
    Serial.print("[Packet::toBytes] SUCCESS: Serialized to ");
    Serial.print(total);
    Serial.println(" bytes");
    
    return total;
}

bool Packet::fromBytes(const uint8_t* buf, uint8_t len, Packet& out) {
    Serial.print("[Packet::fromBytes] Attempting to parse buffer, len=");
    Serial.print(len);
    Serial.print(" PACKET_HEADER_SIZE=");
    Serial.println(PACKET_HEADER_SIZE);
    
    // Check 1: Buffer must be at least header size
    if (len < PACKET_HEADER_SIZE) {
        Serial.print("[Packet::fromBytes] ERROR: Buffer too short! ");
        Serial.print("len(");
        Serial.print(len);
        Serial.print(") < PACKET_HEADER_SIZE(");
        Serial.print(PACKET_HEADER_SIZE);
        Serial.println(")");
        return false;
    }
    
    // Extract and validate header
    memcpy(&out.header, buf, PACKET_HEADER_SIZE);
    
    Serial.print("[Packet::fromBytes] Header extracted - type=0x");
    Serial.print(out.header.type, HEX);
    Serial.print(" seq=");
    Serial.print(out.header.seq);
    Serial.print(" payloadLen=");
    Serial.println(out.header.payloadLen);
    
    // Check 2: Payload length sanity check
    if (out.header.payloadLen > PACKET_MAX_PAYLOAD) {
        Serial.print("[Packet::fromBytes] ERROR: Invalid payloadLen! ");
        Serial.print("payloadLen(");
        Serial.print(out.header.payloadLen);
        Serial.print(") > PACKET_MAX_PAYLOAD(");
        Serial.print(PACKET_MAX_PAYLOAD);
        Serial.println(")");
        return false;
    }
    
    // Check 3: Total packet size must fit in buffer
    uint8_t expected_total = PACKET_HEADER_SIZE + out.header.payloadLen;
    if (len < expected_total) {
        Serial.print("[Packet::fromBytes] ERROR: Buffer incomplete! ");
        Serial.print("len(");
        Serial.print(len);
        Serial.print(") < expected_total(");
        Serial.print(expected_total);
        Serial.print(") = HEADER_SIZE(");
        Serial.print(PACKET_HEADER_SIZE);
        Serial.print(") + payloadLen(");
        Serial.print(out.header.payloadLen);
        Serial.println(")");
        
        // Debug: Print received buffer hex
        Serial.print("[Packet::fromBytes] Received bytes: ");
        for (uint8_t i = 0; i < len && i < 32; i++) {
            if (buf[i] < 0x10) Serial.print("0");
            Serial.print(buf[i], HEX);
            Serial.print(" ");
        }
        if (len > 32) Serial.print("...");
        Serial.println();
        
        return false;
    }
    
    // All checks passed, copy payload
    if (out.header.payloadLen > 0) {
        memcpy(out.payload, buf + PACKET_HEADER_SIZE, out.header.payloadLen);
    }
    
    Serial.println("[Packet::fromBytes] SUCCESS: Packet parsed successfully!");
    return true;
}

bool Packet::isFor(const uint8_t* myId) const {
    return memcmp(header.dst, myId, 4) == 0;
}

void Packet::debugPrint() const {
    Serial.print("[Packet] type=0x");
    Serial.print(header.type, HEX);
    Serial.print(" seq=");
    Serial.print(header.seq);
    Serial.print(" payloadLen=");
    Serial.print(header.payloadLen);
    Serial.print(" src=");
    for (int i = 0; i < 4; i++) {
        if (header.src[i] < 0x10) Serial.print("0");
        Serial.print(header.src[i], HEX);
        if (i < 3) Serial.print(":");
    }
    Serial.print(" dst=");
    for (int i = 0; i < 4; i++) {
        if (header.dst[i] < 0x10) Serial.print("0");
        Serial.print(header.dst[i], HEX);
        if (i < 3) Serial.print(":");
    }
    Serial.println();
}