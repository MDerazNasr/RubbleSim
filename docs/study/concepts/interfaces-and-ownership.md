# Interfaces, virtual functions and ownership

Used in: P4.3 (the physics engine switch), and every later place where one
part of the program must work with more than one implementation. Pure C++: no
physics needed.

## 1. The problem

RubbleSim now has two physics engines: our box engine and MuJoCo. The World
shouldn't care which one it has: it should say "step" and the right engine
should run. Code that says the same thing to different kinds of object, and
gets the right behaviour for each, is **polymorphism** ("many forms").

## 2. Interfaces: abstract classes

An **interface** is a promise: "anything that is a `PhysicsBackend` can do
these things". In C++ it's a class whose functions are **pure virtual**:

```cpp
class PhysicsBackend {
public:
  virtual ~PhysicsBackend() = default;
  virtual void step(WorldState &state) = 0;   // "= 0": no body here
};
```

- `virtual` means "when called through a pointer or reference to the base
  class, run the version belonging to the object's **real** type".
- `= 0` means this class gives no version at all, so it is **abstract**: you
  can't create a plain `PhysicsBackend`, only a class built on it that
  provides every `= 0` function.

An implementation **derives** from it and **overrides** each function:

```cpp
class BoxBackend final : public PhysicsBackend {
public:
  void step(WorldState &state) override;      // the real work
};
```

- `override` asks the compiler to check that this really replaces a base
  function. Misspell the name or change a parameter and it's an error instead
  of a silent new function that never gets called.
- `final` says nothing may derive from `BoxBackend`, which documents intent and
  lets the compiler skip the indirection when it knows the exact type.

## 3. How a virtual call works: the vtable

The compiler gives each class with virtual functions a hidden table of
function addresses (the **vtable**), and each object a hidden pointer to its
class's table. `backend->step(state)` becomes: follow the object's table
pointer, look up the `step` entry, call it.

Costs, in interview terms:

- one extra pointer per object, one table per class;
- an indirect call each time, which the compiler usually can't inline. Once
  per physics step this is nothing (nanoseconds against milliseconds); inside
  a loop over a million contacts it would matter, which is why the interface
  is "step the whole world", not "solve one contact".

## 4. Why the destructor must be virtual

```cpp
std::unique_ptr<PhysicsBackend> backend = std::make_unique<MujocoBackend>(...);
// later: backend is destroyed through a PhysicsBackend pointer
```

If `~PhysicsBackend()` weren't virtual, only the base part would be destroyed:
MuJoCo's model and data would leak (formally, it's undefined behaviour). Rule:
**a class meant to be used through a base pointer needs a virtual
destructor**.

## 5. Ownership with `std::unique_ptr`

The World **owns** its engine: it creates it, and the engine dies with the
World. `std::unique_ptr<PhysicsBackend>` says exactly that:

- exactly one owner; the object is deleted automatically when the owner goes
  away (no `delete` anywhere: this is **RAII**, "resource acquisition is
  initialisation", the core C++ habit of tying a resource's life to an
  object's);
- it can be **moved** (ownership handed over) but not **copied** (two owners
  would both delete it).

Why a pointer at all? The World must hold "some engine" whose size and type it
doesn't know when compiled. A pointer to the base class has a fixed size and
can point at any engine.

## 6. Copying: the rule of five and `clone()`

Our tests and the app copy Worlds (snapshots, reset). A `unique_ptr` member
makes the compiler refuse to copy, so copying is written by hand. The **rule of
five**: if a class needs a custom copy constructor, copy assignment, move
constructor, move assignment or destructor, think about all five. World's:

| Special function | What it does |
| --- | --- |
| copy constructor | copies settings and state, **clones** the engine |
| copy assignment | the same, onto an existing World |
| move constructor / assignment | `= default`: hand the engine pointer over |
| destructor | `= default`: the `unique_ptr` deletes the engine |

But how do you copy an object when you only have a base pointer and don't know
its real type? Ask it to copy itself: the **virtual clone** idiom.

```cpp
std::unique_ptr<PhysicsBackend> BoxBackend::clone() const {
  return std::make_unique<BoxBackend>(*this);   // knows its own type
}
```

**Strong exception guarantee.** World's copy assignment clones the engine
**first**, then changes its own members. If cloning throws (out of memory),
the World is unchanged rather than half-copied.

## 7. Slicing

Copying a derived object into a variable of the base type keeps only the base
part: the derived data is "sliced off". The base class makes its copy
constructor **protected**, so outside code can't write
`PhysicsBackend copy = *backend;` by mistake, while engines can still use it
inside `clone()`.

## 8. Alternatives an interviewer may ask about

| Option | How | Trade-off |
| --- | --- | --- |
| Virtual interface (chosen) | base class + `unique_ptr` | Engines chosen at run time from a scenario file; one indirect call per step |
| `std::variant<BoxBackend, MujocoBackend>` | a closed set, `std::visit` to call | No heap allocation and no vtable, copyable for free; but every engine is visible to every user, and adding one edits the variant |
| Templates (`World<Engine>`) | choose at compile time | Fastest, fully inlined; but the engine can't come from a file, and code using World must be templated too |
| `if (engine == Box) ... else ...` | branches in World | Simple for two cases; World grows engine details and every new engine edits it |

## 9. Testing through the interface: a fake

Because the World only knows the interface, a test can hand it a **fake
engine** that records what it was asked to do. P4.3's `FakeBackend` checks
the World's side of the contract (call order, tick counting, pusher driven
first, clones on copy) without any physics. Swapping a real dependency for a
stand-in like this is called **dependency injection**.

## 10. How to say it in an interview

- **C++ and systems:** "The World owns its physics engine through a
  `unique_ptr` to an abstract base class with a virtual destructor. Worlds must
  be copyable for snapshots, so I wrote the copy operations with a virtual
  `clone()`, cloning first for the strong exception guarantee, and defaulted
  the moves. The base copy constructor is protected to prevent slicing."
- **Game engines:** "Swappable subsystems behind an interface, with the call
  made once per frame or step, never per object, so virtual dispatch costs
  nothing measurable."
- **Robotics and simulation:** "Both engines read and write the same plain
  `WorldState`, so recording, replay and sensor export don't care which physics
  produced it; I verified the refactor byte for byte against the old code."
