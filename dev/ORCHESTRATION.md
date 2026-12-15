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

## Sources

- https://support.claude.com/en/articles/14552983-models-usage-and-limits-in-claude-code
- https://code.claude.com/docs/en/costs.md
- https://codex.danielvaughan.com/2026/06/10/codex-cli-token-consumption-diagnosis-reduction-quota-drain-practitioner-toolkit/
- https://community.openai.com/t/tips-on-how-to-minimize-codex-usage/1384019
- https://discuss.ai.google.dev/t/google-ai-pro-antigravity-quota-shows-multi-day-lockouts-instead-of-5-hour-reset/130202
- https://arize.com/blog/how-cheap-models-changed-multi-agent-economics/
- https://www.morphllm.com/multi-agent-model-routing
- https://arxiv.org/pdf/2604.00073
