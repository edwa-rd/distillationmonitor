#include <Arduino.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <Wire.h>



#define ONE_WIRE_BUS 11 // temp sensor data pin
#define TEMP_SENSOR_COUNT 6

#define VALVE_PIN_OPEN 200 // TODO: update pin
#define VALVE_PIN_CLOSE 200 // TODO: update pin



OneWire oneWire(ONE_WIRE_BUS); // onewire instance for comm with onewire devices
DallasTemperature tempSensors(&oneWire); // pass onewire instance to dallas temperature
float temp[TEMP_SENSOR_COUNT]; // array for temperature values as floats

void open_valve() {
  digitalWrite(VALVE_PIN_CLOSE, LOW);
  digitalWrite(VALVE_PIN_OPEN, HIGH);
}

void close_valve() {
  digitalWrite(VALVE_PIN_CLOSE, HIGH);
  digitalWrite(VALVE_PIN_OPEN, LOW);
}


void setup() {
  tempSensors.begin(); // begin temp sensor serial
  Serial.println("temp sensor init!");

  // setup valve IO
  pinMode(VALVE_PIN_OPEN, OUTPUT);
  pinMode(VALVE_PIN_CLOSE, OUTPUT);

  // set valve to close by default
  close_valve();
  // test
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
