#include "SensorReader/ModbusReader.h"
#include "wiring_private.h"

// Create Serial2 on SERCOM3: Pin 1 = RX (PA23, PAD[1]), Pin 0 = TX (PA22, PAD[0])
// RS485 module must be wired to pins 0 (TX/DI) and 1 (RX/RO) instead of pins 13/14
Uart serial_sensor(&sercom3, 1, 0, SERCOM_RX_PAD_1, UART_TX_PAD_0);

void SERCOM3_Handler() {
    serial_sensor.IrqHandler();
}

ModbusReader::ModbusReader() : sensorNPK(), sensorSOL()
{
    pinMode(MAX485_DE_RE, OUTPUT);
    digitalWrite(MAX485_DE_RE, LOW);

    serial_sensor.begin(9600);
    pinPeripheral(0, PIO_SERCOM);  // PA22 -> SERCOM3 TX
    pinPeripheral(1, PIO_SERCOM);  // PA23 -> SERCOM3 RX

    // Modbus initialization
    // Sensor 1 : NPK (ID 1)
    sensorNPK.begin(NPK_SENSOR_ID, serial_sensor);
    sensorNPK.preTransmission(preTransmission);
    sensorNPK.postTransmission(postTransmission);
    
    // Sensor 2 : Sol (ID 2)
    sensorSOL.begin(SOL_SENSOR_ID, serial_sensor);
    sensorSOL.preTransmission(preTransmission);
    sensorSOL.postTransmission(postTransmission);
}

void ModbusReader::read() {
    readNPK();
    delay(200); 
    readSol();
}



String ModbusReader::toPayload() {
    String payload = "{";
    payload += "\"timestamp\":" + String(millis()) + ",";
    payload += "\"azote\":" + val_n + ",";
    payload += "\"phosphore\":" + val_p + ",";
    payload += "\"potassium\":" + val_k + ",";
    payload += "\"temp\":" + val_temp + ",";
    payload += "\"ph\":" + val_ph + ",";
    payload += "\"humidity\":" + val_hum;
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