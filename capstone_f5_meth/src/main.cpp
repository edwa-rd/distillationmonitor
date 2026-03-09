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

#define MTCH_BAUD          38400
#define FILTER_LEN         10
#define ALERT_SAMPLE_COUNT 5

#define BASELINE           600
#define ETHANOL_THRESHOLD  700
#define METHANOL_THRESHOLD 800

// stuff for the loadcell to work
const int LOADCELL_DOUT_PIN = 2;
const int LOADCELL_SCK_PIN = 3;

HX711 scale;

// stuff for the uart reader to work
String uartLine = "";
float filterBuffer[FILTER_LEN];
int filterIndex = 0;
bool filterFilled = false;
float filteredDelta = 0.0f;
float prevFiltered = 0.0f;
unsigned long startTime;

int prevZone = 0;
int alertSamplesRemaining = 0;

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
    //unsigned long elapsed = (millis() - startTime) / 1000;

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

    // Serial Monitor output
    Serial.printf("\tSTD%d=%d\tDELTA%d=%d",(i) ? 1:2, standardVal, (i) ? 1:2, deltaVal);
    //Serial.print(standardVal);
    //Serial.printf("\tDELTA%d=%d");
    //Serial.println(deltaVal);
  }
}

void scale_output(){
  Serial.printf("\tMASS= %.1f\n", scale.get_units(10));
}

void setup() {
  Serial.begin(38400);
  delay(3000);

  // setup for the scale
  Serial.println("Scale Initialization");
  scale.begin(LOADCELL_DOUT_PIN, LOADCELL_SCK_PIN); // initialize the pins that will be used for both data and clock communications
  scale.set_scale(1035.f); // sets the scale calibration taken from a known weight
  scale.tare(); // resets the scale to 0
  Serial.println("Scale Initialized");

  // setup for the output serial stream
  startTime = millis();
  Serial.println("========================================");
  Serial.println("MTCH9010 + Pico - Methanol Detection");
  Serial.println("========================================\n");
  Serial1.begin(MTCH_BAUD);
  Serial2.begin(MTCH_BAUD); // added 
  Serial.println("Time\tSTD1\tDELTA1\tSTD2\tDELTA2\tMASS"); // added additional headings for the new data
  Serial.println("--------------------------------------------");
}

void loop() {
  // need to do some testing to see if this even works like i want it to once i have something on the serial port.
  while (Serial1.available() || Serial2.available()) {
    Serial.print((millis() - startTime) / 1000); // prints the time elapsed since start
    Serial.print("s");

    if (Serial1.available()){
      // block to read the serial input for serial1
      char c = Serial1.read();
      if (c == '\n') {
        processLine(uartLine,0);
        uartLine = "";
      } else if (c != '\r') {
        uartLine += c;
      }
    }else {
      Serial.printf("\tSTD1=%d\tDELTA1=%d",0,0);
    }

    if (Serial2.available()){
      // block to read the serial input for serial2
      char c = Serial2.read();
      if (c == '\n') {
        processLine(uartLine,1);
        uartLine = "";
      } else if (c != '\r') {
        uartLine += c;
      }
    }else {
      Serial.printf("\tSTD2=%d\tDELTA2=%d",0,0);
    }

    if (scale.is_ready()){  
      // block to read the scale value
      scale_output(); // may have to be moved for better alignment... need to run it with a serial port
    }else {
      Serial.printf("\t%d\n",0);
    }
  }

  // test output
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
}
  
