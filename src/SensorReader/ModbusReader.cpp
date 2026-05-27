#include "SensorReader/ModbusReader.h"

ModbusReader::ModbusReader() : sensorNPK(), sensorSOL()
{
    pinMode(MAX485_DE_RE, OUTPUT);
    digitalWrite(MAX485_DE_RE, LOW);

    Serial1.begin(9600); 

    // Modbus initialization
    // Sensor 1 : NPK (ID 1)
    sensorNPK.begin(NPK_SENSOR_ID, Serial1);
    sensorNPK.preTransmission(preTransmission);
    sensorNPK.postTransmission(postTransmission);
    
    // Sensor 2 : Sol (ID 2)
    sensorSOL.begin(SOL_SENSOR_ID, Serial1);
    sensorSOL.preTransmission(preTransmission);
    sensorSOL.postTransmission(postTransmission);
}

void ModbusReader::read() {
    readNPK();
    delay(200); 
    readSol();
}



String ModbusReader::toPayload(const String& nodeUuid, unsigned long timestamp) {
    String payload = "{";
    payload += "\"n\":"    + (val_n.isEmpty()    ? "0" : val_n)    + ",";
    payload += "\"p\":"    + (val_p.isEmpty()    ? "0" : val_p)    + ",";
    payload += "\"k\":"    + (val_k.isEmpty()    ? "0" : val_k)    + ",";
    payload += "\"temp\":" + (val_temp.isEmpty() ? "0" : val_temp) + ",";
    payload += "\"ph\":"   + (val_ph.isEmpty()   ? "0" : val_ph)   + ",";
    payload += "\"h\":"    + (val_hum.isEmpty()  ? "0" : val_hum);
    payload += "}";

    return payload;
}

void ModbusReader::readNPK() {
    uint8_t result = sensorNPK.readHoldingRegisters(0x001E, 3);

    if (result == sensorNPK.ku8MBSuccess) {
        val_n = String(sensorNPK.getResponseBuffer(0));
        val_p = String(sensorNPK.getResponseBuffer(1));
        val_k = String(sensorNPK.getResponseBuffer(2));
        Serial.println("NPK reading successful");
    } else {
        Serial.print("NPK error (Code "); 
        Serial.print(result, HEX); 
        Serial.println(")");
    }
}

void ModbusReader::readSol() {
    uint8_t result = sensorSOL.readHoldingRegisters(0x0000, 3);

    if (result == sensorSOL.ku8MBSuccess) {
        val_temp = String(sensorSOL.getResponseBuffer(0) / 10.0, 1);
        val_hum  = String(sensorSOL.getResponseBuffer(1) / 10.0, 1);
        val_ph   = String(sensorSOL.getResponseBuffer(2) / 10.0, 1);
        Serial.println("Sol Temp/Hum/PH reading successful");
    } else {
        Serial.print("Sol error (Code "); 
        Serial.print(result, HEX); 
        Serial.println(")");
    }
}

void ModbusReader::preTransmission() {
    digitalWrite(MAX485_DE_RE, HIGH);
}

void ModbusReader::postTransmission() {
    digitalWrite(MAX485_DE_RE, LOW);
}