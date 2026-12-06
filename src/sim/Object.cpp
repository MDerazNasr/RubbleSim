#include "rubblesim/sim/Object.h"

namespace rubblesim {

float inverseMass(const Object &object) {
  if (object.isStatic || object.isKinematic || object.mass <= 0.0F) {
    return 0.0F;
  }
  return 1.0F / object.mass;
}

} // namespace rubblesim
