# PocketBase sync metadata (planned)

PocketBase connection settings and manual sync are available in the
PocketBase settings page. The current sync does not track physical deletions:
a record missing from one side may be copied back from the other. Different
records with the same numeric business key but different contents are
conflicts. Currency, account, category, payee, transaction and stock price
history conflicts can be resolved individually using local, remote or skip.
Split transactions are resolved as a group: the chosen transaction and all its
split details replace the other version, including removal of extra split
records. A split with tags cannot be removed by synchronization; tags
themselves are not synchronized as part of the split group. This explicit
conflict choice is the only exception to the no-physical-deletion policy.
PocketBase's batch API must be enabled by an administrator for uploading a
split group. PocketMMEX administrator setup enables it while retaining the
instance's existing limits. The request and body-size limits must accommodate
the entire group; the client never divides a group into non-atomic batches.
Investment-linked transaction conflicts are skipped; conflicts in other
collections are reported and left unchanged. A local stock transaction with
one link, one share record and commission splits can be uploaded atomically
when the remote group is absent and the transaction is absent or identical.
Identical existing groups are left unchanged. Other commission split groups
are skipped: their split records reference a share ID rather than a transaction
ID, and differences cannot yet be safely resolved as a group.
Account resolution requires the selected currency to match on
both sides; synchronize currencies first. Remote accounts with a missing or
invalid initial date, invalid optional dates or values that cannot round-trip
through the desktop model are left unchanged. Category resolution checks for
missing parents and cycles. Transaction resolution requires referenced accounts,
currencies, payees and category ancestry to match on both sides. A chosen
transaction version includes its soft-deleted or restored state. Date-only
transaction dates represent noon, but distinct times are compared separately.
Newly imported or uploaded transactions also require matching referenced
records; synchronize and resolve those records first.
Self-transfers are accepted only for transactions with a valid investment
link; ordinary self-transfers remain unsupported.
For conflict detection, floating-point fields differing by at most four
adjacent double-precision values compare equal; integer fields remain exact.
Stored values are not rounded, and conversion and concurrent-change checks
remain exact. Conflict dialogs show the original values in formatted JSON.
Investment sync continues independent steps after conflicts are skipped, but
does not run steps whose prerequisites have unresolved conflicts or skipped
records. The result lists those steps. Transaction sync reports the ID and
reason for each unresolved or skipped transaction or split group. Some of
these are safety checks, not conflicts that can be resolved by choosing local
or remote. Transport or database failures stop the sync; changes already
applied are not rolled back.
Back up both databases and stop other clients before resolving conflicts.
The client rechecks both versions, but PocketBase's record API does not provide
an atomic compare-and-swap, so another writer can still race with the update.
The PocketMMEX administrator setup owns initialization of the PocketBase
schema and its `MMEX_SCHEMA_VERSION` marker. Desktop sync currently does not
initialize or verify that schema. Use the PocketMMEX setup on a fresh instance
before syncing and back up existing instances before changing their schema.

The row-level sync metadata belongs to each MMEX database file, not to the
reference schema repository and not to ordinary `SETTING_V1` preferences. Four
small internal tables are planned:

- `MMEX_SYNC_CHANGE`: one pending local insert/update/delete per collection and
  MMEX business key. SQLite triggers record these changes in the same
  transaction as the source row.
- `MMEX_SYNC_ROW_STATE`: last acknowledged PocketBase `updated` value and local
  sync confirmation for each collection/business key.
- `MMEX_SYNC_CURSOR`: per-collection incremental pull cursor, ordered by
  PocketBase `updated` plus PocketBase record ID; pull pages overlap slightly
  and deduplicate by MMEX business key.
- `MMEX_SYNC_CONFLICT`: unresolved row-level conflicts, with local and remote
  versions retained until the user chooses a winner.

PocketBase `updated` is remote version information, not a replacement for local
dirty tracking. The current implementation matches numeric table primary keys;
using SUID across clients requires a shared identity and migration contract.
Deletes require durable
tombstones. Full initial pull establishes the first row states; later pulls use
the collection cursor. These tables are planned and have not been added yet.
