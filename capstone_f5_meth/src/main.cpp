/*
 * MTCH9010 + Pico - Methanol Detection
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
 * MTCH9010 J100 → Pico
 * Pin 2 (GND) → GND
 * Pin 6 (TX) → GP1 (RX)
 * Pin 7 (RX) → GP0 (TX)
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

const int16_t PERIOD_CYCLE_MS = 5000; // cycle period in ms, 5s by default

static repeating_timer_t cycle;

////////////////////////////////////////////////////////////

#define MTCH_BAUD          38400
#define FILTER_LEN         10
#define ALERT_SAMPLE_COUNT 5

#define BASELINE           600
#define ETHANOL_THRESHOLD  700
#define METHANOL_THRESHOLD 800

// stuff for the loadcell to work
const int LOADCELL_DOUT_PIN = 2;
const int LOADCELL_SCK_PIN = 3;

const int WAKE_SERIAL1 = 6;
const int WAKE_SERIAL2 = 7;

// scale definition
HX711 scale;

// stuff for I2C
const int SDA = 8;
const int SCL = 9;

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

bool scale_checked;
bool serial1_checked;
bool serial2_checked;

String uartLine = "";
String uartLine2 = "";
float filterBuffer[FILTER_LEN];
int filterIndex = 0;
bool filterFilled = false;
float filteredDelta = 0.0f;
float prevFiltered = 0.0f;
unsigned long startTime;

int prevZone = 0;
int alertSamplesRemaining = 0;

// timer stuff
bool timer_handler_cycle(__unused struct repeating_timer *t) {
  check_scale = true;
  check_serial1 = true;
  check_serial2 = true; 

  return true; // return true for timer to repeat
}

// implementation of a moving average filter
float movingAverage(float val) {
  filterBuffer[filterIndex++] = val;
  if (filterIndex >= FILTER_LEN) {
    filterIndex = 0;
    filterFilled = true;
  }
  int count = filterFilled ? FILTER_LEN : filterIndex;
  float sum = 0.0f;
  for (int i = 0; i < count; i++) {
    sum += filterBuffer[i];
  }
  return sum / count;
}

// processing of the uart stream
void processLine(const String &line, int i) {
  if (!isDigit(line[0])) return;
  
  int standardVal = 0;
  int deltaVal = 0;
  
  if (sscanf(line.c_str(), "%d %d", &standardVal, &deltaVal) == 2) {
    prevFiltered = filteredDelta;
    filteredDelta = movingAverage((float)deltaVal);
    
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

    
    /* code that can reassessed once the data is properly reading
    // Determine current zone
    int currentZone = 0;
    if (standardVal >= METHANOL_THRESHOLD) {
      currentZone = 2;
    } else if (standardVal >= ETHANOL_THRESHOLD) {
      currentZone = 1;
    } else {
      currentZone = 0;
    }

    // Trigger 5-sample alert when crossing into a higher zone
    if (currentZone > prevZone) {
      alertSamplesRemaining = ALERT_SAMPLE_COUNT;
    }

    
    // Print alert based on zone
    if (currentZone == 2) {
      if (alertSamplesRemaining > 0) {
        Serial.println("!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
        Serial.println("!!!      METHANOL DETECTED          !!!");
        Serial.println("!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
      } else {
        Serial.println(">>> METHANOL PRESENT <<<");
      }
    } else if (currentZone == 1) {
      if (alertSamplesRemaining > 0) {
        Serial.println("!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
        Serial.println("!!!      ETHANOL DETECTED           !!!");
        Serial.println("!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
      } else {
        Serial.println(">>> ETHANOL PRESENT <<<");
      }
    }

    if (alertSamplesRemaining > 0) {
      alertSamplesRemaining--;
    }
    

    prevZone = currentZone;
    */
  }
}

