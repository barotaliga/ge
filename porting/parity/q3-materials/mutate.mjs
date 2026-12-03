// Copyright (C) 2026 the gameengine2 authors (GPL-2.0-or-later)
//
// A DAMAGED SET OF SCRIPTS for the material parity check (run.sh; a working-area tool,
// porting/README.md): one script of the list, picked by the round's seed, with one to three
// small injuries, written into the out folder under its own name; the list is printed again with
// that script's path replaced. What was done is written to <out>/what.txt.
//
//   node mutate.mjs <scripts list> <out folder> <round>
//
// The injuries are the ones a hand-edited script has: a word dropped, a word doubled, two words
// swapped, a word replaced by another of the same script, a line joined to the next, a line
// broken before a word. Each is small enough that no definition grows past eight stages.
//
// ge:summary Damages one script of a list by a seeded stream for the material parity check
// ge:keywords parity material shader-scripts damaged mutate seeded working-area
// ge:skill brush
import { mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { basename, join } from 'node:path';

const [listPath, outDir, round] = process.argv.slice(2);
if (!listPath || !outDir || !round) {
  console.error('mutate: usage: node mutate.mjs <scripts list> <out folder> <round>; next: pass the three');
  process.exit(2);
}

// A small seeded stream: the same round gives the same damage.
let state = (Number(round) * 2654435761) >>> 0;
function draw() {
  state = (state + 0x6d2b79f5) >>> 0;
  let t = state;
  t = Math.imul(t ^ (t >>> 15), t | 1);
  t ^= t + Math.imul(t ^ (t >>> 7), t | 61);
  return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
}
const below = (n) => Math.floor(draw() * n);

const paths = readFileSync(listPath, 'utf8').split('\n').filter((l) => l.length > 0);
const victim = below(paths.length);
// Lines of words; a comment line is kept whole as one word.
const lines = readFileSync(paths[victim], 'latin1')
  .split('\n')
  .map((line) => line.replace(/\r$/, ''))
  .map((line) => (line.trim().startsWith('//') ? [line.trim()] : line.split(/[ \t]+/).filter((w) => w.length > 0)));
const filled = () => lines.map((l, i) => (l.length > 0 && !l[0].startsWith('//') ? i : -1)).filter((i) => i >= 0);

const done = [];
const injuries = 1 + below(3);
for (let k = 0; k < injuries; ++k) {
  const rows = filled();
  if (rows.length < 2) break;
  const row = rows[below(rows.length)];
  const words = lines[row];
  const at = below(words.length);
  switch (below(6)) {
    case 0:
      done.push(`line ${row + 1}: dropped '${words[at]}'`);
      words.splice(at, 1);
      break;
    case 1:
      done.push(`line ${row + 1}: doubled '${words[at]}'`);
      words.splice(at, 0, words[at]);
      break;
    case 2:
      if (words.length > 1) {
        const a = Math.min(at, words.length - 2);
        done.push(`line ${row + 1}: swapped '${words[a]}' and '${words[a + 1]}'`);
        [words[a], words[a + 1]] = [words[a + 1], words[a]];
      }
      break;
    case 3: {
      const from = lines[rows[below(rows.length)]];
      const other = from[below(from.length)];
      done.push(`line ${row + 1}: '${words[at]}' replaced by '${other}'`);
      words[at] = other;
      break;
    }
    case 4:
      if (row + 1 < lines.length) {
        done.push(`line ${row + 1}: joined to the next`);
        lines.splice(row, 2, words.concat(lines[row + 1]));
      }
      break;
    default:
      if (at > 0) {
        done.push(`line ${row + 1}: broken before '${words[at]}'`);
        lines.splice(row, 1, words.slice(0, at), words.slice(at));
      }
  }
}

rmSync(outDir, { recursive: true, force: true });
mkdirSync(outDir, { recursive: true });
const damaged = join(outDir, basename(paths[victim]));
writeFileSync(damaged, lines.map((l) => l.join(' ')).join('\n') + '\n', 'latin1');
writeFileSync(join(outDir, 'what.txt'), `${basename(paths[victim])}: ${done.join('; ') || 'nothing'}\n`);
paths[victim] = damaged;
console.log(paths.join('\n'));
