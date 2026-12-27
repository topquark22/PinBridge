#pragma once

#include <stddef.h>
#include <stdint.h>

enum : uint8_t {
  LOW = 0, HIGH = 1, INPUT = 0, OUTPUT = 1, INPUT_PULLUP = 2,
  LED_BUILTIN = 13, A0 = 14, A1, A2, A3, A4, A5, A6, A7
};
constexpr uint8_t SERIAL_8N1 = 6;

void pinMode(uint8_t pin, uint8_t mode);
void digitalWrite(uint8_t pin, uint8_t value);
int digitalRead(uint8_t pin);
int analogRead(uint8_t pin);
void analogWrite(uint8_t pin, int duty);
unsigned long millis();

struct HardwareSerial {
  unsigned long baud = 0;
  int capacity = 0;
  uint8_t last = 0;
  void begin(unsigned long rate, uint8_t = SERIAL_8N1) { baud = rate; }
  void end() { baud = 0; }
  int read() { return -1; }
  int availableForWrite() { return capacity; }
  size_t write(uint8_t b) {
    if (!capacity) return 0;
    --capacity;
    last = b;
    return 1;
  }
};

extern HardwareSerial Serial;
