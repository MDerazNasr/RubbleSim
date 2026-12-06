#include "rubblesim/sim/RunMetrics.h"

#include <glm/geometric.hpp>

#include <algorithm>
#include <cstdio>
#include <utility>

namespace rubblesim {

namespace {

bool isFree(const Object &object) {
  return !object.isStatic && !object.isKinematic;
}

} // namespace

PairCounts countPairs(std::span<const Object> objects,
                      std::span<const Contact> contacts) {
  std::vector<std::pair<std::uint32_t, std::uint32_t>> pairs;
  pairs.reserve(contacts.size());
  for (const Contact &contact : contacts) {
    pairs.emplace_back(std::min(contact.first, contact.second),
                       std::max(contact.first, contact.second));
  }
  std::sort(pairs.begin(), pairs.end());
  pairs.erase(std::unique(pairs.begin(), pairs.end()), pairs.end());
  PairCounts counts;
  counts.all = pairs.size();
  for (const auto &[a, b] : pairs) {
    if (a < objects.size() && b < objects.size() && isFree(objects[a]) &&
        isFree(objects[b])) {
      ++counts.betweenFree;
    }
  }
  return counts;
}

double graphDensity(std::size_t links, std::size_t objects) {
  if (objects < 2) {
    return 0.0;
  }
  const double possible =
      static_cast<double>(objects) * static_cast<double>(objects - 1) / 2.0;
  return static_cast<double>(links) / possible;
}

void RunMetrics::record(std::span<const Object> objects,
                        std::span<const Contact> contacts, double timeSeconds) {
  if (!started) {
    started = true;
    for (const Object &object : objects) {
      if (isFree(object)) {
        start.push_back({object.id, object.transform.position});
      } else if (object.isStatic) {
        ++statics;
      }
    }
  }
  now = countPairs(objects, contacts);
  if (now.all > peak) {
    peak = now.all;
    peakTime = timeSeconds;
  }
  moved = {};
  for (const Start &s : start) {
    if (s.id >= objects.size()) {
      continue;
    }
    const double distance = glm::distance(
        glm::dvec3(objects[s.id].transform.position), glm::dvec3(s.position));
    moved.total += distance;
    if (distance > moved.most) {
      moved.most = distance;
      moved.mostId = s.id;
    }
  }
  moved.mean =
      start.empty() ? 0.0 : moved.total / static_cast<double>(start.size());
}

std::vector<std::string> RunMetrics::describe() const {
  std::vector<std::string> lines;
  char line[160];
  std::snprintf(line, sizeof(line),
                "metrics    objects %zu free, %zu static (and the robot)",
                start.size(), statics);
  lines.emplace_back(line);
  std::snprintf(line, sizeof(line),
                "metrics    contacts %zu pairs now, peak %zu at %.2f s",
                now.all, peak, peakTime);
  lines.emplace_back(line);
  std::snprintf(line, sizeof(line),
                "metrics    moved %.2f m in all, %.2f m each on average, "
                "most %.2f m (object %u)",
                moved.total, moved.mean, moved.most, moved.mostId);
  lines.emplace_back(line);
  const double perObject = start.empty()
                               ? 0.0
                               : 2.0 * static_cast<double>(now.betweenFree) /
                                     static_cast<double>(start.size());
  std::snprintf(line, sizeof(line),
                "metrics    contact graph %zu links among %zu free objects: "
                "density %.3f, %.2f links each",
                now.betweenFree, start.size(),
                graphDensity(now.betweenFree, start.size()), perObject);
  lines.emplace_back(line);
  return lines;
}

} // namespace rubblesim
