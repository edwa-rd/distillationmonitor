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
 * i2c sda (I2C0/Wire) = gpio 14 (pin 19)
 * i2c scl (I2C0/Wire) = gpio 15 (pin 20)
 * i2c interrupt = gpio 13 (pin 17)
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


////////////////////////////////////// testing //////////////////////////////////////

//***!!!!!** MAKE SURE THESEvalve_movement_state == movement_states::open ARE ALL SET TO FALSE WHEN STARTING A RUN ****!!!!!!!***/
bool emergency_stop_pressed = false; // TEMPORARY, SET TO TRUE TO DISABLE SYSTEM AND FORCE LOOP TO COOL

bool bypass_startup_valve_movement = false; // set to true to bypass valve movement at startup, use while running test to prevent temp spikes

bool bypass_startup_mode = false; 

uint32_t test_int = 0;






//////// potentially known good configs ////////

// FLOW_PULSE_COUNT_THRESHOLD = 1
// PERIOD_FLOW_CALC_MS = 2000
// FLOW_PULSE_COUNT_TARGET_MINIMUM = 10
// flow_pulse_count_target_increment = 1
// VALVE_MOVEMENT_DURATION_MAX_MS = 250
// kp = 1.5
// PERIOD_CYCLE_MS = 20000

// startup (isolate methanol)
// temp_set_point = 40.0
// FLOW_PULSE_COUNT_TARGET_STARTUP = 45 // 50 might be better



////////////////////////////////////// configuration variables //////////////////////////////////////

float temp_set_point = 48.0; // set point temperature in degrees celcius
const uint8_t FLOW_PULSE_COUNT_TARGET_INITIAL = 22; // mostly used for manual testing
/*
 * target temps
 * isopronanol
 *   minimum: 48.0 C ?
 *   consistent output: 63.0 C
 *
*/
float temp_tracking_mode_percentage = 0.85; // percentage of set point temperature to transition to tracking mode

const float TEMP_THRESHOLD = 0.3; // set point hystersis treshold value. bottom_temp = temp_set_point - temp_threshold

const uint8_t FLOW_PULSE_COUNT_THRESHOLD = 1; // "hysteresis" threshold from set point
const int16_t PERIOD_FLOW_CALC_MS = 2000; // period of flow calculation timer
const uint8_t FLOW_PULSE_COUNT_TARGET_STARTUP = 40;
const uint8_t FLOW_PULSE_COUNT_TARGET_MINIMUM = 10;
/*
 * flow pulse count set points
 * ~35 for 21.5 C input water basically doesnt flow
 *
*/
uint8_t flow_pulse_count_target_increment = 1;
uint8_t flow_pulse_count_target_decrement = 0.5*flow_pulse_count_target_increment;

const uint16_t VALVE_MOVEMENT_DURATION_MAX_MS = 250; // maximum time valve can move in one movement
const float kp = 1.5; // proportional scaling factor
const float kp_flow = 0.5; // flow rate proportional scaling factor

const int16_t PERIOD_CYCLE_MS = 20000; // cycle period in ms, 5s by default

const uint8_t TRACKING_SENSOR_INDEX = 1; // pick which temp sensor to track
const uint8_t INPUT_SENSOR_INDEX = 0; // which sensor is the "input" water temp, used for i2c data collection
/*
* 0: 1st sensor in water loop
* 1: top sensor in water loop
* 2: output sensor in water loop
*/





////////////////////////////////////// actual code //////////////////////////////////////

////////////////////////////////////// function declarations //////////////////////////////////////

void open_valve(uint32_t);
void close_valve(uint32_t);



////////////////////////////////////// pins //////////////////////////////////////

#define ONE_WIRE_BUS 11     // temp sensor data pin = gp11 = phsyical pin 15
#define TEMP_SENSOR_COUNT 3 // number of temperature sensors on the one wire bus

#define PIN_VALVE_OPEN 18   // open = gp18 = physical pin 24
#define PIN_VALVE_CLOSE 17  // close = gp17 = physical pin 22

#define PIN_FLOW_SENSOR_PULSE 20 // pulse pin for flow sensor = gp20 = physical pin 26

