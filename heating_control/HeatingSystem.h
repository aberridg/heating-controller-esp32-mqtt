#pragma once

// All zones, with the pump and boiler they share. Pump and boiler have no states of their own:
// every second they follow from the valves.
class HeatingSystem
{
  private:
    LinkedList<HeatingZone*> _zones = LinkedList<HeatingZone*>();
    Manipulator   *_boiler;
    Manipulator   *_pump;
    elapsedMillis _sincePumpStarted;
    bool _leftover = false; // the boiler has stopped and its heat has not been sent anywhere yet

    bool Any(bool (HeatingZone::*is)(), HeatingZone *except = NULL) {
      for (int i = 0; i < _zones.size(); i++) {
        HeatingZone *zone = _zones.get(i);
        if (zone != except && (zone->*is)()) return true;
      }
      return false;
    }

    void Decide(HeatingZone *zone) {
      zone->Decide(Any(&HeatingZone::IsOpen, zone), Any(&HeatingZone::IsHeating, zone), _leftover);
    }

    void Set(Manipulator *device, const char *topic, bool on) {
      if (device->IsOn() == on) return;
      if (on) device->On(); else device->Off();
      mqttClient.publish(topic, on ? "on" : "off", true);
    }

    // The whole message must match: an empty one (a cleared retained message) is not "on".
    static bool IsMessage(const byte* payload, unsigned int length, const char* text) {
      return length == strlen(text) && !strncmp((const char *)payload, text, length);
    }

  public:
    HeatingSystem(int boilerPin, int pumpPin) {
      _boiler = new Manipulator(boilerPin, "Boiler");
      _pump = new Manipulator(pumpPin, "Pump");
    }

    String PrintState() {
      String disp = _boiler->PrintState() + ";" + _pump->PrintState() + "\n";
      for (int i = 0; i < _zones.size(); i++) {
        HeatingZone *zone = _zones.get(i);
        disp += zone->getName() + ": " + zone->getValve()->PrintState() + ";";
        if (zone->getThermostat() != NULL) disp += zone->getThermostat()->PrintState();
        disp += "\n";
      }
      return disp;
    }

    void AddZone(HeatingZone *zone) {
      _zones.add(zone);
    }

    // After every (re)connection: subscribe, and send how things are, so nothing in Home Assistant is stale.
    void SubscribeToAllTopics() {
      for (int i = 0; i < _zones.size(); i++) {
        HeatingZone *zone = _zones.get(i);
        mqttClient.subscribe(String("heating/" + zone->getName()).c_str());
        zone->PublishThermostat();
        zone->PublishState(true);
      }
      mqttClient.publish("heating/boiler_pub", _boiler->IsOn() ? "on" : "off", true);
      mqttClient.publish("heating/pump_pub", _pump->IsOn() ? "on" : "off", true);
    }

    // Once a second
    void Update() {
      for (int i = 0; i < _zones.size(); i++) _zones.get(i)->ReadSwitches();
      for (int i = 0; i < _zones.size(); i++) Decide(_zones.get(i));

      bool pump = Any(&HeatingZone::IsPumpRequired); // only if at least one valve lets water through
      bool heat = Any(&HeatingZone::IsHeating);

      if (_boiler->IsOn() && (!pump || !heat)) {
        Set(_boiler, "heating/boiler_pub", false); // always before the pump stops
        _leftover = true;
      }
      if (heat || Any(&HeatingZone::IsTakingLeftover)) _leftover = false;
      if (pump && _pump->IsOff()) _sincePumpStarted = 0;
      Set(_pump, "heating/pump_pub", pump);
      if (pump && heat && _sincePumpStarted > PUMP_LEAD_TIME) Set(_boiler, "heating/boiler_pub", true);

      for (int i = 0; i < _zones.size(); i++) _zones.get(i)->PublishState(false);
    }

    void HandleMqtt(char* topic, byte* payload, unsigned int length) {
      for (int i = 0; i < _zones.size(); i++) {
        HeatingZone *zone = _zones.get(i);
        String zoneTopic = String("heating/" + zone->getName());
        if (strcmp(topic, zoneTopic.c_str()) != 0) continue;

        const char *command;
        if (IsMessage(payload, length, "on"))             { command = "on";        zone->On(); }
        else if (IsMessage(payload, length, "off"))       { command = "off";       zone->Off(); }
        else if (IsMessage(payload, length, "inhibit"))   { command = "inhibit";   zone->Inhibit(); }
        else if (IsMessage(payload, length, "uninhibit")) { command = "uninhibit"; zone->Uninhibit(); }
        else return;

        clearDisplay();
        printOLED("Got message");
        printOLED(zone->getName() + " " + command);

        // From here on topic and payload are gone: publishing reuses their memory.
        mqttClient.publish(String(zoneTopic + "_pub").c_str(), command, true);
        Decide(zone);
        return;
      }
    }
};
