#ifndef HEATINGZONE_H
#define HEATINGZONE_H

#include "FSM.h"

class HeatingZone
{
  public:
    enum States {
      off, // 0
      inhibited, // 1
      requested, // 2
      shutDownRequested, // 3
      coolDownWithInhibitRequested, // 4
      coolDownRequested, // 5
      on // 6
    };

  private:
    String _name;
    Valve *_valve;
    Thermostat *_thermostat;
    elapsedMillis sinceCoolDownRequested = 0;
    FSM<States> *_fsm;
    
    // State transition validator
    static bool isValidTransition(States from, States to) {
      // Define valid state transitions
      switch (from) {
        case States::off:
          // From off, can go to requested or inhibited
          return (to == States::requested || to == States::inhibited);
          
        case States::inhibited:
          // From inhibited, can only go to off (via uninhibit)
          return (to == States::off);
          
        case States::requested:
          // From requested, can go to on, shutDownRequested, coolDownRequested, or inhibited
          return (to == States::on || to == States::shutDownRequested || 
                  to == States::coolDownRequested || to == States::coolDownWithInhibitRequested ||
                  to == States::inhibited);
          
        case States::on:
          // From on, can request shutdown, cooldown, or inhibit
          return (to == States::shutDownRequested || to == States::coolDownRequested || 
                  to == States::coolDownWithInhibitRequested || to == States::inhibited);
          
        case States::shutDownRequested:
          // From shutDownRequested, can go to off
          return (to == States::off);
          
        case States::coolDownRequested:
          // From coolDownRequested, can go to off
          return (to == States::off);
          
        case States::coolDownWithInhibitRequested:
          // From coolDownWithInhibitRequested, can go to inhibited
          return (to == States::inhibited);
          
        default:
          return false;
      }
    }
    
  public:
    HeatingZone(String name, Valve *valve, Thermostat *thermostat) {
      _name = name;
      _valve = valve;
      _thermostat = thermostat;
      _fsm = new FSM<States>(name, States::off, isValidTransition);
    }
    
    ~HeatingZone() {
      delete _fsm;
    }

    States getState() const {
      return _fsm->getState();
    }

    void Request() {
      States currentState = _fsm->getState();
      if (currentState == States::inhibited) {
        // do nothing - cannot request from inhibited state
        return;
      } else if (currentState != States::requested) {
        getValve()->On();
        _fsm->transitionTo(States::requested);
      }
    }

    void RequestShutDown() {
      Serial.println("Requesting shutdown");
      getValve()->Off();
      _fsm->transitionTo(States::shutDownRequested);
    }

    void RequestCoolDownWithInhibit() {
      if (!getValve()->IsValveOpen()) {
        // Shut down immediately and inhibit
        Serial.println("Requesting immediate inhibit");
        getValve()->Off();
        _fsm->transitionTo(States::inhibited);
      } else {
        Serial.println("Requesting Cooldown with Inhibit");
        _fsm->transitionTo(States::coolDownWithInhibitRequested);
        sinceCoolDownRequested = 0;
      }
    }

    // Shut down immediately and inhibit
    void Inhibit() {
      Serial.println("Inhibiting zone");
      getValve()->Off();
      _fsm->transitionTo(States::inhibited);
    }

    void Uninhibit() {
      if (_fsm->getState() == States::inhibited) {
        _fsm->transitionTo(States::off);
      }
    }

    void RequestCoolDown() {
      if (!getValve()->IsValveOpen()) {
        // Shut down immediately...
        Serial.println("Requesting immediate shutdown");
        RequestShutDown();
      } else {
        Serial.println("Requesting Cooldown");
        _fsm->transitionTo(States::coolDownRequested);
        sinceCoolDownRequested = 0;
      }
    }

    bool IsCoolingDown() {
      States currentState = _fsm->getState();
      return currentState == States::coolDownRequested || 
             currentState == States::coolDownWithInhibitRequested;
    }

    bool IsOff() {
      States currentState = _fsm->getState();
      if (currentState == States::requested || currentState == States::on) {
        return false;
      }
      return currentState == States::off || 
             currentState == States::shutDownRequested || 
             currentState == States::coolDownWithInhibitRequested || 
             currentState == States::coolDownRequested;
    }

    bool IsOn() {
      return !IsOff();
    }

    void ProcessThermostat() {
      States currentState = _fsm->getState();
      
      if (getThermostat() != NULL && getThermostat()->IsOn() && 
          currentState != States::requested && 
          currentState != States::on && 
          currentState != States::coolDownWithInhibitRequested) {
        mqttClient.publish(String("heating/" + _name + "_thermostat_pub").c_str(), "on", true);
        Request();
      }

      if (getThermostat() != NULL && getThermostat()->IsOff() && 
          currentState == States::on) {
        mqttClient.publish(String("heating/" + _name + "_thermostat_pub").c_str(), "off", true);
        RequestCoolDown();
      }
    }

    void Update() {
      ProcessThermostat();
      getValve()->Update();

      States currentState = _fsm->getState();

      // Handle cooldown states
      if (currentState == States::coolDownRequested || 
          currentState == States::coolDownWithInhibitRequested) {
        if (sinceCoolDownRequested > COOLDOWN_TIME * 1000) {
          getValve()->Off();
        }

        if (getValve()->IsOff() && getValve()->IsClosed()) {
          if (currentState == States::coolDownWithInhibitRequested) {
            _fsm->transitionTo(States::inhibited);
          } else {
            _fsm->transitionTo(States::off);
          }
        }
      }

      // Transition from requested to on when valve opens
      if (getValve()->IsValveOpen() && currentState == States::requested) {
        _fsm->transitionTo(States::on);
      }

      // Transition from shutDownRequested to off when valve closes
      if (currentState == States::shutDownRequested && 
          getValve()->IsOff() && getValve()->IsClosed()) {
        _fsm->transitionTo(States::off);
      }

      Serial.print("Zone ");
      Serial.print(getName());
      Serial.print(" state: ");
      Serial.println(static_cast<int>(currentState));
    }

    Valve *getValve() {
      return _valve;
    }

    Thermostat *getThermostat() {
      return _thermostat;
    }

    String getName() {
      return _name;
    }

    bool IsBoilerRequired() {
      return _fsm->getState() == States::on;
    }

    bool IsPumpRequired() {
      return getValve()->IsValveOpen();
    }
        
}; // End of HeatingZone class

#endif // HEATINGZONE_H
