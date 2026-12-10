# Data validation: checking files the way their reader will

*Used in P9.11 (export checks), building on P9.7 to P9.9.*

## The problem

An exporter can be wrong in ways that its own tests never see. A field
might be renamed in one file but not in the next. An object might appear
in the mask but be missing from the poses. A value might be written low
byte first. The person who finds out is whoever **reads** the data later,
often months later, when training a model on it fails for reasons that
are hard to trace.

The fix is to check the output **as a reader would**, separately from
the code that wrote it.

## Three layers of checks

1. **Presence.** Every file the metadata promises exists and isn't empty.
2. **Schema.** Each file has the expected structure: every required
   field is present and holds the right kind of value (text, a whole
   number, three numbers, a list...). A *schema* is that description of
   the expected structure. Standards such as JSON Schema write it as a
   file of its own. We write it as small tables in C++, `{name, kind}`
   pairs, which is enough for our three file types and needs no extra
   library.
3. **Consistency.** The files agree with each other and with physics:
   - every value in the object mask is an object in the poses;
   - every contact names objects that exist;
   - each `frame_id` matches the frame's file name;
   - normals and quaternions have length 1;
   - impulses are 0 or more.

   No single file can show these problems; you only find them by reading
   two files together.

Each problem found is a sentence naming the file, the item and the
field, so it can be fixed without a debugger, e.g. "frames/contacts/
frame_0600.json [0]: contact_normal isn't unit length".

## Self-checking exports

The export run checks its own folder after writing it, and fails if
anything is wrong. `--check-export DIR` runs the same check on any folder,
for example one that was copied, edited or downloaded.

To prove the checker works, a test damages copies of a good export, one
kind of damage per copy, and confirms each problem is found and named.
This is the same "plant a bug" idea we use for code, applied to data.

## Measuring the cost

Every file's time to make and write, and its size, go into
`export_stats.csv`. This shows where export time goes. In a Debug build,
compressing the PNGs costs much more than writing the JSON. It also shows
what each output costs to store.

## How to say it in an interview

> "Every export ships with metadata and checks itself on the way out:
> files present, each JSON file against a schema, then cross-file
> consistency — every instance-mask id exists in the pose file, every
> contact references real objects, frame ids match file names, normals
> and quaternions are unit length. Problems come back as readable
> sentences. I proved the checker by corrupting copies of a good export
> in seven different ways and checking each was caught. Per-file timing
> and sizes go into a CSV, so export cost is measured, not guessed."
