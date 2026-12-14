#pragma once
#define VALVE_TIME             30000L    // 30 seconds to open/close a valve (on the safe site; takes typically 10 seconds)
#define PUMP_LEAD_TIME         10000L   // The pump runs this long (ms) before the boiler may start
#define LEFTOVER_TIME          900L     // When the boiler stops, pump its heat into the hot water for this long (s): an old, heavy boiler
#define COMMAND_TIMEOUT        12000L   // A zone's "on" is forgotten if it isn't repeated within this time (s): 3 h 20 min
#define SWITCH_READINGS        5        // A switch must give the same new reading this many times in a row (one a second)

elapsedMillis sincePrintOLED;
bool flushed = false;
int displayRow = 0;
void flushDisplay() {
  display.display(); // display whatever is in the buffer
  flushed = true;
}
void clearDisplay() {
  display.clear(); // clear the display
  //display.setCursor(0,0);
  displayRow = 0;
}
void printOLED(String toDisplay) {
  display.drawString(0, displayRow * 10, toDisplay);
  flushed = false;
  displayRow ++;
  if (displayRow > 6) {
    flushDisplay();
    clearDisplay();
  }
  sincePrintOLED = 0;
}



// Helper classes for IO devices
extern void printTimeStamp(); // defined in main ino file

// IODevice: base class for all IO devices; needs specialization
class IODevice {
    //vars
  protected:
    bool _IsOn;
    int _Pin;
    String _Name;

    //constructor
  public:
    IODevice(int pin, String name)   {
      _IsOn = false;
      _Pin = pin;
      _Name = name;
    }
    //methods
    virtual bool IsOn() = 0; // abstract
    virtual bool IsOff() {   // default for all
      return !IsOn();
    }

    String Name() {
      return _Name;
    }

    void DebugPrintState()   {
      clearDisplay();
      printTimeStamp();
      printOLED(PrintState()); 
    }

    String PrintState() {
      String ret = _Name + ":" + String(_Pin);
      if (_IsOn)
        ret += ("=1");
      else
        ret += ("=0");
      return ret;
    }
};

// Switch: reads a digital input. Closed contact = on.
class Switch : public IODevice
{
  private:
    int _Counter = 0; // used to prevent reading intermittent switching (dender)

  public:
    Switch(int pin, String name) : IODevice(pin, name)   {
      pinMode(_Pin, INPUT_PULLUP);
    }

    // Call once a second, and only from one place. True if the switch has changed.
    bool Read() {
      bool closed = digitalRead(_Pin) == LOW;
      if (closed == _IsOn) {
        _Counter = 0;
        return false;
      }
      if (++_Counter < SWITCH_READINGS) return false;
      _IsOn = closed;
      _Counter = 0;
      DebugPrintState();
      return true;
    }

    bool IsOn() {
      return _IsOn;
    }
};

class Thermostat : public Switch
{
    // A Thermostat is a Switch that we can read - just like any other
    //constructor
  public:
    Thermostat(int pin, String name) : Switch(pin, name)   {
    }

};

// Manipulator: the most basic working device on a digital output
class Manipulator : public IODevice
{
    //vars
  protected:
    elapsedMillis _sinceStateChanged = 0;
    //constructor
  public:
    Manipulator(int pin, String name)  : IODevice(pin, name)   {
      pinMode(_Pin, OUTPUT);
      digitalWrite(_Pin, LOW);
    }
    //methods
    void On()    {
      if (_IsOn == false)
      {
        _IsOn = true;
        digitalWrite(_Pin, HIGH);
        _sinceStateChanged = 0;
        onSwitch();
      }
    }

    void Off()   {
      if (_IsOn == true)
      {
        _IsOn = false;
        digitalWrite(_Pin, LOW);
        _sinceStateChanged = 0;
        onSwitch();
      }
    }

    elapsedMillis GetSinceStateChanged() {
      return _sinceStateChanged;
    }

    virtual void onSwitch() {  // trigger for child claases; change in on/off state
      DebugPrintState();
    }

    virtual bool IsOn()   {
      return _IsOn;
    }

    virtual bool IsOff() {
      return !_IsOn;
    }
};

// Valve: controls a valve on a digital output via a relay.
// These valves have microswitches to detect when they are open.
// Nothing is remembered: where the valve is follows from its power, its switch and the time since it was switched.
class Valve : public Manipulator
{
  private:
    Switch *microswitch;

    bool HadTimeToMove() {
      return _sinceStateChanged > VALVE_TIME;
    }

  public:
    Valve(int pin, int microswitchPin, String name) : Manipulator(pin, name)   {
      microswitch = new Switch(microswitchPin, "MS." + name);
    }

    // Call once a second
    void Read() {
      microswitch->Read();
    }

    bool IsValveOpen()  { return IsOn() && microswitch->IsOn(); } // meant to be open, and it is
    bool IsClosed()     { return IsOff() && microswitch->IsOff(); }
    bool FailedClosed() { return IsOn() && microswitch->IsOff() && HadTimeToMove(); }
    bool FailedOpen()   { return IsOff() && microswitch->IsOn() && HadTimeToMove(); }

    // Open, or still on its way to closing
    bool LetsWaterThrough() { return microswitch->IsOn() && !FailedOpen(); }
};

// LED; besides on/off it offers a method to alternate the LED (1Hz)
// just call Alternate() from the loop() to activate alternation
class LED : public Manipulator
{
  private:
    long counter;

    //constructor
  public:
    LED(int pin, String name) : Manipulator(pin, name)   {
      counter = 0;
    }

    virtual void onSwitch() {  // change in on/off state
      // surpress printing debug output for LEDs
    }

    void Alternate() {
        counter = 0;
        if (IsOn())
          Off();
        else
          On();      
    }
};
