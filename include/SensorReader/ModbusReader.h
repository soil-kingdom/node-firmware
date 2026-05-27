#pragma once
#include "ISensorReader.h"
#include <functional>
#include <ModbusMaster.h>

#define NPK_SENSOR_ID 1
#define SOL_SENSOR_ID 2

class ModbusReader : public ISensorReader
{
private:
    String val_n = "";
    String val_p = "";
    String val_k = "";
    String val_temp = "";
    String val_hum = "";
    String val_ph = "";
    ModbusMaster sensorNPK;
    ModbusMaster sensorSOL;
    void readNPK();
    void readSol();
    static void preTransmission();
    static void postTransmission();
public:
    static const int MAX485_DE_RE = 3;
    ModbusReader();
    void read() override;
    String toPayload(const String& nodeUuid, unsigned long timestamp) override;
};