#define I2C_ADDRESS 8    // i2c address
#define PIN_I2C_INT 13   // i2c interrupt pin
#define PIN_I2C_SDA 14   // i2c0 sda pin
#define PIN_I2C_SCL 15   // i2c0 scl pin

////////////////////////////////////// variables //////////////////////////////////////

OneWire oneWire(ONE_WIRE_BUS); // onewire instance for comm with onewire devices
DallasTemperature tempSensors(&oneWire); // pass onewire instance to dallas temperature
float temp[TEMP_SENSOR_COUNT]; // array for temperature values as floats

// used to set which state the valve should transition into
enum movement_states {
  open,       // open valve given amount
  close,      // close valve given amount
  stationary // maintain current position
};
uint8_t valve_movement_state = movement_states::stationary; // valve movement state variable, "stationary" by default
float valve_movement_duration_ms = 100.0; // how long valve should move for in ms, set during runtime based on temperature

// used to set operation mode
enum run_mode_states {
  startup,          // in startup mode, set flow to a minimal fixed value to
  temp_tracking     //
};
uint8_t run_mode = run_mode_states::startup; // run state variable, "startup" by default


static repeating_timer_t cycle;
static repeating_timer_t flow_calc;


const float FLOW_PULSE_COUNT_MAX_FLOW = PERIOD_FLOW_CALC_MS * (8.5/100.0); // should be about 85 pulses/second max, changed based on PERIOD_FLOW_CALC_MS
int32_t flow_pulse_count = 0; // global variable to track flow sensor pulse count, updated in isr
int32_t flow_pulse_count_diff = 0;
int32_t flow_pulse_count_target = FLOW_PULSE_COUNT_TARGET_STARTUP; // target flow amount in pulses/second, set during run time

union i2c_packet_t {
  float data;
  uint8_t byte_array[sizeof(float)];
};


////////////////////////////////////// timer handlers //////////////////////////////////////

// valve movement timer
int64_t timer_handler_movement(alarm_id_t id, __unused void *user_data) {
  if (flow_pulse_count > 0) {
    // if there is some amount of flow, flow_pulse_count should be > 0, therefore stop the valve
    valve_movement_state = movement_states::stationary;
  } else {
    // if there is no flow, open the valve for 100ms and check again
    valve_movement_state = movement_states::open;
    add_alarm_in_ms(50, timer_handler_movement, NULL, false);
  }

  // put valve into stationary state
  digitalWrite(PIN_VALVE_CLOSE, LOW);
  digitalWrite(PIN_VALVE_OPEN, LOW);
  valve_movement_state = movement_states::stationary;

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

  // leave startup mode if temp is more than 80% of set point
  if (temp[TRACKING_SENSOR_INDEX] > temp_tracking_mode_percentage*temp_set_point) {
    run_mode = run_mode_states::temp_tracking;
  }

  // preemptively return if in startup mode
  if (run_mode == run_mode_states::startup) {
    flow_pulse_count_target = FLOW_PULSE_COUNT_TARGET_STARTUP;
    return true;
  }

  flow_pulse_count_target_increment = round(kp_flow*(abs(temp_set_point-temp[TRACKING_SENSOR_INDEX])));
  flow_pulse_count_target_decrement = ceil(0.5*flow_pulse_count_target_increment);

  // global cycle timer should interpret temperature and use that to set the flow target
  if (temp[TRACKING_SENSOR_INDEX] > temp_set_point + TEMP_THRESHOLD) {
    flow_pulse_count_target += flow_pulse_count_target_increment;
  } else if (temp[TRACKING_SENSOR_INDEX] < temp_set_point - TEMP_THRESHOLD) {
    if (flow_pulse_count_target <= FLOW_PULSE_COUNT_TARGET_MINIMUM + flow_pulse_count_target_increment) {
      flow_pulse_count_target = FLOW_PULSE_COUNT_TARGET_MINIMUM;
    } else {
      flow_pulse_count_target -= flow_pulse_count_target_decrement;
    }
  }

  return true; // return true for timer to repeat
}

