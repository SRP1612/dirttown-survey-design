# Orchestration and usage strategy

Agreed 2026-12-14. Goal: stretch the Claude, Codex (ChatGPT) and Antigravity (Gemini Neon) quotas.

## Why usage drains

- Every turn resends the whole context, so long threads cost the most. Cost grows with context size, not with message count.
- Reasoning effort is the biggest dial you control. Extra tools and MCP servers add overhead too.
- Subagents and delegates draw from the same pool, keep their cache for less time, and start cold, so they re-derive context the parent already has.
- Splitting work between an expensive planner and cheap executors helps only on multi-step, well-specified work. A single agent is often cheaper.
- Every provider has a weekly cap behind its 5-hour window. Antigravity's weekly lockouts can last days.

## Roles

| Pool | Role | Default settings |
|---|---|---|
| Claude Opus (main thread) | Orchestrator: plan, review, small edits done inline | medium effort |
| Claude Haiku/Sonnet subagents | Search, exploration, mechanical sweeps | Haiku unless judgment is needed |
| Codex | Bounded implementation with a written spec | `gpt-6.1-terra`, low/medium effort, default tier (never `priority`) |
| Gemini Neon (Antigravity) | Reserve: second opinions, reading large context | `thought_level: medium`; never the "Orchestrator" variants |

## Rules

1. **Small work stays inline.** Delegate only self-contained tasks big enough to justify a cold start.
2. **One delegate at a time** unless the pieces really are independent.
3. **Tight briefs:** list the files, acceptance criteria and what not to touch, and ask for a report of 10 lines or fewer.
4. **One reviewer per change, chosen by risk.** No reviews from several providers on small diffs.
5. **New task, new thread.** Carry state in `dev/HANDOFF.md` instead of in one long thread.
6. **Check budgets at session start** with `/usage` (Claude) and `/status` (Codex). Route away from any pool under ~25% of its weekly limit.
7. **Spend order:** Claude, then Codex, then Gemini (its lockouts hurt most).

## Gemini (Antigravity) quota: what we actually observed (2026-12-15 09:33 CST)

Probed each model/tier with a one-line "reply OK" task:

| Variant | Result |
|---|---|
| Neon high | OK on first call, then **locked** on the second |
| Neon xhigh | OK on first call (untested again) |
| Neon low | locked (it had worked earlier the same day) |
| Neon medium, Carbon low/medium/high, Hydrogen medium/high | locked |

Every lock said "Individual quota reached ... Resets in ~62h" with the **same** reset time (about 2026-12-17 23:30 CST).

**Conclusion:** this is not a separate pool per thinking tier. It is one account-wide weekly lockout. A tier that has not been used yet lets through roughly one request before the lock reaches it, which is why it *looked* like medium was limited and low was not. The Gemini usage page (0%/6%) does not show this lockout, so don't trust it.

## Provider availability and fallback (applies to every wave)

1. **Pre-flight probe before a wave assigns Gemini work:** send the same tier **two** tiny probes in a row. Only a second success counts as "open", because the first call can get through even when the account is locked.
2. **Ledger:** record every lockout in `dev/QUOTA.md` (provider, model/tier, time, reset time). Before probing, skip any provider whose recorded reset is still in the future.
3. **Automatic fallback without asking**, because waves must not stall:
   - Gemini task fails with "Individual quota reached" → re-run the same brief on Codex `gpt-6.1-terra` medium (a review role goes to Claude Sonnet instead if Codex wrote the code under review).
   - Codex rate-limited → Claude Sonnet subagent.
   - Claude near its limit → update HANDOFF.md and stop ([[handoff-before-limit]]).
4. **Gemini briefs must commit WIP early** (they already should, per NEXT_WAVE.md), so a lockout mid-task loses at most one step, and the fallback delegate continues from the branch.
5. **Tier:** medium is still the default for Gemini. Tier does not protect quota (see above), so if medium is locked, the others are too. Don't cycle through tiers looking for an open one.
6. **Wave mix:** each wave assigns tasks to providers based on the probe and ledger result at wave start: Claude orchestrates, Codex implements, Gemini reviews or reads large context *when open*. A locked provider's tasks move down the fallback chain, and the wave keeps going.

## Gemini app packets (the user sends them by hand)

The Google AI Pro **app** quota is separate from Antigravity's quota and agents can't use it. To use it, each wave
asks whether a review, large-context read or research question can go out as a packet in `dev/gemini_app/` (see the
README there). The user builds the bundle, sends it in the Gemini app and saves the answer; the next agent checks the
answer against the code before acting on it. Packets cost no Claude, Codex or Antigravity quota and run alongside
the wave. Never automate the Gemini website or reuse its sign-in outside Google's own apps.

## Sources

- https://support.claude.com/en/articles/14552983-models-usage-and-limits-in-claude-code
- https://code.claude.com/docs/en/costs.md
- https://codex.danielvaughan.com/2026/06/10/codex-cli-token-consumption-diagnosis-reduction-quota-drain-practitioner-toolkit/
- https://community.openai.com/t/tips-on-how-to-minimize-codex-usage/1384019
- https://discuss.ai.google.dev/t/google-ai-pro-antigravity-quota-shows-multi-day-lockouts-instead-of-5-hour-reset/130202
- https://arize.com/blog/how-cheap-models-changed-multi-agent-economics/
- https://www.morphllm.com/multi-agent-model-routing
- https://arxiv.org/pdf/2604.00073
