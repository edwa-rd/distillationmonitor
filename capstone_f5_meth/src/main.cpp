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

#define MTCH_BAUD 38400
#define FILTER_LEN 10
#define PLOT_CENTER 500


String uartLine = "";
float filterBuffer[FILTER_LEN];
int filterIndex = 0;
bool filterFilled = false;
float filteredDelta = 0.0f;
float prevFiltered = 0.0f;
unsigned long startTime;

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

  // Skip non-numeric lines
  if (!isDigit(line[0])) return;

  int standardVal = 0;
  int deltaVal = 0;

  if (sscanf(line.c_str(), "%d %d", &standardVal, &deltaVal) == 2) {

    prevFiltered = filteredDelta;
    filteredDelta = movingAverage((float)deltaVal);
    float slope = filteredDelta - prevFiltered;

    unsigned long elapsed = (millis() - startTime) / 1000;

    // Offset values for plotting
    int standardPlot = PLOT_CENTER + deltaVal;   // centered using reference
    float deltaPlot = PLOT_CENTER + filteredDelta;

    // ===== Serial Monitor output (readable text) =====
    Serial.print(elapsed);
    Serial.print("s\tSTD=");
    Serial.print(standardVal);
    Serial.print("\tDELTA=");
    Serial.print(deltaVal);
    Serial.print("\tFILT=");
    Serial.print(filteredDelta, 2);
    Serial.print("\tSLOPE=");
    Serial.println(slope, 4);

    // ===== Serial Plotter output =====
    // Each value gets its own graph line
    Serial.print("STD_PLOT:");
    Serial.print(standardPlot);
    Serial.print("\tDELTA_PLOT:");
    Serial.println(deltaPlot);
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
  
  Serial.println("Time\tSTD\tDELTA\tFILT\tSLOPE");
  Serial.println("------------------------------------------------");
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