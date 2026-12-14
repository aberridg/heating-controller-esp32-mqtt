// Just enough of Arduino, on a PC, to run the heating logic with a pretend clock and pins.
#pragma once
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>

#define HIGH 1
#define LOW 0
#define OUTPUT 1
#define INPUT_PULLUP 2
typedef uint8_t byte;

namespace fake {
inline unsigned long now = 0;
inline std::map<int, int> pins;                                    // what each pin reads or drives
inline std::vector<std::pair<std::string, std::string>> published; // every MQTT message sent
inline void reset() { now = 0; pins.clear(); published.clear(); }
inline std::string last(const std::string &topic) {
  for (auto i = published.rbegin(); i != published.rend(); ++i) if (i->first == topic) return i->second;
  return "";
}
}

inline unsigned long millis() { return fake::now; }
// An input with nothing connected reads HIGH because of its pull-up, like the real board.
inline void pinMode(int pin, int mode) { if (mode == INPUT_PULLUP && !fake::pins.count(pin)) fake::pins[pin] = HIGH; }
inline void digitalWrite(int pin, int v) { fake::pins[pin] = v; }
inline int digitalRead(int pin) { return fake::pins.count(pin) ? fake::pins[pin] : HIGH; }

class String {
  std::string s;
public:
  String() {}
  String(const char *c) : s(c) {}
  String(const std::string &c) : s(c) {}
  explicit String(int v) : s(std::to_string(v)) {}
  const char *c_str() const { return s.c_str(); }
  String &operator+=(const String &o) { s += o.s; return *this; }
  friend String operator+(const String &a, const String &b) { return String(a.s + b.s); }
};

struct FakeSerial {
  template <class T> void print(const T &) {}
  template <class T> void println(const T &) {}
};
inline FakeSerial Serial;

class elapsedMillis {
  unsigned long start;
public:
  elapsedMillis() : start(millis()) {}
  elapsedMillis(unsigned long v) : start(millis() - v) {}
  operator unsigned long() const { return millis() - start; }
  elapsedMillis &operator=(unsigned long v) { start = millis() - v; return *this; }
};

template <class T> class LinkedList {
  std::vector<T> v;
public:
  int size() { return (int)v.size(); }
  void add(T t) { v.push_back(t); }
  T get(int i) { return v[i]; }
};

struct FakeDisplay { void display() {} void clear() {} void drawString(int, int, const String &) {} };
inline FakeDisplay display;

struct FakeMqtt {
  // The real library reuses the incoming message's memory when it publishes, so the fake does too.
  std::string *incoming[2] = {nullptr, nullptr};
  bool publish(const char *t, const char *p, bool = false) {
    fake::published.push_back({t, p});
    for (auto *m : incoming) if (m) for (char &c : *m) c = '#';
    return true;
  }
  bool subscribe(const char *) { return true; }
};
inline FakeMqtt mqttClient;