bool timer_handler_flow_calc(__unused struct repeating_timer *t) {
  // flow calculation
  flow_pulse_count_diff = flow_pulse_count;
  flow_pulse_count = 0;

  // control valve position (based on flow)
  valve_movement_duration_ms = VALVE_MOVEMENT_DURATION_MAX_MS*kp*(abs(flow_pulse_count_target-flow_pulse_count_diff)/FLOW_PULSE_COUNT_MAX_FLOW);

  if (flow_pulse_count_diff > flow_pulse_count_target + FLOW_PULSE_COUNT_THRESHOLD) {
    close_valve(valve_movement_duration_ms);
  } else if (flow_pulse_count_diff < flow_pulse_count_target - FLOW_PULSE_COUNT_THRESHOLD) {
    open_valve(valve_movement_duration_ms);
  }

  return true; // return true for timer to repeat
}

////////////////////////////////////// button isrs //////////////////////////////////////

void emergency_stop() {
  cancel_repeating_timer(&cycle); // stop global cycle timer
  digitalWrite(LED_BUILTIN, HIGH); // force heartbeat LED high
  digitalWrite(PIN_VALVE_OPEN, HIGH); // force valve fully open to cool system
  digitalWrite(PIN_VALVE_CLOSE, LOW); // force valve fully open to cool system
  while (true) {
    Serial.println("emergency stopped!");
    sleep_ms(2000);
  }
}

void flow_sensor_isr() {
  flow_pulse_count++;
}

////////////////////////////////////// i2c handler(s) //////////////////////////////////////

void i2c_handler_tx (void) {
  i2c_packet_t packet;

  // send tracking temperature to data collection board
  packet.data = temp[TRACKING_SENSOR_INDEX];
  Wire1.write(packet.byte_array, sizeof(float));

  // send input water temperature to data collection board
  packet.data = temp[INPUT_SENSOR_INDEX];
  Wire1.write(packet.byte_array, sizeof(float));

  // send flow pulse count to data collection board
  packet.data = flow_pulse_count_diff;
  Wire1.write(packet.byte_array, sizeof(float));
}


////////////////////////////////////// functions //////////////////////////////////////

void open_valve(uint32_t move_time_ms) {
  digitalWrite(PIN_VALVE_CLOSE, LOW);
  digitalWrite(PIN_VALVE_OPEN, HIGH);
  valve_movement_state = movement_states::open;
  add_alarm_in_ms(move_time_ms, timer_handler_movement, NULL, NULL);
}

void close_valve(uint32_t move_time_ms) {
  digitalWrite(PIN_VALVE_CLOSE, HIGH);
  digitalWrite(PIN_VALVE_OPEN, LOW);
  valve_movement_state = movement_states::close;
  add_alarm_in_ms(move_time_ms, timer_handler_movement, NULL, NULL);
}

////////////////////////////////////// setup //////////////////////////////////////

