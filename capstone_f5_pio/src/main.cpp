/*
 *  edwa-rd on github+codeberg
 *  https://edwork.blog/
 * 
 *  ubc okanagan
 *  engr 499
 *  group f5
*/

/*
 * PHYSICAL PIN LAYOUT
 * 
 * one wire bus = gpio 11 (pin 15)
 * 
 * valve open pin  = gpio 14 (pin 19)
 * valve close pin = gpio 15 (pin 20)
 * 
*/

// must be placed before #include "TimerInterrupt_Generic.h"
#define TIMER_INTERRUPT_DEBUG         0
#define _TIMERINTERRUPT_LOGLEVEL_     0

////////////////////////////////////// includes //////////////////////////////////////

#include <stdlib.h>
#include <Arduino.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <Wire.h>
#include <TimerInterrupt_Generic_Debug.h>
#include <RPi_Pico_TimerInterrupt.h>
#include "pico/stdlib.h"


////////////////////////////////////// pins //////////////////////////////////////

#define ONE_WIRE_BUS 11     // temp sensor data pin = gp11 = phsyical pin 15
#define TEMP_SENSOR_COUNT 3 // number of temperature sensors on the one wire bus

#define VALVE_PIN_OPEN 17   // open = gp17 = physical pin 22
#define VALVE_PIN_CLOSE 18  // close = gp18 = physical pin 24


////////////////////////////////////// variables //////////////////////////////////////

OneWire oneWire(ONE_WIRE_BUS); // onewire instance for comm with onewire devices
DallasTemperature tempSensors(&oneWire); // pass onewire instance to dallas temperature
float temp[TEMP_SENSOR_COUNT]; // array for temperature values as floats

// used to set which state the valve should transition into
enum states {
  open,       // open valve given amount
  close,      // close valve given amount
  stationary  // maintain current position
};
uint8_t current_state = states::close; // state variable, "stationary" by default

// how long valve should move for in ms, set during runtime
float valve_movement_duration_ms = 1000.0;
float kp = 1.2;

static repeating_timer_t cycle;


////////////////////////////////////// configuration variables //////////////////////////////////////

float temp_set_point = 10.0; // set point temperature in degrees celcius
float temp_threshold = 2.0; // set point hystersis treshold value. bottom_temp = temp_set_point - temp_threshold

int16_t cycle_period_ms = 3000; // cycle period in ms, 5s by default

const uint8_t tracking_sensor = 1; // pick which temp sensor to track
/*
 * 0: 1st sensor in water loop
 * 1: top sensor in water loop
 * 2: output sensor in water loop
*/



////////////////////////////////////// testing //////////////////////////////////////

bool test_bool = false;
bool test_bool_2 = false;


////////////////////////////////////// timer handlers //////////////////////////////////////

// valve movement timer
int64_t timer_handler_movement(alarm_id_t id, __unused void *user_data) {
  current_state = states::stationary;
  return 0;
}


// led blink timer
int64_t timer_handler_blink(alarm_id_t id, __unused void *user_data) {
  // turn off led after being turned on elsewhere
  digitalWrite(LED_BUILTIN, LOW);
  return false; // dont repeat timer
}


// global cycle timer
bool timer_handler_cycle(__unused struct repeating_timer *t) {
  // blink led for 50ms every cycle for heartbeat
  digitalWrite(LED_BUILTIN, HIGH);
  add_alarm_in_ms(100, timer_handler_blink, NULL, false);

  
  valve_movement_duration_ms = (abs(temp[tracking_sensor] - temp_set_point)/temp_set_point)*3000*kp;

  if (temp[tracking_sensor] < temp_set_point - temp_threshold) {
    current_state = states::close;
    add_alarm_in_ms(valve_movement_duration_ms, timer_handler_movement, NULL, false);
  } else if (temp[tracking_sensor] > temp_set_point + temp_threshold) {
    current_state = states::open;
    add_alarm_in_ms(valve_movement_duration_ms, timer_handler_movement, NULL, false);
  } else {
    current_state = states::stationary;
  }
  
  return true; // return true for timer to repeat
}


////////////////////////////////////// setup //////////////////////////////////////

void setup() {
  // debug
  pinMode(LED_BUILTIN, OUTPUT);

  sleep_ms(5000); // delay to allow serial monitor to connect before printing anything

  Serial.begin(115200); // begin debug serial
  Serial.println("hello debug!");

  tempSensors.begin(); // begin temp sensor serial
  Serial.println("temp sensor init!");

  // setup valve IO
  current_state = states::close;
  pinMode(VALVE_PIN_OPEN, OUTPUT);
  pinMode(VALVE_PIN_CLOSE, OUTPUT);
  Serial.println("valve pins configured!");

  
  // these have to be the last thing in the setup for some reason
  add_repeating_timer_ms(-1*cycle_period_ms, timer_handler_cycle, NULL, &cycle);
}

// TODO: add ESTOP functionality that forces valve open and does not let it close without full system reset or something



////////////////////////////////////// loop //////////////////////////////////////

void loop() {
  // sample all temp sensors and store temps in array
  tempSensors.requestTemperatures();
  for (int i = 0; i < TEMP_SENSOR_COUNT; i++) {
    temp[i] = tempSensors.getTempCByIndex(i);
    if (temp[i] < -50.0) {
      cancel_repeating_timer(&cycle);
      digitalWrite(LED_BUILTIN, HIGH);
      while (true) {
        Serial.println("temperature sensor error!");
        sleep_ms(2000);
      }
    }
  }
  int i = 0;
  for (i = 0; i < TEMP_SENSOR_COUNT; i++) {
    Serial.printf("temp %d: %.2f\n", i, temp[i]);
  }
  Serial.printf("range: %.2f to %.2f\n", temp_set_point-temp_threshold, temp_set_point+temp_threshold);

  Serial.printf("move time: %.2f\n", valve_movement_duration_ms);
  
  Serial.printf("state: %d\n", current_state);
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
}
