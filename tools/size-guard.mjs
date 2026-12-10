#!/usr/bin/env node
// THE SIZE GUARD: a Claude Code PostToolUse hook (`.claude/settings.json`) on Edit, Write and
// MultiEdit. After a source file is written, it counts the file's lines: past 1000 it tells the agent
// to split the file by subject into files of 500 to 800 with the `split-big-files` skill; past 2000
// (the hard cap `tools/check-agents.sh` fails) it blocks with the same instruction, so the agent
// brings the file below 1000 before it goes on. A file carrying `agents:allow-large-file` (generated
// data, a vendored library) is let through, as the check lets it. The files it counts are the ones
// the check counts: .cpp, .hpp, .h, .mjs, .sh, .cmake and CMakeLists.txt.
//
//   hook          the tool call on stdin (the hook's use)
//   check <file>  the same verdict for one file, printed (for a person or a test)
//
// ge:summary Claude Code hook: a source file past 1000 lines after an edit is sent to the
// ge:summary split-big-files skill
// ge:keywords line-cap, big-file, split, refactor, hook, post-tool-use, size
// ge:keywords 1000-lines, 2000-lines
// ge:skill split-big-files
import { existsSync, readFileSync } from "node:fs";
import { basename, isAbsolute, relative, resolve } from "node:path";

const WARN = 1000;
const CAP = 2000;
const counted = (path) =>
  /\.(cpp|hpp|h|mjs|sh|cmake)$/.test(path) || basename(path) === "CMakeLists.txt";

// The verdict for one file: null when it is fine, else { lines, over_cap, message }.
export function verdict(path, root = process.cwd()) {
  if (!counted(path) || !existsSync(path)) return null;
  const text = readFileSync(path, "utf8");
  if (text.includes("agents:allow-large-file")) return null;
  const lines = text.split("\n").length - (text.endsWith("\n") ? 1 : 0);
  if (lines <= WARN) return null;
  const name = isAbsolute(path) ? relative(root, path) : path;
  const over = lines > CAP;
  const message = over
    ? `${name} has ${lines} lines, over the hard cap of ${CAP}: make agents-check and precheck fail ` +
      `on it. Load the split-big-files skill now and split it by subject into files of 500 to 800 ` +
      `lines, bringing ${name} below ${WARN}, before any other change to it.`
    : `${name} has ${lines} lines, past ${WARN}: the rule is files of 500 to 800 lines. Finish the ` +
      `change you are making, then load the split-big-files skill and split the file by subject ` +
      `(in its own PR); do not grow it further.`;
  return { lines, over_cap: over, message };
}

const mode = process.argv[2];
if (mode === "check") {
  const v = verdict(process.argv[3] ?? "");
  console.log(v ? v.message : "size-guard: ok");
  process.exit(v?.over_cap ? 1 : 0);
} else if (mode === "hook") {
  let input = "";
  process.stdin.on("data", (c) => (input += c));
  process.stdin.on("end", () => {
    let ev;
    try {
      ev = JSON.parse(input);
    } catch {
      process.exit(0); // not a tool call: nothing to judge
    }
    const file = ev?.tool_input?.file_path ?? ev?.tool_input?.notebook_path;
    if (!file) process.exit(0);
    const cwd = ev.cwd || process.cwd();
    const v = verdict(isAbsolute(file) ? file : resolve(cwd, file), cwd);
    if (!v) process.exit(0);
    const out = v.over_cap
      ? { decision: "block", reason: v.message }
      : { hookSpecificOutput: { hookEventName: "PostToolUse", additionalContext: v.message } };
    process.stdout.write(JSON.stringify(out));
    process.exit(0);
  });
} else {
  console.error("size-guard: want `hook` (a tool call on stdin) or `check <file>`.");
  process.exit(2);
}
