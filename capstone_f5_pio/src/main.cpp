#include <Arduino.h>


// put function declarations here:
int myFunction(int, int);

void setup() {
  // put your setup code here, to run once:
  int result = myFunction(2, 3);

  pinMode(PIN_LED, OUTPUT);
}

void loop() {
  // put your main code here, to run repeatedly:
  Serial.print("test\n");

  digitalWrite(PIN_LED, true);

  sleep_ms(250);
  
  digitalWrite(PIN_LED, false);

  sleep_ms(250);
}

// put function definitions here:
int myFunction(int x, int y) {
  return x + y;
}