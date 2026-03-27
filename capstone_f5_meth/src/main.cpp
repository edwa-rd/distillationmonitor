/*
 * MTCH9010 + Pico + Temp Control - Methanol Detection
 * 
 * MTCH9010 Setup:
 * - MODE: CAP (capacitive)
 * - ECFG: OFF
 * - LOCK: OFF  
 * - OUTPUT: ON (enables UART streaming)
 * - USB Bridge: ON
 * - Connect capacitive sensor to J103
 * 
 * Pico Connections:
 * MTCH9010 J100 - Pico
 * Pin 2 (GND) - GND
 * Pin 6 (TX) - GP1 (RX)
 * Pin 7 (RX) - GP0 (TX)
 * 
 * MTCH9010 J100 - Pico
 * Pin 2 (GND) - GND
 * Pin 6 (TX) - GP7 (RX)
 * Pin 7 (RX) - GP6 (Tx)
 * 
 * Temp Board - Pico
 * Pin (GND) - (GND)
 * Pin (SDA) - GP8 (SDA)
 * Pin (SCL) - GP9 (SCL)
 */
#include <Arduino.h>
#include <HX711.h>

////////////////////////// new stuff ///////////////////////
#include <stdlib.h>
#include <Arduino.h>
#include <Wire.h>
#include <TimerInterrupt_Generic_Debug.h>
#include <RPi_Pico_TimerInterrupt.h>
#include <Wire.h>
#include "pico/stdlib.h"

////////////////////////////////////////////////////////////

#define MTCH_BAUD          38400
// #define FILTER_LEN         10
// #define ALERT_SAMPLE_COUNT 5


// stuff for the loadcell to work
const int LOADCELL_DOUT_PIN = 2;
const int LOADCELL_SCK_PIN = 3;

const int WAKE_SERIAL1 = 6;
const int WAKE_SERIAL2 = 7;

// scale definition
HX711 scale;

// stuff for I2C
const int SDA0 = 8;
const int SCL0 = 9;
const int TEMP_CONTROL_ADDRESS = 8;

// stuff for the uart reader to work
const int TX2 = 4;
const int RX2 = 5;

bool check_scale;
bool check_serial1;
bool check_serial2;
bool check_temp;

int data_serial1[2];
int data_serial2[2];

float data_scale;
float data_temp;
float data_temp_in;
float data_flow;

bool scale_checked;
bool serial1_checked;
bool serial2_checked;

String uartLine = "";
String uartLine2 = "";

unsigned long startTime;

int prevZone = 0;
int alertSamplesRemaining = 0;

union i2c_packet_t {
  float data;
  uint8_t byte_array[sizeof(float)];
};

// processing of the uart stream
void processLine(const String &line, int i) {
  if (!isDigit(line[0])) return;
  
  int standardVal = 0;
  int deltaVal = 0;
  
  if (sscanf(line.c_str(), "%d %d", &standardVal, &deltaVal) == 2) {
    
    // Serial Monitor output
    if(!i){
      data_serial1[0] = standardVal;
      data_serial1[1] = deltaVal; 
      serial1_checked = true;
      check_serial1 = false;
    }else{
      data_serial2[0] = standardVal;
      data_serial2[1] = deltaVal;
      serial2_checked = true;
      check_serial2 = false;
    }
  }
}

// void processLine2(const String &line, int i) {
//   if(!isDigit(line[0])) return;
//   int standardValue = 0;
//   int deltaValue = 0;

//   if(sscanf(line.c_str(), "%d %d", &standardValue, &deltaValue) == 2){
//     if(!i){
//       data_serial1[0] = standardValue;
//       data_serial1[1] = deltaValue; 
//       serial1_checked = true;
//       check_serial1 = false;
//     }else{
//       data_serial2[0] = standardValue;
//       data_serial2[1] = deltaValue;
//       serial2_checked = true;
//       check_serial2 = false;
//     }
//   }
// }

// function to process scale output
void scale_output(){
  data_scale = scale.get_units(10);
  scale_checked = true;
  check_scale = false;
}

