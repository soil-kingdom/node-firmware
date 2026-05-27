#pragma once    
#include <string>
#include <Arduino.h>

class ISensorReader
{
public:
    ISensorReader() = default;
    ~ISensorReader() = default;

    virtual void read() = 0;
    virtual String toPayload(const String& nodeUuid, unsigned long timestamp) = 0;
};