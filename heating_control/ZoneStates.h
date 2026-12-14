// The zone state machine: one table, read from top to bottom. The first rule that fits wins.
// No hardware in here. To change how a zone behaves, change a line here and add a test.
#pragma once

// When the last room goes off, the boiler stops at once but is still hot. That heat goes into the
// hot water: the room hands over as soon as the hot water valve is open, then closes. Nothing
// keeps pumping into a room that is off: its radiator valves are shut, and that is noisy.

enum class ZoneState { off, opening, heating, handingOver, takingLeftover, closing };

// Everything a decision may depend on.
struct ZoneFacts {
  bool wanted;        // heat is asked for, and the zone isn't inhibited
  bool valveOpen;     // the valve's own switch says it is open
  bool valveClosed;   // the valve is off and its switch agrees
  bool otherOpen;     // another zone's valve is open, so the water can go there
  bool otherHeating;  // another zone is heating, so the boiler may be on
  bool takesLeftover; // this is the zone that leftover heat goes to: hot water
  bool leftover;      // the boiler has just stopped, and its heat has to go somewhere
  bool timeUp;        // this state has lasted as long as it may
};

struct ZoneRule {
  ZoneState from;
  bool (*when)(const ZoneFacts &);
  ZoneState to;
};

#define WHEN(condition) [](const ZoneFacts &f) -> bool { return condition; }

static const ZoneRule ZONE_RULES[] = {
  // from                      when                                   to
  { ZoneState::off,             WHEN(f.wanted),                        ZoneState::opening },
  { ZoneState::off,             WHEN(f.takesLeftover && f.leftover),   ZoneState::takingLeftover },

  { ZoneState::opening,         WHEN(!f.wanted),                       ZoneState::closing },
  { ZoneState::opening,         WHEN(f.valveOpen),                     ZoneState::heating },

  { ZoneState::heating,         WHEN(!f.valveOpen),                    ZoneState::opening }, // valve trouble: the boiler stops
  { ZoneState::heating,         WHEN(!f.wanted && f.otherOpen),        ZoneState::closing },
  { ZoneState::heating,         WHEN(!f.wanted && f.takesLeftover),    ZoneState::takingLeftover },
  { ZoneState::heating,         WHEN(!f.wanted),                       ZoneState::handingOver },

  { ZoneState::handingOver,     WHEN(f.wanted),                        ZoneState::opening },
  { ZoneState::handingOver,     WHEN(f.otherOpen || !f.valveOpen),     ZoneState::closing },
  { ZoneState::handingOver,     WHEN(f.timeUp),                        ZoneState::closing },

  { ZoneState::takingLeftover,  WHEN(f.wanted),                        ZoneState::opening },
  { ZoneState::takingLeftover,  WHEN(f.otherHeating),                  ZoneState::closing }, // or the boiler would heat it too
  { ZoneState::takingLeftover,  WHEN(f.timeUp),                        ZoneState::closing },

  { ZoneState::closing,         WHEN(f.wanted),                        ZoneState::opening },
  { ZoneState::closing,         WHEN(f.takesLeftover && f.leftover),   ZoneState::takingLeftover },
  { ZoneState::closing,         WHEN(f.valveClosed),                   ZoneState::off },
};

inline ZoneState NextZoneState(ZoneState now, const ZoneFacts &facts) {
  for (const ZoneRule &rule : ZONE_RULES) {
    if (rule.from == now && rule.when(facts)) return rule.to;
  }
  return now;
}

// The valve is powered in these states. In the others it springs shut.
inline bool ValvePowered(ZoneState s) {
  return s != ZoneState::off && s != ZoneState::closing;
}

inline const char *ZoneStateName(ZoneState s) {
  switch (s) {
    case ZoneState::off:         return "off";
    case ZoneState::opening:     return "opening";
    case ZoneState::heating:     return "heating";
    case ZoneState::handingOver: return "handing over";
    case ZoneState::takingLeftover: return "taking leftover heat";
    case ZoneState::closing:     return "closing";
  }
  return "?";
}
