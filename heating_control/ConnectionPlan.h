// Decides when to retry Wi-Fi and MQTT. No hardware in here, so it can be unit tested.
//
// Trouble with MQTT never touches Wi-Fi: updates over the air depend on Wi-Fi staying up.
#pragma once

class ConnectionPlan {
  public:
    struct Steps { bool retryWifi = false, dropMqtt = false, tryMqtt = false, restart = false; };

    static const unsigned long RETRY_MS = 30000;
    static const unsigned long WIFI_RESTART_MS = 600000;    // 10 min without Wi-Fi
    static const unsigned long MQTT_RESTART_MS = 12000000;  // 3 h 20 min without MQTT: restart, zones off
    static const unsigned long MQTT_REFRESH_MS = 3600000;   // fresh MQTT connection every hour

    Steps Next(unsigned long ms, bool wifiUp, bool mqttUp) {
      Steps s;
      if (wifiUp) { _wifiSeen = ms; _wifiTried = ms; }
      if (mqttUp) _mqttSeen = ms; else _mqttSince = ms;

      if (ms - _wifiSeen > WIFI_RESTART_MS || ms - _mqttSeen > MQTT_RESTART_MS) { s.restart = true; return s; }
      if (!wifiUp) {
        if (ms - _wifiTried > RETRY_MS) { _wifiTried = ms; s.retryWifi = true; }
        return s;
      }
      if (mqttUp) {
        if (ms - _mqttSince > MQTT_REFRESH_MS) s.dropMqtt = true;
      } else if (!_mqttEverTried || ms - _mqttTried > RETRY_MS) {
        _mqttEverTried = true; _mqttTried = ms; s.tryMqtt = true;
      }
      return s;
    }

  private:
    unsigned long _wifiSeen = 0, _wifiTried = 0, _mqttSeen = 0, _mqttSince = 0, _mqttTried = 0;
    bool _mqttEverTried = false;
};
