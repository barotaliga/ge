# Agent skills

Each skill is a playbook, `.agents/skills/<name>/SKILL.md`, with `name` and `description` front matter and a
`.lessons/` directory the `skill-reflection` skill fills: one `<unix-timestamp>-<slug>.md` a lesson, read back with
`make lessons ARGS="<name>"`. `.claude/skills` and `.gemini/skills` are symlinks to this directory.

**The list, and when to load each, is in [AGENTS.md](../../AGENTS.md) § Skills**, the only one there is: a new skill is a
new directory and one line there (`- \`name\`: when, in a few words`), which `tools/check-agents.sh` holds. How a skill is written and kept
is in `skill-reflection`. The skills for people who play the games or build a game on the engine are elsewhere:
`consumer-skills/` and `games/shooters_edge/cli/skills/`.
