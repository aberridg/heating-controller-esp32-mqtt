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
    HeatingZone *dhw = new HeatingZone("DHW", new Valve(DHW_V, DHW_M, "V-D"), new Thermostat(DHW_T, "T-D"));
    sys->AddZone(dhw); dhw->TakeLeftoverHeat();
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
    mqttClient.incoming[0] = &t; mqttClient.incoming[1] = &p;
    sys->HandleMqtt((char *)t.c_str(), (byte *)p.c_str(), p.size());
    mqttClient.incoming[0] = mqttClient.incoming[1] = nullptr;
  }
  // As in real life: Home Assistant repeats every command every 10 s.
  void repeat(int seconds, std::vector<std::pair<const char *, const char *>> commands) {
    for (int s = 0; s < seconds; s += 10) { for (auto &c : commands) send(c.first, c.second); run(10); }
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
TEST("last room off: boiler stops, its heat goes into the hot water, then all is off") {
  House h; h.send("Mill", "on"); h.run(60); CHECK(h.boiler()); CHECK(!h.dhw());
  h.send("Mill", "off"); h.run(2); CHECK(!h.boiler()); CHECK(h.pump()); CHECK(h.dhw());
  for (int s = 0; s < 35; s++) { h.run(1); CHECK(h.pump()); CHECK(!h.boiler()); } // never a gap in the flow
  CHECK(!h.mill()); CHECK(h.dhw());
  h.run(LEFTOVER_TIME - 100); CHECK(h.pump()); CHECK(h.dhw());
  h.run(150); CHECK(!h.pump()); CHECK(!h.dhw()); CHECK(!h.boiler());
  h.run(3600); CHECK(!h.pump()); CHECK(!h.dhw()); // once only
}
TEST("hot water valve won't open: the room still closes soon, and the pump stops") {
  House h; h.stick(2, false); h.send("Mill", "on"); h.run(60); h.send("Mill", "off"); h.run(60); CHECK(!h.mill()); CHECK(!h.pump());
}
TEST("room off before the boiler started: no heat to send anywhere") {
  House h; h.send("Mill", "on"); h.run(20); CHECK(h.pump()); CHECK(!h.boiler()); h.send("Mill", "off"); h.run(5); CHECK(!h.dhw()); h.run(60); CHECK(!h.pump()); CHECK(!h.dhw());
}
TEST("heat wanted again while the hot water takes the leftovers: heats on, hot water closes") {
  House h; h.send("Mill", "on"); h.run(60); h.send("Mill", "off"); h.run(120); CHECK(h.dhw());
  h.send("Mill", "on"); h.run(60); CHECK(h.boiler()); CHECK(!h.dhw());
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
TEST("inhibiting the last hot room: its heat goes to the hot water, then it stays inhibited") {
  House h; h.send("Mill", "on"); h.run(60); h.send("Mill", "inhibit"); h.run(40); CHECK(!h.boiler()); CHECK(h.pump()); CHECK(!h.mill()); CHECK(h.dhw());
  h.run(LEFTOVER_TIME + 100); CHECK(!h.pump()); h.send("Mill", "on"); h.run(60); CHECK(!h.mill()); CHECK(!h.boiler());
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
  CHECK(!h.boiler()); CHECK(h.dhw()); // the pump may only run to send the leftover heat to the hot water
  h.run(LEFTOVER_TIME + 100); CHECK(!h.pump()); CHECK(!h.dhw()); CHECK(!h.boiler());
}
TEST("SAFETY: an empty message must not turn heating on") {
  House h; h.send("Mill", ""); h.run(60); CHECK(!h.mill()); CHECK(!h.boiler());
}
// ---- Faults found 2026-12-14: each of these failed with the old state machine ----
TEST("repeated 'off' messages don't cut the leftover heat short") {
  House h; h.repeat(60, {{"Mill", "on"}}); CHECK(h.boiler()); h.repeat(200, {{"Mill", "off"}}); CHECK(h.pump()); CHECK(h.dhw()); CHECK(!h.mill());
}
TEST("leftover heat also goes to the hot water at night, when that is inhibited") {
  House h; h.send("DHW", "inhibit"); h.send("Mill", "on"); h.run(60); CHECK(h.boiler()); h.send("Mill", "off"); h.run(60);
  CHECK(h.pump()); CHECK(h.dhw()); CHECK(!h.boiler()); h.run(LEFTOVER_TIME + 100); CHECK(!h.dhw()); CHECK(!h.pump());
}
TEST("hot water up to temperature while a room heats: cylinder valve closes"){
  House h; fake::pins[DHW_T]=LOW; h.send("Mill","on"); h.run(60); CHECK(h.dhw()); fake::pins[DHW_T]=HIGH; h.run(60); CHECK(h.boiler()); CHECK(!h.dhw());
}
TEST("hot water up to temperature as the last zone: keeps its own leftovers, boiler off") {
  House h; fake::pins[DHW_T] = LOW; h.run(60); CHECK(h.boiler()); fake::pins[DHW_T] = HIGH; h.run(30); CHECK(!h.boiler()); CHECK(h.dhw()); CHECK(h.pump());
  h.run(LEFTOVER_TIME + 100); CHECK(!h.dhw()); CHECK(!h.pump());
}
TEST("thermostat satisfied before valve opened: valve closes"){
  House h; h.stick(2,false); fake::pins[DHW_T]=LOW; h.run(60); CHECK(h.dhw()); fake::pins[DHW_T]=HIGH; h.run(60); CHECK(!h.dhw());
}
TEST("on while being inhibited stays inhibited"){
  House h; h.send("Mill","on"); h.run(60); h.send("Mill","inhibit"); h.run(5); h.send("Mill","on"); h.run(60); CHECK(!h.boiler());
}
TEST("off does not lift an inhibit"){
  House h; h.send("Mill","inhibit"); h.run(5); h.send("Mill","off"); h.run(60); h.send("Mill","on"); h.run(60); CHECK(!h.boiler());
}
TEST("uninhibit straight after inhibit works"){
  House h; h.send("Mill","on"); h.run(60); h.send("Mill","inhibit"); h.run(5); h.send("Mill","uninhibit"); h.run(2000); h.send("Mill","on"); h.run(60); CHECK(h.boiler());
}
TEST("commands stop arriving (Node-RED dead, broker fine): heating does not run for 12 h"){
  House h; h.repeat(60,{{"Mill","on"}}); h.run(12*3600); CHECK(!h.boiler());
}

// ---- The finer points of the table ----
TEST("valve trouble while heating is not reported as heating") {
  House h; h.send("Mill", "on"); h.run(60); h.stick(0, false); h.run(8); CHECK(fake::last("heating/Mill_state") == "valve stuck closed");
  ZoneFacts facts = {}; facts.wanted = true; // valveOpen is false
  CHECK(NextZoneState(ZoneState::heating, facts) == ZoneState::opening);
}
TEST("a room hands over as soon as the hot water valve is open") {
  House h; h.send("Mill", "on"); h.run(60); h.send("Mill", "off"); h.run(20); CHECK(!h.mill()); CHECK(h.dhw()); CHECK(h.pump());
}
TEST("heat wanted again while handing over: the room's valve stays open") {
  House h; h.send("Mill", "on"); h.run(60); h.send("Mill", "off"); h.run(3); h.send("Mill", "on");
  for (int s = 0; s < 30; s++) { CHECK(h.mill()); h.run(1); }
  CHECK(h.boiler()); CHECK(!h.dhw() || !h.boiler());
}
TEST("hot water as the last zone keeps its valve open for the leftovers, without a gap") {
  House h; fake::pins[DHW_T] = LOW; h.run(60); fake::pins[DHW_T] = HIGH;
  for (int s = 0; s < 120; s++) { h.run(1); CHECK(h.dhw()); CHECK(h.pump()); }
  CHECK(fake::last("heating/DHW_state") == "taking leftover heat");
}
TEST("hot water wanted while it takes leftovers: the boiler starts again") {
  House h; h.send("Mill", "on"); h.run(60); h.send("Mill", "off"); h.run(60); CHECK(!h.boiler());
  fake::pins[DHW_T] = LOW; h.run(10); CHECK(h.boiler()); CHECK(h.dhw());
}
TEST("a valve stuck open can still be used to heat") {
  House h; h.send("Mill", "on"); h.run(60); h.stick(0, true); h.send("Mill", "off"); h.run(LEFTOVER_TIME + 100); CHECK(!h.mill()); CHECK(!h.pump());
  h.send("Mill", "on"); h.run(30); CHECK(h.mill()); CHECK(h.boiler());
}
TEST("last room goes off just after hot water: its valve opens again for the leftovers") {
  House h; fake::pins[DHW_T] = LOW; h.send("Mill", "on"); h.run(60); fake::pins[DHW_T] = HIGH;
  while (h.dhw()) h.run(1);
  h.send("Mill", "off"); h.run(2); CHECK(h.dhw()); CHECK(h.pump()); CHECK(!h.boiler());
}

// ---- Reporting ----
TEST("reports what a zone is really doing, and only when it changes") {
  House h; h.send("Mill", "on"); CHECK(fake::last("heating/Mill_state") != "heating"); h.run(60);
  CHECK(fake::last("heating/Mill_state") == "heating");
  size_t sent = fake::published.size(); h.run(600); CHECK(fake::published.size() == sent);
  h.send("Mill", "off"); h.run(2); CHECK(fake::last("heating/Mill_state") == "handing over");
  h.run(60); CHECK(fake::last("heating/Mill_state") == "off"); CHECK(fake::last("heating/DHW_state") == "taking leftover heat");
  h.run(1900); CHECK(fake::last("heating/Mill_state") == "off"); CHECK(fake::last("heating/pump_pub") == "off");
}
TEST("reports a stuck valve") {
  House h; h.stick(0, false); h.send("Mill", "on"); h.run(60); CHECK(fake::last("heating/Mill_state") == "valve stuck closed");
}
TEST("after a (re)connection everything is sent again") {
  House h; fake::published.clear(); h.sys->SubscribeToAllTopics();
  for (const char *t : {"heating/boiler_pub", "heating/pump_pub", "heating/DHW_thermostat_pub"}) CHECK(fake::last(t) == "off");
  CHECK(fake::last("heating/Mill_state") == "off");
}

// ---- Anything can happen: 300 houses, half a day each, with random messages and valve faults ----
TEST("SAFETY: rules hold whatever happens") {
  unsigned seed = 1; auto dice = [&](int n) { seed = seed * 1103515245u + 12345u; return (int)((seed >> 16) % n); };
  const char *zones[] = {"Mill", "EngR", "DHW"}, *msgs[] = {"on", "on", "off", "off", "inhibit", "uninhibit", "", "rubbish"};
  for (int n = 0; n < 300 && !failures; n++) {
    House h; int shut = 0, dry = 0, pumpFor = 0, unwanted[3] = {}; bool inhibited[3] = {}, called[3] = {};
    for (int s = 0; s < 43200 && !failures; s++) {
      if (!dice(400)) {
        int z = dice(3), m = dice(8); h.send(zones[z], msgs[m]);
        if (m < 2 && !inhibited[z]) called[z] = true;
        if (m == 2 || m == 3 || m == 4) called[z] = false;
        if (m == 4) inhibited[z] = true;
        if (m == 5) inhibited[z] = false;
      }
      if (!dice(900)) fake::pins[DHW_T] = dice(2);
      if (!dice(3000)) h.stick(dice(3), dice(2));
      if (!dice(1500)) h.valves[dice(3)].stuck = false;
      bool boilerWas = h.boiler();
      h.run(1);
      bool open = false; for (auto &v : h.valves) open |= fake::pins[v.out] == HIGH && fake::pins[v.sw] == LOW;
      pumpFor = h.pump() ? pumpFor + 1 : 0;
      CHECK(!h.boiler() || h.pump());                              // never the boiler without the pump
      CHECK(!(h.boiler() && !boilerWas) || pumpFor > 10);          // pump first
      shut = h.boiler() && !open ? shut + 1 : 0; CHECK(shut <= 6); // never heat with every valve shut
      dry = h.pump() && !open ? dry + 1 : 0; CHECK(dry <= 40);     // nor pump
      int pins[] = {MILL_V, ENGR_V, DHW_V};
      for (int z = 0; z < 3; z++) { // a zone that doesn't want heat closes soon; hot water only has to while the boiler is on
        bool wanted = !inhibited[z] && (z == 2 ? fake::pins[DHW_T] == LOW : called[z]);
        bool mayBeOpen = wanted || (z == 2 && !h.boiler());
        unwanted[z] = !mayBeOpen && fake::pins[pins[z]] == HIGH ? unwanted[z] + 1 : 0; CHECK(unwanted[z] <= 40);
      }
    }
  }
}
int main() { return runAll(); }
