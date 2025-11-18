# Finite State Machine Documentation

This document describes the Finite State Machine (FSM) implementation used in the heating controller.

## Overview

The heating controller uses two main state machines:
1. **HeatingZone FSM** - Manages the state of each heating zone
2. **Valve FSM** - Manages the state of each valve's physical position

## Generic FSM Implementation

The `FSM.h` file provides a generic, reusable state machine template that:
- Manages state transitions with validation
- Logs all state changes to Serial for debugging
- Enforces valid transitions through a validator function
- Prevents invalid state transitions automatically

### Features

- **Type-safe**: Uses C++ templates for type safety
- **Validated**: Each state transition is validated before execution
- **Logged**: All transitions are logged with before/after states
- **Flexible**: Can be used with any enum-based state definition

## HeatingZone State Machine

### States

```
0. off                             - Zone is off and idle
1. inhibited                       - Zone is off and cannot be turned on
2. requested                       - Zone heating has been requested, valve opening
3. shutDownRequested               - Immediate shutdown requested, valve closing
4. coolDownWithInhibitRequested    - Cooldown period before inhibiting
5. coolDownRequested               - Cooldown period before turning off
6. on                              - Zone is actively heating
```

### State Transition Diagram

```
         +-------+
    +--> |  off  | <--+
    |    +-------+    |
    |      |   ^      |
    |      |   |      |
    |   [request] [uninhibit]
    |      |   |      |
    |      v   |      |
    |  +-------+      |
    |  |requested|    |
    |  +-------+      |
    |      |          |
    |   [valve        |
    |    opens]       |
    |      |          |
    |      v          |
    |   +----+        |
    |   | on |        |
    |   +----+        |
    |      |          |
    |   [request      |
    |    cooldown]    |
    |      |          |
    |      v          |
    | +------------------+
    | |coolDownRequested|
    | +------------------+
    |      |
    |   [timeout &
    |    valve closed]
    |      |
    +------+

    [inhibit] command from any active state
          |
          v
    +-----------+
    | inhibited |
    +-----------+
```

### Valid State Transitions

| From State | To State(s) |
|-----------|-------------|
| `off` | `requested`, `inhibited` |
| `inhibited` | `off` |
| `requested` | `on`, `shutDownRequested`, `coolDownRequested`, `coolDownWithInhibitRequested`, `inhibited` |
| `on` | `shutDownRequested`, `coolDownRequested`, `coolDownWithInhibitRequested`, `inhibited` |
| `shutDownRequested` | `off` |
| `coolDownRequested` | `off` |
| `coolDownWithInhibitRequested` | `inhibited` |

## Valve State Machine

### States

```
0. closed       - Valve is fully closed
1. opening      - Valve is in the process of opening
2. open         - Valve is fully open
3. closing      - Valve is in the process of closing
4. failedOpen   - Valve failed to close (stuck open)
5. failedClosed - Valve failed to open (stuck closed)
```

### State Transition Diagram

```
    +--------+
    | closed |
    +--------+
        |
     [On()]
        |
        v
    +----------+
    | opening  |
    +----------+
        |    |
        |    +--[timeout]---> failedClosed
        |
   [microswitch
     activated]
        |
        v
    +------+
    | open |
    +------+
        |
     [Off()]
        |
        v
    +----------+
    | closing  |
    +----------+
        |    |
        |    +--[timeout]---> failedOpen
        |
   [microswitch
   deactivated]
        |
        v
    +--------+
    | closed |
    +--------+
```

### Valid State Transitions

| From State | To State(s) |
|-----------|-------------|
| `closed` | `opening` |
| `opening` | `open`, `failedClosed`, `closing` |
| `open` | `closing` |
| `closing` | `closed`, `failedOpen`, `opening` |
| `failedOpen` | `closing`, `opening` |
| `failedClosed` | `opening`, `closing` |

### Valve Timeout

- Valves have a timeout of 30 seconds (defined by `VALVE_TIME`)
- If the valve doesn't reach the target state within this time, it enters a failure state
- Failure states allow recovery by attempting the operation again

## Benefits of This Implementation

1. **Clear State Management**: All state transitions are explicitly defined and documented
2. **Automatic Validation**: Invalid transitions are prevented automatically
3. **Debugging Support**: All state changes are logged to Serial output
4. **Maintainability**: Easy to understand and modify state behavior
5. **Type Safety**: Compile-time checking of state types
6. **Reusability**: The FSM template can be used for other components

## Usage Example

```cpp
// Create an FSM for a heating zone
FSM<HeatingZone::States> *fsm = new FSM<HeatingZone::States>(
    "ZoneName",                    // Name for debugging
    HeatingZone::States::off,      // Initial state
    isValidTransition              // Validator function
);

// Attempt a state transition
if (fsm->transitionTo(HeatingZone::States::requested)) {
    // Transition was successful
} else {
    // Transition was invalid and blocked
}

// Check current state
if (fsm->isInState(HeatingZone::States::on)) {
    // Zone is on
}
```

## Future Enhancements

Possible future improvements:
- Add state entry/exit callbacks for each state
- Track state duration and history
- Add state machine visualization tools
- Implement state machine persistence for recovery after restart
