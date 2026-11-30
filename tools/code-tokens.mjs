// The C and C++ token reader the code-comparison tools share (tools/resemblance.mjs, the tree-wide
// audit, and tools/similarity.mjs, the per-function gate a lift or a clean room passes): a lexer
// that keeps each token's kind and line and each comment's words, number literals in one canonical
// form, the words a comparison drops or keeps, and winnowing (k-gram hashes, the smallest of each
// window) so a match survives reformatting and renaming.
//
// ge:summary Shared C/C++ lexer and winnowing fingerprints for the code-comparison tools
// ge:keywords lexer, tokens, winnowing, fingerprint, clone-detection, similarity, resemblance
// ge:skill clean-room
// ---- the lexer: one token list per file, each token with its line -------------------------
export const DROP = new Set([
  "const", "constexpr", "consteval", "static", "inline", "noexcept", "auto", "register", "extern",
  "volatile", "std", "this", "typename", "template", "mutable", "explicit", "override", "final",
  "public", "private", "protected", "virtual", "friend", "namespace", "using", "restrict",
  "[[nodiscard]]", "nodiscard", "maybe_unused",
]);
export const KEEP = new Set([
  "if", "else", "for", "while", "do", "return", "break", "continue", "switch", "case", "default",
  "sizeof", "goto",
]);
export const ZERO = new Set(["NULL", "nullptr", "false", "qfalse"]);
export const ONE = new Set(["true", "qtrue"]);
export const WORD_SPLIT = /[A-Z]?[a-z]+|[A-Z]+(?![a-z])|\d+/g;
export const fold = (id) => id.toLowerCase().replace(/_/g, "");

export function canonNumber(t) {
  let s = t.replace(/['_]/g, "").replace(/(?<![xX][0-9a-fA-F]*)[fFlLuU]+$/, "").replace(/[uUlL]+$/, "");
  const v = /^0[xX]/.test(s) ? parseInt(s, 16) : /^0[0-7]+$/.test(s) ? parseInt(s, 8) : Number(s);
  return Number.isFinite(v) ? String(v) : s;
}

export function lex(text) {
  const toks = []; // {k: kind, v: value, line}
  const comments = []; // {w: word, line}
  let i = 0;
  let line = 1;
  const n = text.length;
  const pushWords = (s, l0) => {
    let l = l0;
    for (const part of s.split("\n")) {
      for (const w of part.toLowerCase().match(/[a-z][a-z0-9']+/g) ?? []) comments.push({ w, line: l });
      l++;
    }
  };
  while (i < n) {
    const c = text[i];
    if (c === "\n") { line++; i++; continue; }
    if (c === " " || c === "\t" || c === "\r" || c === "\f" || c === "\\") { i++; continue; }
    if (c === "/" && text[i + 1] === "/") {
      const e = text.indexOf("\n", i);
      const end = e < 0 ? n : e;
      pushWords(text.slice(i + 2, end), line);
      i = end;
      continue;
    }
    if (c === "/" && text[i + 1] === "*") {
      const e = text.indexOf("*/", i + 2);
      const end = e < 0 ? n : e + 2;
      const body = text.slice(i + 2, end - 2);
      pushWords(body, line);
      line += (body.match(/\n/g) ?? []).length;
      i = end;
      continue;
    }
    if (c === "#") { // preprocessor: an include says nothing; the rest is tokenized
      const m = /^#\s*(include|pragma|if|ifdef|ifndef|endif|else|elif|undef|error|line)\b[^\n]*/.exec(text.slice(i, i + 400));
      if (m) { i += m[0].length; continue; }
      i++;
      continue;
    }
    if (c === '"' || c === "'") {
      let j = i + 1;
      while (j < n && text[j] !== c) { if (text[j] === "\\") j++; if (text[j] === "\n") line++; j++; }
      toks.push({ k: "s", v: c === '"' ? "STR" : "CHR", line });
      i = j + 1;
      continue;
    }
    const num = /^(?:0[xX][0-9a-fA-F']+[uUlL]*|(?:\d[\d']*\.?[\d']*|\.\d+)(?:[eE][+-]?\d+)?[fFlLuU]*)/.exec(text.slice(i, i + 40));
    if (num && /[\d.]/.test(c) && !(c === "." && !/\d/.test(text[i + 1]))) {
      toks.push({ k: "n", v: canonNumber(num[0]), line });
      i += num[0].length;
      continue;
    }
    const id = /^[A-Za-z_]\w*/.exec(text.slice(i, i + 200));
    if (id) {
      // R"(...)" raw strings
      if ((id[0] === "R" || id[0].endsWith("R")) && text[i + id[0].length] === '"') {
        const open = text.indexOf("(", i);
        const delim = text.slice(i + id[0].length + 1, open);
        const e = text.indexOf(")" + delim + '"', open);
        const end = e < 0 ? n : e + delim.length + 2;
        line += (text.slice(i, end).match(/\n/g) ?? []).length;
        toks.push({ k: "s", v: "STR", line });
        i = end;
        continue;
      }
      toks.push({ k: "i", v: id[0], line });
      i += id[0].length;
      continue;
    }
    const op = /^(?:->\*?|::|<<=|>>=|<=>|\+\+|--|&&|\|\||[-+*/%&|^!=<>]=|<<|>>|\.\.\.|[^\s])/.exec(text.slice(i, i + 4));
    toks.push({ k: "o", v: op[0], line });
    i += op[0].length;
  }
  return { toks, comments };
}

// ---- winnowing ------------------------------------------------------------------------------
const intern = new Map();
export const tokId = (s) => {
  let v = intern.get(s);
  if (v === undefined) { v = (intern.size * 2654435761) >>> 0; intern.set(s, v); }
  return v;
};
export function fingerprints(stream, k, w) {
  const len = stream.length - k + 1;
  if (len <= 0) return [];
  const ids = stream.map((t) => tokId(t.s));
  const hs = new Uint32Array(len);
  const minDistinct = Math.ceil(k / 3); // a run of few kinds of token (a list of strings) is no evidence
  for (let p = 0; p < len; p++) {
    let h = 2166136261;
    const kinds = new Set();
    for (let q = 0; q < k; q++) { h = Math.imul(h ^ ids[p + q], 16777619); kinds.add(ids[p + q]); }
    hs[p] = kinds.size < minDistinct ? 0xffffffff : h >>> 0;
  }
  const fp = [];
  let last = -1;
  for (let p = 0; p + w <= len; p++) {
    let m = p;
    for (let q = p + 1; q < p + w; q++) if (hs[q] <= hs[m]) m = q;
    if (m !== last && hs[m] !== 0xffffffff) { fp.push([hs[m], m]); last = m; }
  }
  if (len < w) fp.push([hs[0], 0]);
  return fp;
}
