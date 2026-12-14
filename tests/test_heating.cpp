// Behaviour of the heating logic: zones, valves, pump and boiler. No board needed.
#include "fakes/Arduino.h"
#include "check.h"
void printTimeStamp() {}
#include "../heating_control/Devices.h"
#include "../heating_control/HeatingZone.h"
#include "../heating_control/HeatingSystem.h"

enum { BOILER = 16, PUMP = 17, MILL_V = 13, MILL_M = 23, ENGR_V = 12, ENGR_M = 22, DHW_V = 15, DHW_M = 27, DHW_T = 21 };

// The house: the sketch's wiring, with valves that take 10 s to move unless stuck.
struct House {
  HeatingSystem *sys;
  struct V { int out, sw; int moving = 0; bool stuck = false; };
  std::vector<V> valves{{MILL_V, MILL_M}, {ENGR_V, ENGR_M}, {DHW_V, DHW_M}};
  House() {
    fake::reset();
    sys = new HeatingSystem(BOILER, PUMP);
    sys->AddZone(new HeatingZone("Mill", new Valve(MILL_V, MILL_M, "V-M"), NULL));
    sys->AddZone(new HeatingZone("EngR", new Valve(ENGR_V, ENGR_M, "V-E"), NULL));
    sys->AddZone(new HeatingZone("DHW", new Valve(DHW_V, DHW_M, "V-D"), new Thermostat(DHW_T, "T-D")));
    run(10);
  }
  void run(int seconds) {
    while (seconds--) {
      fake::now += 1001;
      for (auto &v : valves) {
        bool wantOpen = fake::pins[v.out] == HIGH, isOpen = fake::pins[v.sw] == LOW;
        if (v.stuck || wantOpen == isOpen) v.moving = 0;
        else if (++v.moving >= 10) { fake::pins[v.sw] = wantOpen ? LOW : HIGH; v.moving = 0; }
      }
      sys->Update();
    }
  }
  void send(const char *zone, const char *msg) {
    std::string t = std::string("heating/") + zone, p = msg;
    sys->HandleMqtt((char *)t.c_str(), (byte *)p.c_str(), p.size());
  }
  void stick(int i, bool open) { valves[i].stuck = true; fake::pins[valves[i].sw] = open ? LOW : HIGH; }
  bool boiler() { return fake::pins[BOILER] == HIGH; }
  bool pump() { return fake::pins[PUMP] == HIGH; }
  bool mill() { return fake::pins[MILL_V] == HIGH; }
  bool engr() { return fake::pins[ENGR_V] == HIGH; }
  bool dhw() { return fake::pins[DHW_V] == HIGH; }
};

TEST("everything is off at start") { House h; CHECK(!h.boiler()); CHECK(!h.pump()); CHECK(!h.mill()); }

TEST("heat request: valve, then pump, then boiler") {
  House h; h.send("Mill", "on"); CHECK(h.mill()); CHECK(!h.pump());
  h.run(5); CHECK(!h.pump()); CHECK(!h.boiler());      // valve still moving
  int pumpAt = 0, boilerAt = 0;
  for (int s = 1; s <= 60; s++) { h.run(1); if (h.pump() && !pumpAt) pumpAt = s; if (h.boiler() && !boilerAt) boilerAt = s; CHECK(!h.boiler() || h.pump()); }
  CHECK(pumpAt > 0); CHECK(boilerAt >= pumpAt + 10);
  CHECK(fake::last("heating/Mill_pub") == "on"); CHECK(fake::last("heating/boiler_pub") == "on"); CHECK(fake::last("heating/pump_pub") == "on");
}
TEST("valve that never opens: no pump, no boiler") {
  House h; h.stick(0, false); h.send("Mill", "on"); h.run(300); CHECK(!h.pump()); CHECK(!h.boiler());
}
TEST("last zone off: boiler stops, water circulates for 30 min, then valve closes") {
  House h; h.send("Mill", "on"); h.run(60); CHECK(h.boiler());
  h.send("Mill", "off"); h.run(2); CHECK(!h.boiler()); CHECK(h.pump()); CHECK(h.mill());
  h.run(1700); CHECK(h.pump()); CHECK(h.mill());
  h.run(150); CHECK(!h.pump()); CHECK(!h.mill()); CHECK(!h.boiler());
}
TEST("heat wanted again during cool-down: carries on heating, past the 30 min") {
  House h; h.send("Mill", "on"); h.run(60); h.send("Mill", "off"); h.run(600);
  h.send("Mill", "on"); h.run(30); CHECK(h.boiler());
  h.run(3600); CHECK(h.boiler()); CHECK(h.mill()); CHECK(h.pump());
}
TEST("one of two zones off: closes straight away, the other keeps heating") {
  House h; h.send("Mill", "on"); h.send("EngR", "on"); h.run(60);
  h.send("Mill", "off"); CHECK(!h.mill()); h.run(60); CHECK(h.engr()); CHECK(h.boiler()); CHECK(h.pump());
}
TEST("off before the valve has opened: closes straight away") {
  House h; h.send("Mill", "on"); h.run(3); h.send("Mill", "off"); CHECK(!h.mill()); h.run(60); CHECK(!h.pump()); CHECK(!h.boiler());
}
TEST("inhibited zone ignores heat requests until uninhibited") {
  House h; h.send("Mill", "inhibit"); h.send("Mill", "on"); h.run(60); CHECK(!h.mill()); CHECK(!h.boiler());
  h.send("Mill", "uninhibit"); h.run(60); CHECK(!h.mill());
  h.send("Mill", "on"); h.run(60); CHECK(h.boiler());
}
TEST("inhibiting the last hot zone cools down first, then stays inhibited") {
  House h; h.send("Mill", "on"); h.run(60); h.send("Mill", "inhibit"); h.run(2); CHECK(!h.boiler()); CHECK(h.pump());
  h.run(1900); CHECK(!h.mill()); h.send("Mill", "on"); h.run(60); CHECK(!h.boiler());
}
TEST("hot water follows its own thermostat, without MQTT") {
  House h; fake::pins[DHW_T] = LOW; h.run(60); CHECK(h.dhw()); CHECK(h.boiler());
  CHECK(fake::last("heating/DHW_thermostat_pub") == "on");
  fake::pins[DHW_T] = HIGH; h.run(20); CHECK(!h.boiler()); CHECK(h.pump());
  h.run(1900); CHECK(!h.dhw()); CHECK(!h.pump());
}
TEST("hot water inhibited: thermostat is ignored") {
  House h; h.send("DHW", "inhibit"); fake::pins[DHW_T] = LOW; h.run(60); CHECK(!h.dhw()); CHECK(!h.boiler());
}
TEST("messages for other topics do nothing") { House h; h.send("Nowhere", "on"); h.run(60); CHECK(!h.boiler()); }

// ---- Safety rules ----
TEST("SAFETY: valve stops being open while heating: boiler must stop") {
  House h; h.send("Mill", "on"); h.run(60); CHECK(h.boiler());
  h.stick(0, false); h.run(60);
  CHECK(!h.pump()); CHECK(!h.boiler());
}
TEST("SAFETY: an empty message must not turn heating on") {
  House h; h.send("Mill", ""); h.run(60); CHECK(!h.mill()); CHECK(!h.boiler());
}
int main() { return runAll(); }
