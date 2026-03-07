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

#define MTCH_BAUD          38400
#define FILTER_LEN         10
#define ALERT_SAMPLE_COUNT 5

#define BASELINE           600
#define ETHANOL_THRESHOLD  700
#define METHANOL_THRESHOLD 800

String uartLine = "";
float filterBuffer[FILTER_LEN];
int filterIndex = 0;
bool filterFilled = false;
float filteredDelta = 0.0f;
float prevFiltered = 0.0f;
unsigned long startTime;

int prevZone = 0;
int alertSamplesRemaining = 0;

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

void processLine(const String &line) {
  if (!isDigit(line[0])) return;

  int standardVal = 0;
  int deltaVal = 0;

  if (sscanf(line.c_str(), "%d %d", &standardVal, &deltaVal) == 2) {
    prevFiltered = filteredDelta;
    filteredDelta = movingAverage((float)deltaVal);
    unsigned long elapsed = (millis() - startTime) / 1000;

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
    Serial.print(elapsed);
    Serial.print("s\tSTD=");
    Serial.print(standardVal);
    Serial.print("\tDELTA=");
    Serial.println(deltaVal);
  }
}

void setup() {
  Serial.begin(38400);
  delay(150);
  startTime = millis();
  Serial.println("========================================");
  Serial.println("MTCH9010 + Pico - Methanol Detection");
  Serial.println("========================================\n");
  Serial1.begin(MTCH_BAUD);
  Serial.println("Time\tSTD\tDELTA");
  Serial.println("------------------------");
}

void loop() {
  while (Serial1.available()) {
    char c = Serial1.read();
    if (c == '\n') {
      processLine(uartLine);
      uartLine = "";
    } else if (c != '\r') {
      uartLine += c;
    }
  }
}
