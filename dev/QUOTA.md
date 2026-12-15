# Provider quota ledger

Append one line per lockout or probe result. Before a wave, skip any provider whose reset time is still in the future. See ORCHESTRATION.md, "Provider availability and fallback".

| When (CST) | Provider | Model / tier | Result | Resets (CST) |
|---|---|---|---|---|
| 2026-12-15 ~01:00 | Antigravity | Neon medium | locked ("64h") | ~2026-12-17 |
| 2026-12-15 09:33 | Antigravity | all Neon/Carbon/Hydrogen tiers | locked after at most 1 call per tier | 2026-12-17 ~23:30 |
| 2026-12-15 09:40 | Antigravity | all 11 combos incl. Hydrogen low/xhigh, Neon xhigh | each answered at most once, then locked; same reset | 2026-12-17 ~23:30 |

Note: the Gemini app's "Usage limits" page (Pro plan: 0% current, 6% weekly, weekly reset 2026-12-16 09:11) is a **different limit**. Its reset time doesn't match Antigravity's lock, so it can't be used to check whether Antigravity is open.

Gemini CLI (checked 2026-12-15): no longer serves AI Pro accounts (moved to Antigravity CLI on 2026-06-18, which shares the Antigravity quota). Allowed ways to automate: paid Gemini API key, Vertex AI, or Code Assist Standard. Never point third-party tools at Gemini CLI or Antigravity sign-in tokens (against Google's terms; accounts have been banned for it).