// function to constuct a float from i2c read
float i2c_float_reconstruct(){
  i2c_packet_t temp_packet;
  if(Wire.available()){
    for (int i = 0;i<sizeof(float);i++) {
      int temp = Wire.read(); //reads the next byte
      if(temp != -1){
        temp_packet.byte_array[i] = temp;
      }
    }
  }
  return temp_packet.data;
}

void setup() {
  // usb serial setup
  Serial.begin(38400);
  // setup for uart serial1 and serial2
  Serial1.begin(MTCH_BAUD);
  Serial2.setTX(TX2);
  Serial2.setRX(RX2);
  Serial2.begin(MTCH_BAUD); // added 
  delay(3000);
  
  pinMode(WAKE_SERIAL1, OUTPUT);
  pinMode(WAKE_SERIAL2, OUTPUT);

  // setup for the scale
  Serial.println("Scale Initialization");
  scale.begin(LOADCELL_DOUT_PIN, LOADCELL_SCK_PIN); // initialize the pins that will be used for both data and clock communications
  scale.set_scale(1035.f); // sets the scale calibration taken from a known weight
  scale.tare(); // resets the scale to 0
  Serial.println("Scale Initialized");

  // I2C Wire setup
  Wire.setSDA(SDA0);
  Wire.setSCL(SCL0);
  Wire.begin();
  Serial.println("I2C Initialized");


  // setup for the output serial stream
  startTime = millis();
  Serial.println("========================================");
  Serial.println("MTCH9010 + Pico - Methanol Detection");
  Serial.println("========================================\n");
  Serial.println("Time\tSTD1\tDELTA1\tSTD2\tDELTA2\tMASS"); // added additional headings for the new data
  Serial.println("--------------------------------------------");

  // must be at bottom
  //add_repeating_timer_ms(-1*PERIOD_CYCLE_MS, timer_handler_cycle, NULL, &cycle); // setup global cycle timer
}

void loop(){
  // enters the first while loop
  check_serial1 = true;
  
  ///////////////////////////////// serial1 stuff /////////////////////////////////
  while(check_serial1){
    if (Serial1.available()){
      // block to read the serial input for serial1
      char c = Serial1.read();
      if (c == '\n') {
        processLine(uartLine,0);
        uartLine = "";
        check_serial2 = true;
        check_serial1 = false;
        Serial.print("serial1 checked\t");
      } else if (c != '\r') {
        uartLine += c;
      }
      
    }
  }

  ///////////////////////////////// serial2 stuff /////////////////////////////////
  while(check_serial2){
    if(Serial2.available()){
      // block to read the serial input for serial2
      char c = Serial2.read();
      if (c == '\n') {
        processLine(uartLine2,1);
        uartLine2 = "";
        check_temp = true;
        check_serial2 = false;
        Serial.print("serial2 checked\t");
      } else if (c != '\r') {
        uartLine2 += c;
      }
    }
  }

  ///////////////////////////////// temp stuff /////////////////////////////////
  while(check_temp){
    //put the address assigned on the slave device here followed by number of bytes of expected data
    Wire.requestFrom(TEMP_CONTROL_ADDRESS, 3*sizeof(float));

    data_temp = i2c_float_reconstruct();
    data_temp_in = i2c_float_reconstruct();
    data_flow = i2c_float_reconstruct();

    check_temp = false;
    Serial.print("temp checked");
  }

  ///////////////////////////////// scale stuff /////////////////////////////////
  scale_output();
  check_scale = false;
  Serial.print("scale checked\n");

  
  ///////////////////////////////// output stuff /////////////////////////////////
  unsigned long time = ((millis() - startTime) / 1000);
  
  Serial.printf("%ds\tSTD1=%d\tDELTA1=%d\tSTD2=%d\tDELTA2=%d\tMASS=%.2f\tTEMP=%.2f\tTEMP_IN=%.2f\tFLOW_COUNTS=%.f\n",
                time,data_serial1[0],data_serial1[1],data_serial2[0],data_serial2[1],data_scale,data_temp,data_temp_in,data_flow);
}