void setup() {
  sleep_ms(5000); // delay to allow serial monitor to connect before printing anything

  Serial.begin(115200); // begin debug serial
  Serial.println("hello debug!");

  // setup emergency stop pin
  //pinMode(PIN_EMERGENCY_STOP_NC, INPUT);
  //Serial.println("estop pin init!");

  // setup heartbeat LED
  pinMode(LED_BUILTIN, OUTPUT);
  int i;
  for (i = 0; i < 5; i++) {
    Serial.println("");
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
  valve_movement_state = movement_states::close;
  pinMode(PIN_VALVE_OPEN, OUTPUT);
  pinMode(PIN_VALVE_CLOSE, OUTPUT);
  Serial.println("valve pins configured!");

  // if estop pressed, bypass startup routine
  if (emergency_stop_pressed) {
    emergency_stop();
  }

  // setup pulse counter interrupt
  pinMode(PIN_FLOW_SENSOR_PULSE, INPUT_PULLDOWN);
  attachInterrupt(digitalPinToInterrupt(PIN_FLOW_SENSOR_PULSE), flow_sensor_isr, RISING);

  // put system into startup state
  run_mode = run_mode_states::startup;
  flow_pulse_count_target = FLOW_PULSE_COUNT_TARGET_STARTUP;
  if (bypass_startup_mode) {
    run_mode = run_mode_states::temp_tracking;
    flow_pulse_count_target = FLOW_PULSE_COUNT_TARGET_INITIAL;
  } 


  if (!bypass_startup_valve_movement) {
    digitalWrite(PIN_VALVE_OPEN, LOW);
    digitalWrite(PIN_VALVE_CLOSE, HIGH);
    for (i = 0; i < 7; i++) { // usb disconnect sleep workaround
      sleep_ms(500);
      Serial.println(i);
    }
    Serial.println("valve fully closed!");

    digitalWrite(PIN_VALVE_OPEN, HIGH);
    digitalWrite(PIN_VALVE_CLOSE, LOW);
    for (i = 0; i < 7; i++) { // usb disconnect sleep workaround
      sleep_ms(500);
      Serial.println(i);
    }
    Serial.println("valve fully opened!");
  } else {
    Serial.println("valve startup movement skipped!");
  }

  // setup i2c comm and interrupt pin
  pinMode(PIN_I2C_INT, OUTPUT);
  digitalWrite(PIN_I2C_INT, LOW);
  Serial.printf("i2c interrupt pin init!\n");
  Wire1.setSDA(PIN_I2C_SDA);
  Wire1.setSCL(PIN_I2C_SCL);
  Serial.printf("i2c pins configured!\n");
  Wire1.begin(I2C_ADDRESS);
  Serial.printf("i2c begun!\n");
  Wire1.onRequest(i2c_handler_tx);
  Serial.printf("i2c handler init!\n");

  // print startup parameters for verification
  Serial.printf("initial target flow: %d\n", flow_pulse_count_target);
  Serial.printf("initial target temperature: %.2f\n", temp_set_point);
  Serial.printf("initial run state: %d\n", run_mode);


  // these have to be the last thing in the setup for some reason
  add_repeating_timer_ms(-1*PERIOD_CYCLE_MS, timer_handler_cycle, NULL, &cycle); // setup global cycle timer
  add_repeating_timer_ms(-1*PERIOD_FLOW_CALC_MS, timer_handler_flow_calc, NULL, &flow_calc); // setup global cycle timer
}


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
      digitalWrite(PIN_VALVE_OPEN, HIGH); // force valve fully open to cool system
      digitalWrite(PIN_VALVE_CLOSE, LOW); // force valve fully open to cool system
      while (true) { // trap system and print error every 2s to prevent arduino from WDT killing and hanging
        Serial.println("temperature sensor error!");
        sleep_ms(2000);
      }
    }
  }





  // print out all relevant information for monitoring
  Serial.printf("\n\n\n\n\n"); // spaces for readability between sets
  if (run_mode == run_mode_states::startup) {
    Serial.printf("run mode: startup\n"); // print startup mode state
  } else if (run_mode == run_mode_states::temp_tracking) {
    Serial.printf("run mode: tracking\n");
  } else {
    Serial.printf("run mode: unknown\n");
  }

  int i;
  for (i = 0; i < TEMP_SENSOR_COUNT; i++) {
    Serial.printf("temp %d: %.2f\n", i, temp[i]);
  }
  Serial.printf("\ntracked temp: %.2f\n", temp[TRACKING_SENSOR_INDEX]);
  Serial.printf("range: %.2f to %.2f\n", temp_set_point-TEMP_THRESHOLD, temp_set_point+TEMP_THRESHOLD); // print temp range
  if (valve_movement_state == movement_states::open) {
    Serial.printf("\nmove_state: open\n"); // print current state
  } else if (valve_movement_state == movement_states::close) {
    Serial.printf("\nmove_state: close\n"); // print current state
  } else if (valve_movement_state == movement_states::stationary) {
    Serial.printf("\nmove_state: stationary\n"); // print current state
  } else {
    Serial.printf("\nmove_state: unknown"); // print current state
  }
  Serial.printf("move time: %.2f\n", valve_movement_duration_ms*kp); // print proportional move time

  Serial.printf("\npulse target: %d\n", flow_pulse_count_target);
  Serial.printf("pulse count: %d\n", flow_pulse_count_diff); // print number of pulses counted for flow sensor

  Serial.printf("\npulse count startup: %d\n", FLOW_PULSE_COUNT_TARGET_STARTUP);
  Serial.printf("pulse count minimum: %d\n", FLOW_PULSE_COUNT_TARGET_MINIMUM);
  Serial.printf("pulse count target increase: %d\n", flow_pulse_count_target_increment);
  Serial.printf("pulse count target decrease: %.2f\n", flow_pulse_count_target_decrement);  
}
