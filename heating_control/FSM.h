/*
  Finite State Machine (FSM) implementation
  Provides a generic, reusable state machine with proper transition management
  
  Apache License 2.0, Andrew Berridge, 2022
*/

#ifndef FSM_H
#define FSM_H

#include <Arduino.h>

// Generic Finite State Machine template
template<typename StateEnum>
class FSM {
  private:
    StateEnum _currentState;
    String _name;
    
    // Transition validation function pointer
    bool (*_isValidTransition)(StateEnum from, StateEnum to);
    
    // Optional callback for state changes
    void (*_onStateChange)(StateEnum from, StateEnum to);
    
  public:
    // Constructor
    FSM(String name, StateEnum initialState, 
        bool (*validationFunc)(StateEnum, StateEnum) = nullptr,
        void (*changeCallback)(StateEnum, StateEnum) = nullptr) {
      _name = name;
      _currentState = initialState;
      _isValidTransition = validationFunc;
      _onStateChange = changeCallback;
      
      Serial.print("FSM '");
      Serial.print(_name);
      Serial.print("' initialized to state ");
      Serial.println(static_cast<int>(_currentState));
    }
    
    // Get current state
    StateEnum getState() const {
      return _currentState;
    }
    
    // Check if in a specific state
    bool isInState(StateEnum state) const {
      return _currentState == state;
    }
    
    // Attempt to transition to a new state
    // Returns true if transition was successful, false if invalid
    bool transitionTo(StateEnum newState) {
      if (_currentState == newState) {
        // Already in target state, no-op
        return true;
      }
      
      // Validate transition if validator is provided
      if (_isValidTransition != nullptr) {
        if (!_isValidTransition(_currentState, newState)) {
          Serial.print("FSM '");
          Serial.print(_name);
          Serial.print("': Invalid transition from ");
          Serial.print(static_cast<int>(_currentState));
          Serial.print(" to ");
          Serial.println(static_cast<int>(newState));
          return false;
        }
      }
      
      // Perform transition
      StateEnum oldState = _currentState;
      _currentState = newState;
      
      Serial.print("FSM '");
      Serial.print(_name);
      Serial.print("': ");
      Serial.print(static_cast<int>(oldState));
      Serial.print(" -> ");
      Serial.println(static_cast<int>(_currentState));
      
      // Call state change callback if provided
      if (_onStateChange != nullptr) {
        _onStateChange(oldState, newState);
      }
      
      return true;
    }
    
    // Force a state change without validation (use with caution)
    void forceState(StateEnum newState) {
      StateEnum oldState = _currentState;
      _currentState = newState;
      
      Serial.print("FSM '");
      Serial.print(_name);
      Serial.print("': FORCED ");
      Serial.print(static_cast<int>(oldState));
      Serial.print(" -> ");
      Serial.println(static_cast<int>(_currentState));
      
      if (_onStateChange != nullptr) {
        _onStateChange(oldState, newState);
      }
    }
    
    // Get state name for debugging
    String getStateName() const {
      return String(static_cast<int>(_currentState));
    }
};

#endif // FSM_H
