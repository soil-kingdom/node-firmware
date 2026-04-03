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
}

uint8_t Packet::toBytes(uint8_t* buf, uint8_t bufLen) const {
    uint8_t total = PACKET_HEADER_SIZE + header.payloadLen;
    if (bufLen < total) return 0;
    memcpy(buf, &header, PACKET_HEADER_SIZE);
    memcpy(buf + PACKET_HEADER_SIZE, payload, header.payloadLen);
    return total;
}

bool Packet::fromBytes(const uint8_t* buf, uint8_t len, Packet& out) {
    if (len < PACKET_HEADER_SIZE) return false;
    memcpy(&out.header, buf, PACKET_HEADER_SIZE);
    if (out.header.payloadLen > PACKET_MAX_PAYLOAD) return false;
    if (len < PACKET_HEADER_SIZE + out.header.payloadLen) return false;
    memcpy(out.payload, buf + PACKET_HEADER_SIZE, out.header.payloadLen);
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