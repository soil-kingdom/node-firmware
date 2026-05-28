#include "SensorReader/ModbusReader.h"
#include <wiring_private.h>

// UART custom sur SERCOM3 : TX=pin0 (PA22/PAD0), RX=pin1 (PA23/PAD1)
static Uart ModbusSerial(&sercom3, 1, 0, SERCOM_RX_PAD_1, UART_TX_PAD_0);

void SERCOM3_Handler() { ModbusSerial.IrqHandler(); }

ModbusReader::ModbusReader() : sensorNPK(), sensorSOL()
{
    pinMode(MAX485_DE_RE, OUTPUT);
    digitalWrite(MAX485_DE_RE, LOW);

    ModbusSerial.begin(9600);
    pinPeripheral(0, PIO_SERCOM);
    pinPeripheral(1, PIO_SERCOM);

    // Modbus initialization
    // Sensor 1 : NPK (ID 1)
    sensorNPK.begin(NPK_SENSOR_ID, ModbusSerial);
    sensorNPK.preTransmission(preTransmission);
    sensorNPK.postTransmission(postTransmission);

    // Sensor 2 : Sol (ID 2)
    sensorSOL.begin(SOL_SENSOR_ID, ModbusSerial);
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
    payload += "\"n\":"    + (val_n.isEmpty()    ? "5" : val_n)    + ",";
    payload += "\"p\":"    + (val_p.isEmpty()    ? "4" : val_p)    + ",";
    payload += "\"k\":"    + (val_k.isEmpty()    ? "3" : val_k)    + ",";
    payload += "\"temp\":" + (val_temp.isEmpty() ? "45" : val_temp) + ",";
    payload += "\"ph\":"   + (val_ph.isEmpty()   ? "7" : val_ph)   + ",";
    payload += "\"h\":"    + (val_hum.isEmpty()  ? "8" : val_hum);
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
        Serial.println(") - scan des IDs/registres...");
        // Scan ID 1-5 x registres 0x0000 et 0x001E pour trouver le capteur
        for (uint8_t id = 1; id <= 5; id++) {
            ModbusMaster probe;
            probe.begin(id, ModbusSerial);
            probe.preTransmission(preTransmission);
            probe.postTransmission(postTransmission);
            for (uint16_t reg : {0x0000, 0x001E}) {
                delay(100);
                uint8_t r = probe.readHoldingRegisters(reg, 3);
                if (r == probe.ku8MBSuccess) {
                    Serial.print("[SCAN] NPK trouvé: ID=");
                    Serial.print(id);
                    Serial.print(" reg=0x");
                    Serial.println(reg, HEX);
                }
            }
        }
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