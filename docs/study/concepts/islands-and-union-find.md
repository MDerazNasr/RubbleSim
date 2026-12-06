# Islands and union-find

Used in: P5.6 (touching groups in the panel). Phase 7's metrics may reuse it.

## The contact graph

Draw every object as a dot and every contact as a line between the two dots
it joins. That is a **graph** (nodes and edges). Objects joined by a chain of
contacts form a **connected component**; physics engines call it an
**island**: a push on one object can travel through the chain to every other
object in the island, and nothing outside it is affected.

Engines use islands to:

- **sleep** a whole pile at once (it is only at rest when every object in it
  is), and wake it at once;
- **solve** islands separately (smaller problems, and in parallel);
- **debug**: "why did that crate move?" means "what is in its island?".

Static scenery and kinematic bodies (the pusher) don't join islands: two
crates both resting on the floor aren't pushing on each other through it,
because the floor can't move. Otherwise everything touching the floor would
be one island.

## Union-find (disjoint sets)

The standard way to find components while reading edges one by one:

- Each object has a **parent**; at the start, each is its own parent (a set
  of one). Following parents leads to the set's **root**, which names the
  set.
- **find(x):** follow parents to the root.
- **union(a, b):** find both roots; if different, make one the parent of the
  other. The two sets are now one.

Two cheap tricks make it nearly constant time per operation:

- **Path compression** (RubbleSim uses *path halving*): while walking up,
  point each node at its grandparent, so later walks are shorter.
- **Union by size or rank:** hang the smaller tree under the bigger. (RubbleSim
  hangs the higher root under the lower instead, which is simpler; with path
  halving it is plenty fast for thousands of objects. A test joins a chain of
  1,000 in the worst order.)

With both tricks, the cost is O(α(n)) per operation, where α is the inverse
Ackermann function: under 5 for any n you will ever see.

## Making the answer deterministic

Which object ends up as a root depends on the order of the unions. RubbleSim
numbers groups by walking ids in order and giving a group the next number
when its first (lowest-id) member is met, so the numbering depends only on
which objects are together, never on the order of contacts or on who became
the root. A test reverses the contacts and gets the same answer.

## How to say it in an interview

- **Robotics/simulation:** "Islands are connected components of the contact
  graph, ignoring static and kinematic bodies. They let you sleep and wake
  piles together and solve independent piles separately."
- **Game engines:** "Box2D and PhysX build islands every step with
  union-find or a graph walk; I show the island count and largest island in
  my debug panel."
- **General C++/algorithms:** "Union-find with path compression and union by
  rank is near-constant per operation. I number components by lowest id so
  the output doesn't depend on input order."
