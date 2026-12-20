# Survey and Design

Use **`$survey-design-release`** for this mod's release planning, status, feature freeze,
Skydive and fallback playtests, evidence review, release media, publication and announcements.
Read the [skill](.agents/skills/survey-design-release/SKILL.md) directly if it isn't listed.
Use the current [release handbook](dev/RELEASING.md) over historical handoff instructions.

- “Release status” is a read-only request. “It's time for a release” starts preparation.
- “Start release testing” generates the Skydive copier, numbered prompts under 800
  characters with captures included, the regular-agent fallback and player checklist.
- “Feature freeze” starts stabilization. “Ship it” runs the final gate and follows the
  user's authorization for the named release and destinations. Discord delivery is separate.

Run `.\release.bat` from this repository root. Preserve ongoing feature work and the chosen
candidate version. Ordinary development and documentation edits do not trigger a release.