void processLine2(const String &line, int i) {
  if(!isDigit(line[0])) return;
  int standardValue = 0;
  int deltaValue = 0;

  if(sscanf(line.c_str(), "%d %d", &standardValue, &deltaValue) == 2){
    if(!i){
      data_serial1[0] = standardValue;
      data_serial1[1] = deltaValue; 
      serial1_checked = true;
      check_serial1 = false;
    }else{
      data_serial2[0] = standardValue;
      data_serial2[1] = deltaValue;
      serial2_checked = true;
      check_serial2 = false;
    }
  }
}

// function to process scale output
void scale_output(){
  data_scale = scale.get_units(10);
  scale_checked = true;
  check_scale = false;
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
  Wire.setSDA(SDA);
  Wire.setSCL(SCL);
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
    //Serial.print("in serial1\t");
    if (Serial1.available()){
      //String uartLine = ""; //added, we'll see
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
    //Serial.print("in serial2\t");
    if(Serial2.available()){
      //String uartLine = ""; //added, we'll see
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
    Wire.requestFrom(8,6); //put the address assigned on the slave device here followed by number of bytes of expected data

      if(Wire.available()){
        data_temp = Wire.read();
        check_temp = false;
        Serial.print("temp checked");
      }
  }

  ///////////////////////////////// scale stuff /////////////////////////////////
  //while(check_scale){
    //Serial.print("in scale\t");
    scale_output();
    check_scale = false;
    Serial.print("scale checked\n");
  //}
  
  ///////////////////////////////// output stuff /////////////////////////////////
  Serial.println("we're printing shi");
  unsigned long time = ((millis() - startTime) / 1000);
  
  Serial.printf("%ds\tSTD1=%d\tDELTA1=%d\tSTD2=%d\tDELTA2=%d\tMASS=%.2f\tTEMP=%.2f\n",time,data_serial1[0],data_serial1[1],data_serial2[0],data_serial2[1],data_scale,data_temp);
  
}

// void loop() {

//   /////////////////////////////////// Time stuff /////////////////////////////////
//   unsigned long time = ((millis() - startTime) / 1000);

//   /////////////////////////////////// serial1 output stuff /////////////////////////////////
//   digitalWrite(WAKE_SERIAL1, HIGH);
//   delay(1000);
//     if (Serial1.available()){
//       // block to read the serial input for serial1
//       char c = Serial1.read();
//       if (c == '\n') {
//         processLine(uartLine,0);
//         uartLine = "";
//       } else if (c != '\r') {
//         uartLine += c;
//       }
//     }
//   digitalWrite(WAKE_SERIAL1, LOW);

//   /////////////////////////////////// serial2 output stuff /////////////////////////////////
//   digitalWrite(WAKE_SERIAL2, HIGH);
//   delay(1000);
//     if(Serial2.available()){
//       // block to read the serial input for serial2
//       char c = Serial2.read();
//       if (c == '\n') {
//         processLine(uartLine,1);
//         uartLine = "";
//       } else if (c != '\r') {
//         uartLine += c;
//       }
//     }
//   digitalWrite(WAKE_SERIAL2, LOW);
  
//   /////////////////////////////////// scale output stuff /////////////////////////////////
//   scale_output();

//   ////////////////////////////////// print output ////////////////////////////////////
//   if(scale_checked && serial1_checked && serial2_checked){
//     output = time + "s" + data_serial1 + data_serial2 + data_scale;
//     Serial.print(output);
//     scale_checked = false;
//     serial1_checked = false;
//     serial2_checked = false;
//     data_serial1 = "";
//     data_serial2 = "";
//     data_scale = "";
//   }
// }

  // test output
  /*
  int i, j, k, l, m;
  i = 100;
  j = 225;
  k = 46;
  l = 97;
  m = 330;
  float n = 55.3;
  while(true){
    Serial.printf("%ds\tSTD1=%d\tDELTA1=%d\tSTD2=%d\tDELTA2=%d\tMASS=%.1f\t\n",(millis() - startTime) / 1000 ,j++,k++,l++,m++,n);
    n = n + 0.2;
    delay(3000);
  }
  */
