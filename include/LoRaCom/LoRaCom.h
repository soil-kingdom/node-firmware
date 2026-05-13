#include <Arduino.h>
#include <LoRa.h>
#include <Packet/Packet.h>

class LoRaCom {
private: 
    static const long frequency = 868E6; // Europe
    static const int SPREADING_FACTOR = 7;
    static const long SIGNAL_BANDWIDTH = 125E3;
    static const int CODING_RATE = 5;
    static const int SYNC_WORD = 0x12;
    static const int PREAMBLE_LENGTH = 8;
public:
    LoRaCom();
    void send(String payload);
    void send(const Packet& packet);
    bool receive(Packet& packet);
};