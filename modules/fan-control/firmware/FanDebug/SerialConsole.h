#pragma once
#include "FanDriver.h"
#include "FanController.h"

class SerialConsole {
 public:
  SerialConsole(FanDriver& fan, FanController& controller)
      : fan_(fan), controller_(controller) {}
  void begin();
  void poll();

 private:
  void consume(char ch);
  void finishInput();
  void apply(int percent);
  void report(ControlResult result);
  void printStatus() const;
  void printHelp() const;
  FanDriver& fan_;
  FanController& controller_;
  char inputType_ = 'p';
  bool collecting_ = false;
  bool invalid_ = false;
  uint8_t digits_ = 0;
  int value_ = 0;
  unsigned long lastInputMs_ = 0;
};
