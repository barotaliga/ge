# gen3-bsp47-aas8-recordings: audit

Auditor: the reader thread of this topic, after round 2. Date 2026-12-19. Our side: the 15 code
files and the change list copied for the audit; the change list's lines were read first, each
file whole after. The reference was read beside them, and the similarity tool was run over our 15
files against the reference's engine parts (bot library, common code, server, client) as a first
pass. Its report stayed in the auditor's container.

Summary: no resemblance in the lines this work added or changed. The tool flagged two places,
both in lines this work did not change (see 6 and 12). The verdicts below cover the files' whole
text, with the added lines read most closely.

## 1 kits_brush_read.cpp

no resemblance (read). The added lines accept version 47 in the 46 family and pass the version
on. The split, the names and the messages are ours.

## 2 kits_brush_read_v46.cpp

no resemblance (read). The only change keeps the header's version in the map. The reading of
lumps and records follows the format's own order, as it must.

## 3 kits_gen3_aas.cpp

no resemblance (read). The version 8 area-settings lump as its own lump entry with two record
sizes, the marks chosen per version, and the header mask applied for versions other than 4 are
our own design. The numbers in it (record sizes 28 and 32, the steepness at byte 28, the mask)
are fixed by the format.

## 4 kits_gen3_aas.hpp

no resemblance (read). The marks record with its per-version bits, the steepness field and the
comments are ours. The contents bits 1024 and 2048 are format values.

## 5 kits_gen3_aas_cache.cpp and kits_gen3_aas_cache.hpp

no resemblance (read). The record layout read follows the file format: the field order is the
file's. The names, the checks and their messages, and the split into functions are ours.

## 6 kits_gen3_aas_route.cpp

no resemblance in this work's lines (read):
- The per-area table of goal runs, worked out once from each way in to the area's first way out,
  is our own data layout. It is a separate table looked up only when the area is the goal.
- The round-up done by comparing the truncated value with the float, the double-precision length
  behind one condition, and the steepness constant kept beside the factors are our own.
- The do-not-enter-large bit is our own value (it differs from the reference's).
The floods themselves (their order of checks, the queue with a waiting mark, the portal flood)
are older lines of the file, from before this work. They follow the order of tests that the
behaviour needs, and their numbers are behaviour (0.33, 1.3, 1, 19). The tool passed this file.

## 7 kits_gen3_aas_route.hpp

no resemblance (read). The comments describe behaviour in our words, and the added flag value is
ours.

## 8 kits_gen3_botmap_clusters.cpp

no resemblance (read). The change uses the per-version marks.

## 9 kits_gen3_delta.cpp

no resemblance (read). The change vector's write and read follow the bit order the format fixes:
a form bit; then the vector as whole bytes and the leftover bits, or the row index; then the
values in table order. Beyond that order they are our own: one table-driven codec for any record
whose table is handed in, a common-row table handed in as data and matched on every bit, the
value writer split out and shared with the counted form, and the damaged mark on an index past
the table. The reference holds and matches its table of common vectors differently.

## 10 kits_gen3_delta.hpp

no resemblance in this work's lines (read). The added struct for common vectors and the two
declarations are ours. The similarity tool reported a FAIL on the file as a whole (structure
0.47, names kept 0.02, numbers 0, comments 0). It matched the shape of a long list of paired
write and read declarations with record and field-table arguments, and the field record's three
members (a name, a position, a bit count). All of those lines are older than this work, and the
reference shares them with the GPL-2.0-or-later third-generation source the kit was written from
before this topic. So they are not a trace of the GPL-3.0 reference. If the kit wants the FAIL
cleared anyway: keep the field names for traces in a separate table, and group the declarations
by record form rather than as write and read pairs.

## 11 kits_gen3_demo_file_impl.hpp

no resemblance (read). The changed lines take the longest block from the game's limits, and the
message is now generic.

## 12 kits_gen3_server_message.hpp and kits_gen3_server_message_impl.hpp

no resemblance in this work's lines (read). The limits record, read from the game's records at
compile time, is our own design. The similarity tool gave a WARN on the snapshot reader
(structure 0.25, names 0, numbers 0, comments 0). That function is older than this work, and its
order is mostly the wire's order of fields, with the checks of a delta base in the order the
behaviour needs. Like 10, it matches code the reference shares with the GPL-2.0-or-later
third-generation source. Nothing to change for this topic.

## 13 kits_gen3_labs_gen3_formats_lab.cpp

no resemblance (read). It is a lab over our readers, and the tool passed it.

## Note on the crossing folder

The audit copy came as a folder of code inside the crossing folder, which holds only Markdown by
rule. The guard reported it, and the auditor removed the folder once the audit was written (the
code is still on the implementer's branch).
