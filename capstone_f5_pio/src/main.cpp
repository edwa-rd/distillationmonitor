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
 *  - temperature sensors (ds18b20)
 * 
 * flow sensor pulse pin = gpio 20 (pin 26)
 *  - flow sensor outputs pulses on this pin, which are counted to determine flow rate
 *  
 * 
 * valve open pin  = gpio 18 (pin 24)
 * valve close pin = gpio 17 (pin 22)
 *  - valve moves according to the following truth table:
 *      --------------------------------
 *      | open  | close |    action    |
 *      --------------------------------
 *      |   0   |   0   |  stationary  |
 *      |   0   |   1   |    close     |
 *      |   1   |   0   |     open     |
 *      |   1   |   1   |     open     |
 *      --------------------------------
 * 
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

////////////////////////////////////// configuration variables //////////////////////////////////////

float temp_set_point = 45.0; // set point temperature in degrees celcius
float temp_threshold = 2.0; // set point hystersis treshold value. bottom_temp = temp_set_point - temp_threshold

const uint16_t valve_crack_time_ms = 838; // time to crack valve open from fully closed position in ms
const uint16_t valve_movement_duration_max_ms = 1000; // maximum allowed time 
const float kp = 0.7; // proportional scaling factor

const int16_t CYCLE_PERIOD_MS = 2500; // cycle period in ms, 5s by default

const uint8_t TRACKING_SENSOR_INDEX = 1; // pick which temp sensor to track
/*
 * 0: 1st sensor in water loop
 * 1: top sensor in water loop
 * 2: output sensor in water loop
*/


////////////////////////////////////// testing //////////////////////////////////////

bool test_bool = false;
bool test_bool_2 = false;

bool emergency_stop_pressed = true; // TEMPORARY, SET TO TRUE TO DISABLE SYSTEM AND FORCE LOOP TO COOL







////////////////////////////////////// actual code //////////////////////////////////////

////////////////////////////////////// pins //////////////////////////////////////

#define ONE_WIRE_BUS 11     // temp sensor data pin = gp11 = phsyical pin 15
#define TEMP_SENSOR_COUNT 3 // number of temperature sensors on the one wire bus

#define VALVE_PIN_OPEN 18   // open = gp18 = physical pin 24
#define VALVE_PIN_CLOSE 17  // close = gp17 = physical pin 22

#define PIN_FLOW_SENSOR_PULSE 20 // pulse pin for flow sensor = gp20 = physical pin 26

////////////////////////////////////// variables //////////////////////////////////////

OneWire oneWire(ONE_WIRE_BUS); // onewire instance for comm with onewire devices
DallasTemperature tempSensors(&oneWire); // pass onewire instance to dallas temperature
float temp[TEMP_SENSOR_COUNT]; // array for temperature values as floats

// used to set which state the valve should transition into
enum states {
  open,       // open valve given amount
  close,      // close valve given amount
  stationary // maintain current position
};
uint8_t current_state = states::stationary; // state variable, "stationary" by default

float valve_movement_duration_ms = 100.0; // how long valve should move for in ms, set during runtime based on temperature

static repeating_timer_t cycle;

bool startup_mode = true; // used to track if system is in startup mode

unsigned long flow_pulse_count = 0; // global variable to track flow sensor pulse count, updated in isr
unsigned long flow_pulse_count_prev = 0;



////////////////////////////////////// timer handlers //////////////////////////////////////

// valve movement timer
int64_t timer_handler_movement(alarm_id_t id, __unused void *user_data) {
  if (flow_pulse_count > 0) {
    // if there is some amount of flow, flow_pulse_count should be > 0, therefore stop the valve
    current_state = states::stationary;
  } else {
    // if there is no flow, open the valve for 100ms and check again
    current_state = states::open;
    add_alarm_in_ms(50, timer_handler_movement, NULL, false);
  }
  flow_pulse_count = 0;
  return false;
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

  flow_pulse_count = 0; // reset flow pulse count every cycle

  if (flow_pulse_count > 0) {
    // if there is some amount of flow, flow_pulse_count should be > 0, therefore stop the valve
    current_state = states::stationary;
  } else {
    // if there is no flow, open the valve for 100ms and check again
    current_state = states::open;
    add_alarm_in_ms(100, timer_handler_movement, NULL, false);
  }

  // exit startup mode if temperature is higher than set point - offset
  if (temp[TRACKING_SENSOR_INDEX] > temp_set_point - temp_threshold) {
    startup_mode = false;
  }

  if (startup_mode) {return true;} // pre-emptively return if in startup mode

  
  // set movement time based on temperature error
  valve_movement_duration_ms = (abs(temp[TRACKING_SENSOR_INDEX] - temp_set_point)/temp_set_point)*valve_movement_duration_max_ms*kp;

  if (temp[TRACKING_SENSOR_INDEX] < temp_set_point - temp_threshold) {
    current_state = states::close;
    add_alarm_in_ms(valve_movement_duration_ms, timer_handler_movement, NULL, false);
  } else if (temp[TRACKING_SENSOR_INDEX] > temp_set_point + temp_threshold) {
    current_state = states::open;
    add_alarm_in_ms(valve_movement_duration_ms, timer_handler_movement, NULL, false);
  } else {
    current_state = states::stationary;
  }
  
  return true; // return true for timer to repeat
}

