#ifndef PACKET_H
#define PACKET_H

#include <Arduino.h>

#define PACKET_MAX_PAYLOAD 240

enum PacketType : uint8_t {
    PKT_INIT       = 0x01,  // Node -> Hub: initiate pairing
    PKT_CHALLENGE  = 0x02,  // Hub  -> Node: ephemeral public key
    PKT_RESPONSE   = 0x03,  // Node -> Hub: ephemeral public key
    PKT_SESSION_OK = 0x04,  // Hub  -> Node: session confirmed (AES-CMAC)
    PKT_DATA       = 0x05,  // Node -> Hub: encrypted sensor data
    PKT_ACK        = 0x06,  // Hub  -> Node: data acknowledged
    PKT_UNKNOWN    = 0xFF,
};

#pragma pack(push, 1)
struct PacketHeader {
    uint8_t    dst[4];
    uint8_t    src[4];
    PacketType type;
    uint8_t    seq;
    uint8_t    payloadLen;
};
#pragma pack(pop)

#define PACKET_HEADER_SIZE sizeof(PacketHeader)
#define PACKET_MAX_TOTAL   (PACKET_HEADER_SIZE + PACKET_MAX_PAYLOAD)

class Packet {
public:
    PacketHeader header;
    uint8_t      payload[PACKET_MAX_PAYLOAD];

    Packet();
    Packet(PacketType type,
           const uint8_t* src, const uint8_t* dst,
           uint8_t seq,
           const uint8_t* payload = nullptr, uint8_t payloadLen = 0);

    uint8_t    toBytes(uint8_t* buf, uint8_t bufLen) const;
    static bool fromBytes(const uint8_t* buf, uint8_t len, Packet& out);

    bool isFor(const uint8_t* myId) const;
    void debugPrint() const;
};

#endif // PACKET_H