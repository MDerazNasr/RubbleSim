#include "rubblesim/profiling/FrameProfile.h"

#include <algorithm>
#include <stdexcept>

namespace rubblesim {

FrameTimeHistory::FrameTimeHistory(std::size_t capacity) : slots(capacity) {
  if (capacity == 0) {
    throw std::invalid_argument("FrameTimeHistory needs room for a value");
  }
}

void FrameTimeHistory::push(double seconds) {
  slots[next] = seconds;
  // Wrap round to the start: the oldest value is overwritten next.
  next = (next + 1) % slots.size();
  count = std::min(count + 1, slots.size());
}

void FrameTimeHistory::clear() {
  next = 0;
  count = 0;
}

double FrameTimeHistory::latest() const {
  if (count == 0) {
    return 0.0;
  }
  // `next` is one past the newest; add the size first so 0 - 1 can't wrap.
  return slots[(next + slots.size() - 1) % slots.size()];
}

double FrameTimeHistory::average() const {
  if (count == 0) {
    return 0.0;
  }
  // Until the buffer is full, the values are in places 0 to count - 1; once
  // full, every place holds one. Either way the first `count` places.
  double sum = 0.0;
  for (std::size_t i = 0; i < count; ++i) {
    sum += slots[i];
  }
  return sum / static_cast<double>(count);
}

double FrameTimeHistory::worst() const {
  if (count == 0) {
    return 0.0;
  }
  return *std::max_element(slots.begin(),
                           slots.begin() + static_cast<std::ptrdiff_t>(count));
}

void FrameTimeHistory::copyMilliseconds(std::vector<float> &out) const {
  out.clear();
  // The oldest value is at `next` once the buffer is full, at 0 before.
  const std::size_t oldest = count < slots.size() ? 0 : next;
  for (std::size_t i = 0; i < count; ++i) {
    out.push_back(
        static_cast<float>(slots[(oldest + i) % slots.size()] * 1000.0));
  }
}

void FrameProfile::record(double frameSeconds, const FrameSections &sections) {
  frame.push(frameSeconds);
  simulation.push(sections.simulationSeconds);
  broadphase.push(sections.broadphaseSeconds);
  contacts.push(sections.contactSeconds);
  render.push(sections.renderSeconds);
  // Kept once seen: a paused frame runs no steps, so measures no parts, but
  // the engine still splits its steps.
  phasesMeasured = phasesMeasured || sections.phasesMeasured;
}

void FrameProfile::clear() {
  frame.clear();
  simulation.clear();
  broadphase.clear();
  contacts.clear();
  render.clear();
  phasesMeasured = false;
}

} // namespace rubblesim
