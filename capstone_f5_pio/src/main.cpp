#include <Arduino.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <Wire.h>



#define ONE_WIRE_BUS 11 // temp sensor data pin
#define TEMP_SENSOR_COUNT 6



OneWire oneWire(ONE_WIRE_BUS); // onewire instance for comm with onewire devices
DallasTemperature tempSensors(&oneWire); // pass onewire instance to dallas temperature
float temp[TEMP_SENSOR_COUNT]; // array for temperature values as floats



void setup() {
  tempSensors.begin(); // begin temp sensor serial
  Serial.println("temp sensor init!");
}



void loop() {
  // sample all temp sensors and store temps in array
  tempSensors.requestTemperatures();
  for (int i = 0; i < TEMP_SENSOR_COUNT; i++) {
    temp[i] = tempSensors.getTempCByIndex(i);
    
    Serial.print("temp ");
    Serial.print(i);
    Serial.print(": ");
    Serial.println(temp[i]);
  }



}
