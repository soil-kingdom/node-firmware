#include <Arduino.h>
#include <Packet/Packet.h>

class LoRaCom {
private:
    static const float frequency;

public:
    LoRaCom();
    void send(String payload);
    void send(const Packet& packet);
    bool receive(Packet& packet);
};