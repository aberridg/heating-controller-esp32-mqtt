// Decides whether newly uploaded firmware may stay. No hardware in here, so it can be unit tested.
//
// New firmware is on trial until it has been reachable over Wi-Fi for two minutes without a break.
// If it keeps restarting, or can't be reached within ten minutes, the previous firmware comes back.
// MQTT doesn't count: with a wrong MQTT login the board can still be updated over the air.
#pragma once

class UpdateGuard {
  public:
    enum Action { carryOn, accept, goBack };

    static const int MAX_BOOTS = 3;
    static const unsigned long PROVEN_MS = 120000;
    static const unsigned long GIVE_UP_MS = 600000;

    // bootsBefore: how many times this same firmware has already started during its trial.
    Action AtBoot(bool isNewFirmware, int bootsBefore) {
      _onTrial = isNewFirmware;
      return _onTrial && bootsBefore >= MAX_BOOTS ? goBack : carryOn;
    }

    // Call often. reachable: Wi-Fi is up and the update service is listening. ms: time since start.
    Action Tick(bool reachable, unsigned long ms) {
      if (!_onTrial) return carryOn;
      if (!reachable) {
        _wasReachable = false;
      } else if (!_wasReachable) {
        _wasReachable = true;
        _reachableSince = ms;
      }
      if (_wasReachable && ms - _reachableSince >= PROVEN_MS) { _onTrial = false; return accept; }
      if (ms >= GIVE_UP_MS) { _onTrial = false; return goBack; }
      return carryOn;
    }

    bool OnTrial() { return _onTrial; }

  private:
    bool _onTrial = false;
    bool _wasReachable = false;
    unsigned long _reachableSince = 0;
};
