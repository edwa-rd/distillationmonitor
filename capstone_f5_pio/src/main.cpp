#include <Arduino.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <Wire.h>



#define ONE_WIRE_BUS 11     // temp sensor data pin = gp11 = phsyical pin 15
#define TEMP_SENSOR_COUNT 3 // number of temperature sensors on the one wire bus

#define VALVE_PIN_OPEN 14   // open = gp14 = physical pin 19
#define VALVE_PIN_CLOSE 15  // close = gp15 = physical pin 20


OneWire oneWire(ONE_WIRE_BUS); // onewire instance for comm with onewire devices
DallasTemperature tempSensors(&oneWire); // pass onewire instance to dallas temperature
float temp[TEMP_SENSOR_COUNT]; // array for temperature values as floats

float temp_set_point = 25.0; // set point temperature in degrees celcius
float temp_threshold = 1.0; // set point hystersis treshold value. bottom_temp = temp_set_point - temp_threshold


enum states {
  open,       // open valve given amount
  close,      // close valve given amount
  stationary  // maintain current position
};
uint8_t current_state = states::close; // state variable, "stationary" by default

bool test_bool = false;


void setup() {
  tempSensors.begin(); // begin temp sensor serial
  Serial.println("temp sensor init!");

  // setup valve IO
  current_state = states::close;
  pinMode(VALVE_PIN_OPEN, OUTPUT);
  pinMode(VALVE_PIN_CLOSE, OUTPUT);
  // TODO: start intialization timer to postpone valve action for a while while intial heating

}

// TODO: add ESTOP functionality that forces valve open and does not let it close without full system reset or something


void loop() {
  // sample all temp sensors and store temps in array
  tempSensors.requestTemperatures();
  for (int i = 0; i < TEMP_SENSOR_COUNT; i++) {
    temp[i] = tempSensors.getTempCByIndex(i);
    
    // Serial.print("temp ");
    // Serial.print(i);
    // Serial.print(": ");
    // Serial.println(temp[i]);
  }

  Serial.printf("temp: %.2f\n", temp[0]);
  Serial.printf("range: %.2f to %.2f\n", temp_set_point-temp_threshold, temp_set_point+temp_threshold);

  if (temp[0] < temp_set_point - temp_threshold) {
    current_state = states::close;
  } else if (temp[0] > temp_set_point + temp_threshold) {
    current_state = states::open;
  } else {
    current_state = states::stationary;
  }

  Serial.printf("state: %d\n", current_state);

  Serial.println("before state machine!");
  switch (current_state) {
    //
    case states::open:
      digitalWrite(VALVE_PIN_CLOSE, LOW);
      digitalWrite(VALVE_PIN_OPEN, HIGH);
    break;

    //
    case states::close:
      digitalWrite(VALVE_PIN_OPEN, LOW);
      digitalWrite(VALVE_PIN_CLOSE, HIGH);
    break;

    //
    case states::stationary:
      digitalWrite(VALVE_PIN_OPEN, LOW);
      digitalWrite(VALVE_PIN_CLOSE, LOW);
    break;

    //
    default:
      digitalWrite(VALVE_PIN_OPEN, HIGH);
      digitalWrite(VALVE_PIN_CLOSE, HIGH);
    break;
  }

  // 

  // // test valve by alternating open/close every few seconds
  // if (test_bool) {
  //   current_state = states::open;
  // } else {
  //   current_state = states::close;
  // }
  // test_bool = !test_bool;
  
  Serial.println("Before sleep!");

  delay(2000);

  Serial.println("After sleep!");
}
