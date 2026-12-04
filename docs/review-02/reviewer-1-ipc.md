# Review 02 — reviewer 1: plugin IPC, restore epoch, idle cost (B)

Read-only; nothing built or run. Audio thread found clean (no allocation, lock or unbounded loop).

Worst-case reply (structural estimate from the codec): memory field 384,874 B + bank field 645,776 B ≈ 1.03 MB; ~12,288 small heap vectors per encode, no reserve. Truly idle polls return before encoding (Plugin.cpp:750-752) but still allocate 3–4 IMessages per 50 ms tick.

1. DEFECT (perf) — navigation re-sends the whole graph (Plugin.cpp:750-755, 871). Cursor/page changes re-encode ~1 MB; automating Next at the poll rate ≈ 20 MB/s. Fix: when known==revision, reply with cursor and page only.
2. DEFECT (perf) — every editor edit is serialized twice (Plugin.cpp:278 + 864): editMemory sends, then pollEditor asks with the old revision. Fix: drop the pollEditor call in editMemory.
3. RISK — inbox `latest_` never reset (BankMemoryEdits.h:149,163,166; Plugin.cpp:955,1129). Processor re-created with controller kept → replies dropped; after setComponentState editor stays read-only. Fix: reset in discard(), call from connect/disconnect, or add a per-instance nonce.
4. RISK — a stale pre-restore reply can land after setComponentState (BankMemoryEdits.h:163,170); visual only. Fix: floor_ = latest_ in discard().
5. RISK — bank selection survives restore by record id (EditorModel.h:130-138,156,844; ChordsGui.h:2458-2459); APPEND then adds an unrelated chord. Fix: clear bankSelected, bankPage, pendingBankSave_ on graph replacement.
6. RISK — failed setState leaves the epoch odd → plugin silent (Plugin.cpp:379-380); unreachable today because readState validates. Fix: validate before the first increment or always do the second.
7. NIT — no try/catch around large allocations in host callbacks (Plugin.cpp:243,271,753-755).
8. NIT — a Next/Prev press can be dropped between publishing memory and the navigation word (Plugin.cpp:715-716).

Assumptions to falsify: hosts deliver IMessages synchronously (2, 4); some host re-creates the processor but keeps the controller (3); no host cap on IMessage size below ~650 KB.
