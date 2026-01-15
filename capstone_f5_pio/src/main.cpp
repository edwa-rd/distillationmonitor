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

#include <Arduino.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <Wire.h>
#include <TimerInterrupt_Generic_Debug.h>
#include <RPi_Pico_TimerInterrupt.h>


////////////////////////////////////// pins //////////////////////////////////////

#define ONE_WIRE_BUS 11     // temp sensor data pin = gp11 = phsyical pin 15
#define TEMP_SENSOR_COUNT 3 // number of temperature sensors on the one wire bus

#define VALVE_PIN_OPEN 14   // open = gp14 = physical pin 19
#define VALVE_PIN_CLOSE 15  // close = gp15 = physical pin 20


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

// create hardware timer instances
RPI_PICO_Timer timer_cycle(1);     // universal cycle timer
RPI_PICO_Timer timer_(2); // 
RPI_PICO_Timer timer_blink(3);


////////////////////////////////////// configuration variables //////////////////////////////////////

float temp_set_point = 25.0; // set point temperature in degrees celcius
float temp_threshold = 1.0; // set point hystersis treshold value. bottom_temp = temp_set_point - temp_threshold

uint8_t cycle_period_ms = 5000; // cycle period in ms

////////////////////////////////////// testing //////////////////////////////////////

bool test_bool = false;


////////////////////////////////////// timer handlers //////////////////////////////////////


bool timer_handler_cycle(struct repeating_timer *t) {
  (void) t;
  timer_blink.restartTimer();
  return true; // timer should be every so interval
}


////////////////////////////////////// setup //////////////////////////////////////

void setup() {
  delay(1000); // delay to allow serial monitor to connect before printing anything

  Serial.begin(115200); // begin debug serial
  Serial.println("hello debug!");

  tempSensors.begin(); // begin temp sensor serial
  Serial.println("temp sensor init!");

  // setup valve IO
  current_state = states::close;
  pinMode(VALVE_PIN_OPEN, OUTPUT);
  pinMode(VALVE_PIN_CLOSE, OUTPUT);
  // TODO: start intialization timer to postpone valve action for a while while intial heating


  // 
}

// TODO: add ESTOP functionality that forces valve open and does not let it close without full system reset or something



////////////////////////////////////// loop //////////////////////////////////////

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
