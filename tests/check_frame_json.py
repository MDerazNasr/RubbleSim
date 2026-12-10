"""Check the pose and contact JSON of a real run (P9.7), headless.

Usage: check_frame_json.py <rubblesim executable> <configs dir> <folder>

The stack collapse at tick 400 (dominoes mid-fall, on MuJoCo): every
object once, ids 0..n-1 in order; unit quaternions; each object's position
inside its own bounding box; the robot is the kinematic object; contacts
name real objects, lower id first, with unit normals and impulses of 0 or
more. Two runs write byte-identical files.
"""

import json
import math
import pathlib
import subprocess
import sys

app, configs, folder = sys.argv[1], pathlib.Path(sys.argv[2]), \
    pathlib.Path(sys.argv[3])
folder.mkdir(parents=True, exist_ok=True)
POSE_KEYS = ["object_id", "shape_type", "size", "position", "orientation",
             "linear_velocity", "angular_velocity", "mass", "friction",
             "restitution", "is_static", "is_kinematic", "is_sleeping",
             "bounding_volume"]
CONTACT_KEYS = ["frame_id", "object_a", "object_b", "contact_position",
                "contact_normal", "relative_velocity", "penetration",
                "contact_strength_proxy", "friction_impulse"]


def run(name):
    poses, contacts = folder / f"{name}_poses.json", folder / \
        f"{name}_contacts.json"
    subprocess.run([app, "--scenario", str(configs / "stack_collapse.json"),
                    "--headless", "--ticks", "400", "--poses", str(poses),
                    "--contacts", str(contacts)], check=True,
                   capture_output=True)
    return poses.read_bytes(), contacts.read_bytes()


failures = []
first = run("a")
second = run("b")
if first != second:
    failures.append("two runs wrote different files")
poses, contacts = (json.loads(text) for text in first)
objects = poses["objects"]
if poses["frame_id"] != 400 or contacts["frame_id"] != 400:
    failures.append("wrong frame number")
if [o["object_id"] for o in objects] != list(range(len(objects))):
    failures.append("object ids aren't 0..n-1 in order")
for o in objects:
    if list(o) != POSE_KEYS:
        failures.append(f"object {o['object_id']} keys {list(o)}")
        break
    q = o["orientation"]
    length = math.sqrt(sum(q[k] ** 2 for k in "wxyz"))
    if abs(length - 1) > 1e-5:
        failures.append(f"object {o['object_id']}: quaternion length {length}")
    box = o["bounding_volume"]
    if not all(box["min"][i] - 1e-4 <= o["position"][i] <= box["max"][i] + 1e-4
               for i in range(3)):
        failures.append(f"object {o['object_id']} is outside its own box")
robot = objects[poses["robot_object_id"]]
if not robot["is_kinematic"]:
    failures.append("the robot isn't the kinematic object")
ids = set(range(len(objects)))
for c in contacts["contact_pairs"]:
    if list(c) != CONTACT_KEYS:
        failures.append(f"contact keys {list(c)}")
        break
    if not (c["object_a"] in ids and c["object_b"] in ids and
            c["object_a"] < c["object_b"]):
        failures.append(f"contact pair {c['object_a']}-{c['object_b']}")
    if abs(math.sqrt(sum(n * n for n in c["contact_normal"])) - 1) > 1e-4:
        failures.append(f"contact normal {c['contact_normal']} isn't unit "
                        "length")
    if c["contact_strength_proxy"] < 0:
        failures.append("a negative contact impulse")
print(f"{len(objects)} objects, {len(contacts['contact_pairs'])} contacts, robot "
      f"{poses['robot_object_id']}")
if not contacts["contact_pairs"]:
    failures.append("no contacts mid-collapse")

if failures:
    print("\n".join(failures[:8]))
    sys.exit(1)
print("pose and contact JSON OK")
