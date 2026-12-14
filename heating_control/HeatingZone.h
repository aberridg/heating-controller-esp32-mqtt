#pragma once
#include "./ZoneStates.h"

// One heating zone: a valve and, for hot water, a thermostat.
// Messages and the thermostat only set what is wanted. ZoneStates.h decides what happens.
class HeatingZone
{
  private:
    String _name;
    Valve *_valve;
    Thermostat *_thermostat; // NULL: the zone is switched by MQTT
    ZoneState _state = ZoneState::off;
    bool _called = false;    // the last message was "on"
    bool _inhibited = false;
    bool _takesLeftover = false;
    elapsedMillis _sinceCalled;
    elapsedMillis _sinceStateChanged;
    String _published;       // last state sent, so that only changes are sent

    bool IsWanted() {
      if (_inhibited) return false;
      return _thermostat != NULL ? _thermostat->IsOn() : _called;
    }

    void Publish(const char *suffix, const char *text) {
      mqttClient.publish(String("heating/" + _name + suffix).c_str(), text, true);
    }

  public:
    HeatingZone(String name, Valve *valve, Thermostat *thermostat) {
      _name = name;
      _valve = valve;
      _thermostat = thermostat;
    }

    // Heat left in the boiler when it stops goes here, also when inhibited: the boiler stays off.
    void TakeLeftoverHeat() { _takesLeftover = true; }

    // ---- What is wanted ----
    void On() {
      if (_inhibited) return;
      _called = true;
      _sinceCalled = 0;
    }
    void Off()       { _called = false; }
    void Inhibit()   { _inhibited = true; _called = false; }
    void Uninhibit() { _inhibited = false; }

    // ---- Once a second: read the switches, then decide ----
    void ReadSwitches() {
      _valve->Read();
      if (_thermostat != NULL && _thermostat->Read()) PublishThermostat();
      // Home Assistant repeats "on" all the time. If that stops, don't heat for ever.
      if (_called && _sinceCalled > COMMAND_TIMEOUT * 1000) _called = false;
    }

    void Decide(bool otherOpen, bool otherHeating, bool leftover) {
      ZoneFacts facts;
      facts.wanted = IsWanted();
      facts.valveOpen = _valve->IsValveOpen();
      facts.valveClosed = _valve->IsClosed();
      facts.otherOpen = otherOpen;
      facts.otherHeating = otherHeating;
      facts.takesLeftover = _takesLeftover;
      facts.leftover = leftover;
      facts.timeUp = _sinceStateChanged > (_state == ZoneState::takingLeftover ? LEFTOVER_TIME * 1000 : VALVE_TIME);

      ZoneState next = NextZoneState(_state, facts);
      if (next == _state) return;
      Serial.println("Zone " + _name + ": " + ZoneStateName(next));
      _state = next;
      _sinceStateChanged = 0;
      if (ValvePowered(_state)) _valve->On(); else _valve->Off();
    }

    // ---- What the others need to know ----
    // Only with the valve really open: if it shuts or fails, the pump stops, so the boiler must too.
    bool IsHeating() { return _state == ZoneState::heating && _valve->IsValveOpen(); }
    bool IsOpen()    { return _valve->IsValveOpen(); }
    bool IsTakingLeftover() { return _state == ZoneState::takingLeftover; }
    bool IsPumpRequired() { return _valve->LetsWaterThrough(); }

    // ---- Reporting ----
    void PublishThermostat() {
      if (_thermostat != NULL) Publish("_thermostat_pub", _thermostat->IsOn() ? "on" : "off");
    }

    // What the zone is really doing; "heating/Mill_pub" only repeats the last message.
    void PublishState(bool always) {
      String text = _valve->FailedClosed() ? "valve stuck closed" : _valve->FailedOpen() ? "valve stuck open" : ZoneStateName(_state);
      if (!always && strcmp(text.c_str(), _published.c_str()) == 0) return;
      _published = text;
      Publish("_state", text.c_str());
    }

    Valve *getValve() { return _valve; }
    Thermostat *getThermostat() { return _thermostat; }
    String getName() { return _name; }
};
