# Read-only conversation filing review (proposal)

Target: `Ashtray-Archer/autofile-chatgpt-threads@110341c5bc29dd6805efb16349de52c2951e8a41`
with `fuego-ironworks/takeout-svm@776f7730cee89bc6fb8151c9fa985c157f1d5652`.
This additive experiment must not write to ChatGPT, create an approval digest,
or submit a move intent. No live transport is included. The native C snapshot
wraps the existing `af_list_projects` and `af_get_thread` with a GET-only
transport and writes metadata, not response bodies. Discard any output unless
its return code is AF_OK and the JSON completion marker is true. The enclosing
caller must authenticate the transport and establish workspace/source ownership;
this module cannot prove that an exported archive belongs to that workspace.
Project capacity is 256; a larger inventory must fail rather than truncate.
Keep the actual snapshot, thread IDs, policy, corrections, scores, models,
source files and ledger outside version control. Use a private output directory
with mode 0700; don't upload results to public CI or GitHub.

## Source and scoring contracts

Reuse the existing ChatGPTExporter offline importer and independent verifier at
`95b22de048f1d9496a456f67cd4b81c9f3f92dd1`, followed by `topic_exporter.pi`
(or the verified shard and `topic_passages.pi`) at the pinned Takeout-SVM
revision. Follow its `topic-experiment.md`, one version per conversation and
one chronological partition per conversation. No other exporter is included.
The passage file has `id,conversation,source,date,split,user,assistant` TSV
columns. The source locator identifies the hash, conversation, user/assistant
nodes and, for the archive path, archive and member hashes. This adapter
checks locator identities and the upstream passage-ID derivation; it does not
re-verify original archive bytes. The original archive verification is a
required precondition, not implied by a well-formed locator. Manually copied
transcripts without live IDs are quarantined; never infer identity from title.

Use the existing `topics.pi` to fit the topic planes and produce a COMPLETE
receipt. The caller must supply a trusted native `infer` binary hash, a model,
and a receipt directory; source kind and encoder/plane hashes are checked.
The binary is invoked exactly as `infer --planes MODEL PLANES TEXT_FILE 1`.
Use only a local, trusted scorer and run in a network-disabled private
workspace. `user-corrected.planes` is the default; select `initial` explicitly
when no corrected plane exists. This path is TSVMREP1 only: it does not score
mxbai planes or use top-k forced proposals. The evaluation's `decisions.tsv`
contains held-out results only; it is not a complete production filing ledger.
Training-passage and scoring-passage hashes are recorded separately. A receipt
is a provenance record, not an authenticated signature or evidence of quality.

## Policy and review

A policy is JSON with schema=1, kind (`synthetic` or `private`), workspace
fingerprint, and topics mapping each trained topic exactly to a Project ID or
null (unmapped). The mapping must be explicitly reviewed; project names may
collide and are display metadata only. No automatic name matching.

Aggregate user-only decisions by user node, not assistant reply branch. Require
one topic with >=2 positive distinct turns and >=2/3 support, no other positive
topic, and zero unscoreable turns. A thread lookup must return the exact ID;
reject non-Project GPT associations; destination must exist and be writable.
A known already-filed thread is a no-op proposal. Missing/ineligible threads
or missing/read-only destinations abstain. Every ledger row includes a source
revision, per-turn raw scores and proposal flags, counts, hashes of policy and
snapshot, scorer provenance, current Project and destination, reasons, and
`execute:false`. Scores are not probabilities; the coverage rule is provisional
and uncalibrated. This is a conservative assignment policy, not a second model.

Corrections are append-only JSONL events with `thread_id`,
`prior_assignment_sha256`, `action` (`choose` or `reject`),
`destination_project_id` (null for rejection), and `reason`. They replay against
an exact base and snapshot, including multiple successive corrections if each
uses the previous digest. A human can select an existing writable Project even
when topic evidence is ambiguous, but cannot override missing identity or
ineligible destination. Original scoring reasons remain as diagnostics.
Corrections do not authorize movement, and do not automatically become
training labels. Separately reviewed passage-level positive/negative labels
may be submitted to Takeout-SVM's existing fit-only correction mechanism;
never promote holdout rows into fit during a reported evaluation.

```
python3 filing-review/assign.py --passages PRIVATE/passages.tsv \
  --receipt-dir PRIVATE/evaluation --model PRIVATE/model \
  --infer /absolute/path/to/infer --infer-sha256 TRUSTED_SHA256 \
  --snapshot PRIVATE/snapshot.json --policy PRIVATE/policy.json \
  --output PRIVATE/assignments.jsonl
```
Add `--corrections PRIVATE/corrections.jsonl` and use a new output filename to
replay. Output file creation is exclusive. There is no execute flag.

## Verification

`ICK=/absolute/path/to/qualified/ick tests/filing-review/run-fixture.sh` links
against the actual adapter sources and uses a synthetic HTTP transport. It then
executes the assignment tests with a deterministic infer-output test double.
The stand-in returns fixed topic decisions only; it is not semantic evidence.
The separate `abi_stub.c` is strictly a test double for host link/smoke when
adapter sources are unavailable; never use it in a production build.

Before live use: acquire a verified original export with thread identities,
retrieve a same-workspace Project catalog and exact thread snapshots with the
existing authenticated read-only transport, review topic-to-ID mapping, fit
and measure held-out performance on distinct original conversations (precision,
coverage, false destination and abstention rates), and rerun the fixture with
real pinned adapter and native scorer. A subsequent *separate* reviewed change
would be required even to introduce a controller that can produce move intents.
No authentication or live move is part of this patch.
