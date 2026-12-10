#include "rubblesim/export/FrameExport.h"

#include <nlohmann/json.hpp>

#include <fstream>
#include <stdexcept>

namespace rubblesim {

namespace {

using json = nlohmann::ordered_json; // keeps the fields in the order written

json vec(const glm::vec3 &v) {
  return json::array({static_cast<double>(v.x), static_cast<double>(v.y),
                      static_cast<double>(v.z)});
}

json header(const char *kind, const FrameSnapshot &frame) {
  json out;
  out["format"] = std::string("rubblesim.") + kind;
  out["version"] = 1;
  out["frame_id"] = frame.tick;
  out["time_seconds"] = frame.timeSeconds;
  return out;
}

} // namespace

const char *shapeName(Shape shape) {
  switch (shape) {
  case Shape::Box:
    return "box";
  case Shape::Cylinder:
    return "cylinder";
  case Shape::Sphere:
    return "sphere";
  case Shape::Capsule:
    return "capsule";
  }
  return "unknown"; // unreachable: -Wall warns if a shape is missing above
}

std::string posesJson(const FrameSnapshot &frame) {
  json out = header("poses", frame);
  out["robot_object_id"] =
      frame.pusherId ? json(*frame.pusherId) : json(nullptr);
  json objects = json::array();
  for (const Object &object : frame.objects) {
    const glm::quat &q = object.transform.rotation;
    json o;
    o["object_id"] = object.id;
    o["shape_type"] = shapeName(object.shape);
    o["size"] = vec(object.transform.scale); // full extents, metres
    o["position"] = vec(object.transform.position);
    o["orientation"] = {{"w", static_cast<double>(q.w)},
                        {"x", static_cast<double>(q.x)},
                        {"y", static_cast<double>(q.y)},
                        {"z", static_cast<double>(q.z)}};
    o["linear_velocity"] = vec(object.velocity);
    o["angular_velocity"] = vec(object.angularVelocity);
    o["mass"] = static_cast<double>(object.mass);
    o["friction"] = static_cast<double>(object.friction);
    o["restitution"] = static_cast<double>(object.restitution);
    o["is_static"] = object.isStatic;
    o["is_kinematic"] = object.isKinematic;
    o["is_sleeping"] = object.isSleeping;
    o["bounding_volume"] = {{"type", "aabb"},
                            {"min", vec(object.bounds.min)},
                            {"max", vec(object.bounds.max)}};
    objects.push_back(std::move(o));
  }
  out["objects"] = std::move(objects);
  return out.dump(2) + "\n";
}

std::string contactsJson(const FrameSnapshot &frame) {
  json out = header("contacts", frame);
  json contacts = json::array();
  for (const Contact &c : frame.contacts) {
    json record;
    record["frame_id"] = frame.tick;
    record["object_a"] = c.first;
    record["object_b"] = c.second;
    record["contact_position"] = vec(c.point);
    record["contact_normal"] = vec(c.normal);
    record["relative_velocity"] = vec(c.relativeVelocity);
    record["penetration"] = static_cast<double>(c.penetration);
    // The scope's "strength proxy": the impulse along the normal.
    record["contact_strength_proxy"] = static_cast<double>(c.normalImpulse);
    record["friction_impulse"] = vec(c.frictionImpulse);
    contacts.push_back(std::move(record));
  }
  out["contact_pairs"] = std::move(contacts);
  return out.dump(2) + "\n";
}

void writeText(const std::filesystem::path &path, const std::string &text) {
  std::ofstream file(path, std::ios::binary);
  file << text;
  file.close();
  if (file.fail()) {
    throw std::runtime_error("can't write " + path.string());
  }
}

} // namespace rubblesim