////////////////////////////////////// button isrs //////////////////////////////////////

void emergency_stop() {
  cancel_repeating_timer(&cycle); // stop global cycle timer
  digitalWrite(LED_BUILTIN, HIGH); // force heartbeat LED high
  digitalWrite(VALVE_PIN_OPEN, HIGH); // force valve fully open to cool system
  digitalWrite(VALVE_PIN_CLOSE, LOW); // force valve fully open to cool system
  while (true) {
    Serial.println("emergency stopped!");
    sleep_ms(2000);
  }
}

void flow_sensor_isr() {
  flow_pulse_count++;
}


////////////////////////////////////// setup //////////////////////////////////////

void setup() {
  sleep_ms(4000); // delay to allow serial monitor to connect before printing anything

  Serial.begin(115200); // begin debug serial
  Serial.println("hello debug!");

  // setup emergency stop pin
  //pinMode(PIN_EMERGENCY_STOP_NC, INPUT);
  //Serial.println("estop pin init!");

  // setup heartbeat LED
  pinMode(LED_BUILTIN, OUTPUT);
  int i;
  for (i = 0; i < 10; i++) {
    digitalWrite(LED_BUILTIN, HIGH);
    sleep_ms(200);
    digitalWrite(LED_BUILTIN, LOW);
    sleep_ms(200);
  }
  Serial.println("heartbeat led init!");

  
  // setup temp sensor onewire
  tempSensors.begin();
  Serial.println("temp sensors init!");
  
  // setup valve IO
  current_state = states::close;
  pinMode(VALVE_PIN_OPEN, OUTPUT);
  pinMode(VALVE_PIN_CLOSE, OUTPUT);
  Serial.println("valve pins configured!"); 
  
  // if estop pressed, bypass startup routine
  if (emergency_stop_pressed) {
    emergency_stop();
  }

  // setup pulse counter interrupt
  pinMode(PIN_FLOW_SENSOR_PULSE, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_FLOW_SENSOR_PULSE), flow_sensor_isr, RISING);

  // put system into startup state
  startup_mode = true;
  digitalWrite(VALVE_PIN_OPEN, LOW);
  digitalWrite(VALVE_PIN_CLOSE, HIGH);
  for (i = 0; i < 7; i++) { // usb disconnect sleep workaround
    sleep_ms(500);
    Serial.println(i);
  }

  digitalWrite(VALVE_PIN_OPEN, HIGH);
  digitalWrite(VALVE_PIN_CLOSE, LOW);
  sleep_ms(valve_crack_time_ms); // partially open valve
  current_state = states::stationary;
  Serial.println("valve cracked!");



  
  // these have to be the last thing in the setup for some reason
  add_repeating_timer_ms(-1*CYCLE_PERIOD_MS, timer_handler_cycle, NULL, &cycle); // setup global cycle timer
}

// TODO: add ESTOP functionality that forces valve open and does not let it close without full system reset or something



////////////////////////////////////// loop //////////////////////////////////////

void loop() {
  // temporary, TODO: need a button to do this later
  if (emergency_stop_pressed) {
    emergency_stop();
  }

  // sample all temp sensors and store temps in array
  tempSensors.requestTemperatures();
  for (int i = 0; i < TEMP_SENSOR_COUNT; i++) {
    temp[i] = tempSensors.getTempCByIndex(i);
    /*
     * SAFETY CHECK
     *  if any temp sensor is reading <-50degC, consider it error state and do the following:
     *    - stop the global cycle timer
     *    - force the heartbeat LED constant high
     *    - force valve fully open to cool system
     *    - trap the system
     *    - print error message every 2s to prevent arduino from WDT killing and hanging
    */
    if (temp[i] < -50.0) {
      cancel_repeating_timer(&cycle); // stop global cycle timer
      digitalWrite(LED_BUILTIN, HIGH); // force heartbeat LED high
      digitalWrite(VALVE_PIN_OPEN, HIGH); // force valve fully open to cool system
      digitalWrite(VALVE_PIN_CLOSE, LOW); // force valve fully open to cool system
      while (true) { // trap system and print error every 2s to prevent arduino from WDT killing and hanging
        Serial.println("temperature sensor error!");
        sleep_ms(2000);
      }
    }
  }

  // print out all temperatures
  int i = 0;
  for (i = 0; i < TEMP_SENSOR_COUNT; i++) {
    Serial.printf("temp %d: %.2f\n", i, temp[i]);
  }
  Serial.printf("range: %.2f to %.2f\n", temp_set_point-temp_threshold, temp_set_point+temp_threshold); // print temp range
  Serial.printf("move time: %.2f\n", valve_movement_duration_ms); // print proportional move time
  Serial.printf("state: %d\n", current_state); // print current state
  Serial.printf("startup mode: %d\n", startup_mode); // print startup mode state

  Serial.printf("pulse count: %d\n", flow_pulse_count); // print number of pulses counted for flow sensor
  Serial.printf("pulse count diff: %d\n", flow_pulse_count - flow_pulse_count_prev);
  flow_pulse_count_prev = flow_pulse_count;

  // set open/close gpio based on state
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
