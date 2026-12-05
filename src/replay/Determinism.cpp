#include "rubblesim/replay/Determinism.h"

#include "rubblesim/replay/StateHash.h"

#include <bit>
#include <cstdio>
#include <string_view>

namespace rubblesim {

namespace {

// Floats printed with 9 significant digits: enough to tell any two floats
// apart, so a one-bit difference shows.
std::string show(float value) {
  char text[32];
  std::snprintf(text, sizeof(text), "%.9g", static_cast<double>(value));
  return text;
}

std::string show(const glm::vec3 &value) {
  return "(" + show(value.x) + ", " + show(value.y) + ", " + show(value.z) +
         ")";
}

std::string show(const glm::vec2 &value) {
  return "(" + show(value.x) + ", " + show(value.y) + ")";
}

std::string show(const glm::quat &value) {
  return "(" + show(value.w) + ", " + show(value.x) + ", " + show(value.y) +
         ", " + show(value.z) + ")";
}

std::string show(bool value) { return value ? "true" : "false"; }

template <typename Number> std::string show(Number value) {
  return std::to_string(value);
}

// Bitwise equality, as the hash sees it: 0.0 and -0.0 differ.
bool same(float a, float b) {
  return std::bit_cast<std::uint32_t>(a) == std::bit_cast<std::uint32_t>(b);
}
bool same(const glm::vec2 &a, const glm::vec2 &b) {
  return same(a.x, b.x) && same(a.y, b.y);
}
bool same(const glm::vec3 &a, const glm::vec3 &b) {
  return same(a.x, b.x) && same(a.y, b.y) && same(a.z, b.z);
}
bool same(const glm::quat &a, const glm::quat &b) {
  return same(a.w, b.w) && same(a.x, b.x) && same(a.y, b.y) && same(a.z, b.z);
}
template <typename Value> bool same(const Value &a, const Value &b) {
  return a == b;
}

// Records the first field that differs; later checks do nothing once one
// has.
class Comparison {
public:
  explicit Comparison(std::uint64_t tick) { found.tick = tick; }

  template <typename Value>
  void check(std::string_view what, const Value &a, const Value &b,
             std::optional<std::uint32_t> objectId = std::nullopt) {
    if (differs || same(a, b)) {
      return;
    }
    differs = true;
    found.objectId = objectId;
    found.detail = std::string(what) + ": " + show(a) + " vs " + show(b);
  }

  bool done() const { return differs; }
  std::optional<Divergence> result() const {
    return differs ? std::optional<Divergence>(found) : std::nullopt;
  }

private:
  bool differs = false;
  Divergence found;
};

void compareObjects(Comparison &c, const Object &a, const Object &b) {
  const std::string name = "object " + std::to_string(a.id) + " ";
  const std::uint32_t id = a.id;
  c.check(name + "position", a.transform.position, b.transform.position, id);
  c.check(name + "rotation", a.transform.rotation, b.transform.rotation, id);
  c.check(name + "velocity", a.velocity, b.velocity, id);
  c.check(name + "spin", a.angularVelocity, b.angularVelocity, id);
  c.check(name + "sleeping", a.isSleeping, b.isSleeping, id);
  c.check(name + "rest timer", a.restSeconds, b.restSeconds, id);
}

} // namespace

std::optional<Divergence> firstDifference(const WorldState &first,
                                          const WorldState &second) {
  // The hash is the quick test; the field-by-field search only runs when
  // it says they differ.
  if (hashState(first) == hashState(second)) {
    return std::nullopt;
  }
  Comparison c(first.tick);
  c.check("tick", first.tick, second.tick);
  c.check("last command", first.lastCommand.pusherMove,
          second.lastCommand.pusherMove);
  c.check("object count", first.objects.size(), second.objects.size());
  if (!c.done()) {
    for (std::size_t i = 0; i < first.objects.size() && !c.done(); ++i) {
      c.check("object id", first.objects[i].id, second.objects[i].id);
      compareObjects(c, first.objects[i], second.objects[i]);
    }
  }
  c.check("has pusher", first.pusher.has_value(), second.pusher.has_value());
  if (!c.done() && first.pusher) {
    c.check("pusher object", first.pusher->objectId, second.pusher->objectId);
    c.check("pusher heading", first.pusher->headingRadians,
            second.pusher->headingRadians);
  }
  const auto &ca = first.contacts.contacts;
  const auto &cb = second.contacts.contacts;
  c.check("contact count", ca.size(), cb.size());
  for (std::size_t i = 0; i < ca.size() && !c.done(); ++i) {
    const std::string name = "contact " + std::to_string(ca[i].first) + "-" +
                             std::to_string(ca[i].second) + " ";
    c.check(name + "first object", ca[i].first, cb[i].first);
    c.check(name + "second object", ca[i].second, cb[i].second);
    c.check(name + "impulse", ca[i].normalImpulse, cb[i].normalImpulse);
    c.check(name + "friction", ca[i].frictionImpulse, cb[i].frictionImpulse);
  }
  const auto &fa = first.contacts.floor;
  const auto &fb = second.contacts.floor;
  c.check("floor contact count", fa.size(), fb.size());
  for (std::size_t i = 0; i < fa.size() && !c.done(); ++i) {
    const std::string name = "floor contact " + std::to_string(fa[i].id) + " ";
    c.check(name + "object", fa[i].id, fb[i].id);
    c.check(name + "impulse", fa[i].impulse, fb[i].impulse);
    c.check(name + "friction", fa[i].frictionImpulse, fb[i].frictionImpulse);
  }
  if (!c.done()) {
    // Hashes differ but no field does: only a hash collision the other way
    // round could do this, so it means the two lists above have drifted
    // apart from hashState. Say so rather than report nothing.
    Divergence unexplained;
    unexplained.tick = first.tick;
    unexplained.detail = "hashes differ but no compared field does";
    return unexplained;
  }
  return c.result();
}

DeterminismReport compareRuns(World first, World second,
                              std::span<const InputCommand> commands) {
  DeterminismReport report;
  // Compare before any step too: building the two worlds must already agree.
  for (std::size_t i = 0;; ++i) {
    ++report.ticksCompared;
    if (hashState(first.state()) != hashState(second.state())) {
      report.divergence = firstDifference(first.state(), second.state());
      break;
    }
    if (i == commands.size()) {
      break;
    }
    first.step(commands[i]);
    second.step(commands[i]);
  }
  report.finalHash = hashState(first.state());
  return report;
}

} // namespace rubblesim
