// When new firmware is kept or undone, and when connections are retried.
#include "check.h"
#include "../heating_control/UpdateGuard.h"
#include "../heating_control/ConnectionPlan.h"
typedef UpdateGuard G;
static const unsigned long MIN = 60000;

TEST("firmware already accepted is never undone") {
  G g; CHECK(g.AtBoot(false, 99) == G::carryOn); for (unsigned long t = 0; t < 60 * MIN; t += 1000) CHECK(g.Tick(false, t) == G::carryOn);
}
TEST("new firmware is accepted after two reachable minutes, once") {
  G g; g.AtBoot(true, 0); int accepted = 0;
  for (unsigned long t = 5000; t < 20 * MIN; t += 1000) { auto a = g.Tick(true, t); CHECK(a != G::goBack); if (a == G::accept) { accepted++; CHECK(t >= 125000 && t < 127000); } }
  CHECK(accepted == 1);
}
TEST("new firmware that never gets Wi-Fi is undone after ten minutes") {
  G g; g.AtBoot(true, 0); CHECK(g.Tick(false, 9 * MIN) == G::carryOn); CHECK(g.Tick(false, 10 * MIN) == G::goBack);
}
TEST("Wi-Fi that keeps dropping doesn't count as reachable") {
  G g; g.AtBoot(true, 0); bool back = false;
  for (unsigned long t = 0; t <= 10 * MIN; t += 1000) { auto a = g.Tick((t / 1000) % 60 != 0, t); CHECK(a != G::accept); back |= a == G::goBack; }
  CHECK(back);
}
TEST("new firmware that keeps restarting is undone at the fourth start") {
  for (int b = 0; b < 3; b++) { G g; CHECK(g.AtBoot(true, b) == G::carryOn); }
  G g; CHECK(g.AtBoot(true, 3) == G::goBack);
}
TEST("MQTT down for hours: Wi-Fi is left alone, MQTT is retried, then one restart") {
  ConnectionPlan p; int tries = 0; unsigned long restartAt = 0;
  for (unsigned long t = 0; t < 240 * MIN && !restartAt; t += 1000) { auto s = p.Next(t, true, false); CHECK(!s.retryWifi); tries += s.tryMqtt; if (s.restart) restartAt = t; }
  CHECK(tries > 300); CHECK(restartAt > 199 * MIN && restartAt < 201 * MIN);
}
TEST("MQTT is tried as soon as Wi-Fi is up") { ConnectionPlan p; CHECK(!p.Next(1000, false, false).tryMqtt); CHECK(p.Next(5000, true, false).tryMqtt); }
TEST("Wi-Fi down: retried every 30 s, restart after ten minutes") {
  ConnectionPlan p; p.Next(1000, true, true); int tries = 0; unsigned long restartAt = 0;
  for (unsigned long t = 2000; t < 20 * MIN && !restartAt; t += 1000) { auto s = p.Next(t, false, false); CHECK(!s.tryMqtt); tries += s.retryWifi; if (s.restart) restartAt = t; }
  CHECK(tries >= 18 && tries <= 20); CHECK(restartAt > 10 * MIN && restartAt < 11 * MIN);
}
TEST("MQTT connection is refreshed hourly and reconnects straight away") {
  ConnectionPlan p; p.Next(0, true, false); unsigned long dropped = 0;
  for (unsigned long t = 1000; !dropped && t < 120 * MIN; t += 1000) { auto s = p.Next(t, true, true); CHECK(!s.restart); if (s.dropMqtt) dropped = t; }
  CHECK(dropped > 60 * MIN && dropped < 61 * MIN); CHECK(p.Next(dropped + 10, true, false).tryMqtt);
}
TEST("all well for a month: no restart") {
  ConnectionPlan p; bool up = false; for (unsigned long t = 0; t < 30UL * 24 * 60 * MIN; t += 5000) { auto s = p.Next(t, true, up); CHECK(!s.restart); up = !s.dropMqtt; }
}
int main() { return runAll(); }
