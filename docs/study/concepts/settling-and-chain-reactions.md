# Settling and chain reactions

Used in: P7.12 (stack collapse), P7.15 (scenario metrics), Phase 8
benchmarks.

## The problem

Knock over the first domino and the rest follow, one after another, then a
tower comes down. How long did that take? "When it stops" sounds obvious,
but a simulation never quite stops: numbers jitter by tiny amounts, and a
crate can pause on an edge before it tips over.

## When is something "moving"?

Pick **thresholds**: an object counts as moving if it travels faster than
5 cm/s or turns faster than 0.5 rad/s (about 30° a second). Below that is
jitter, not motion. Both matter: a domino tipping over in place hardly moves
its centre at first but turns quickly.

Only **free** objects count: not walls (static) and not the robot's blade
(kinematic: we drive it, so its motion isn't part of the reaction).

## Start, end and the hold

- **Start:** the first moment anything free moves (here, when the blade
  touches the first domino).
- **End:** the last moment anything moved, but only confirmed once
  **nothing has moved for a hold time** (0.5 s). Without the hold, a crate
  pausing on an edge would end the count too early.
- **Settling time** = end − start.

## Why not use the engines' sleep flags?

Our box engine puts objects to sleep after 0.5 s below a speed (P3.13), and
MuJoCo has its own sleep. But each engine decides differently, so "asleep"
doesn't mean the same thing on both. Measuring from velocities, with our
own thresholds, gives one definition for every engine: the metric compares
engines fairly.

## How many moved

Each free object's starting position is remembered; one that ends more than
5 cm away **moved**. "18 of 18 objects moved" says the chain reaction
reached everything, not just the first domino.

## Chaos

Contact-rich scenes are **chaotic**: a tiny change grows. Stopping the
blade at 1.7 s instead of 1.9 s still topples all 18 objects, but settling
takes 4.1 s instead of 4.8 s. Determinism (Phase 6) makes each run exactly
repeatable; it doesn't make the outcome insensitive to its inputs. So a
benchmark reports the exact scenario and drive with its numbers.

## The full set of scenario metrics (P7.15)

Every scenario run ends with the same report, in every mode:

| Metric | How it's measured | What it tells you |
| --- | --- | --- |
| Object count | free and static objects at the start | the size of the problem |
| Contact pairs | touching pairs now, and the peak with its time | how crowded it got, and when |
| Displacement | straight-line distance of each free object from its start: total, mean, most (and which) | how much the robot disturbed |
| Contact graph density | links between free objects ÷ n(n−1)/2; also links per object (2 × links ÷ n) | how packed together the pile is |
| Settling time | first to last motion (above) | how long the reaction lasted |
| Path cleared | free and cleared share of the path (P7.11) | did the task succeed |

**Pairs, not contact points.** MuJoCo reports a crate on the floor at up to
four points; that's one touching pair. Pairs are sorted lower id first and
duplicates removed.

**Density in plain words.** Each object is a dot; each touching pair of free
objects a line. Density is the share of all possible lines that exist: 18
objects allow 153; 10 lines is 0.065. Links per object (1.11 there) is
easier to picture: on average each crate touches about one other.

**Straight-line displacement** undercounts an object that went out and came
back. It answers "how far from where it started", which is what the floor
map cares about.

## How to say it in an interview

> "I time settling from velocities, not engine sleep flags, so it's
> comparable across engines: free objects only, linear and angular
> thresholds, start at the first motion, end at the last, confirmed after a
> quiet hold so a pause doesn't end it early. I also count how many objects
> ended up displaced, to show how far the reaction spread."
