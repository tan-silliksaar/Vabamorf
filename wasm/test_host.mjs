#!/usr/bin/env node
// Browser-like host for the standalone spell WASM. Instantiates with
// WebAssembly.instantiate and the documented WASI/env imports.

import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const wasmPath = path.join(root, "release", "vabamorf-2.wasm");

function makeImports(getMemory) {
  const view = () => new DataView(getMemory().buffer);
  const bytes = () => new Uint8Array(getMemory().buffer);

  return {
    env: {
      emscripten_notify_memory_growth() {},
    },
    wasi_snapshot_preview1: {
      clock_time_get(_id, _precision, outPtr) {
        const ns = BigInt(Date.now()) * 1000000n;
        view().setBigUint64(outPtr, ns, true);
        return 0;
      },
      fd_write(fd, iovs, iovsLen, nwrittenPtr) {
        const mem = view();
        const buf = bytes();
        let written = 0;
        for (let i = 0; i < iovsLen; i++) {
          const ptr = mem.getUint32(iovs + i * 8, true);
          const len = mem.getUint32(iovs + i * 8 + 4, true);
          if (fd === 1 || fd === 2) {
            process.stderr.write(buf.subarray(ptr, ptr + len));
          }
          written += len;
        }
        mem.setUint32(nwrittenPtr, written, true);
        return 0;
      },
      fd_read(_fd, _iovs, _iovsLen, nreadPtr) {
        view().setUint32(nreadPtr, 0, true);
        return 0;
      },
      fd_close() {
        return 0;
      },
      fd_seek(_fd, _offset, _whence, newOffsetPtr) {
        view().setBigUint64(newOffsetPtr, 0n, true);
        return 0;
      },
    },
  };
}

function utf8(memory, ptr, len) {
  return new TextDecoder("utf-8").decode(new Uint8Array(memory.buffer, ptr, len));
}

function writeWord(exports, word) {
  const encoded = new TextEncoder().encode(word);
  const ptr = exports.spell_alloc(encoded.length);
  if (!ptr) throw new Error("spell_alloc failed for " + word);
  new Uint8Array(exports.memory.buffer, ptr, encoded.length).set(encoded);
  return { ptr, len: encoded.length };
}

const bytes = fs.readFileSync(wasmPath);
let memory;
const { instance } = await WebAssembly.instantiate(bytes, makeImports(() => memory));
memory = instance.exports.memory;
instance.exports._initialize();

const e = instance.exports;
const results = [];
function check(name, cond, detail) {
  results.push({ name, ok: !!cond, detail });
  if (!cond) console.error("FAIL", name, detail);
  else console.log("OK  ", name, detail ?? "");
}

check("spell_version", e.spell_version() === 2, e.spell_version());
check("check before init", e.spell_check(0, 0) === -1, e.spell_check(0, 0));
check("register before init", e.spell_register_dict(0, 0) === -1, e.spell_register_dict(0, 0));
const initRc = e.spell_init();
check("spell_init", initRc === 0, initRc);

function spell(word) {
  const { ptr, len } = writeWord(e, word);
  const rc = e.spell_check(ptr, len);
  e.spell_free(ptr, len);
  return rc;
}

function suggest(word) {
  const { ptr, len } = writeWord(e, word);
  const n = e.spell_suggest(ptr, len);
  e.spell_free(ptr, len);
  if (n < 0) return { n, items: [] };
  const items = [];
  for (let i = 0; i < n; i++) {
    const p = e.spell_suggestion_ptr(i);
    const l = e.spell_suggestion_len(i);
    items.push(utf8(e.memory, p, l));
  }
  return { n, items };
}

check("tere accepted", spell("tere") === 1, spell("tere"));
check("õun accepted", spell("õun") === 1, spell("õun"));
check("Tallinn accepted", spell("Tallinn") === 1, spell("Tallinn"));
check("terre rejected", spell("terre") === 0, spell("terre"));
check("oun rejected", spell("oun") === 0, spell("oun"));

const terre = suggest("terre");
check("terre suggestions", terre.n > 0 && terre.items.includes("tere"), terre);
const oun = suggest("oun");
check("oun suggestions include õun", oun.n > 0 && oun.items.includes("õun"), oun);
check("invalid suggestion index", e.spell_suggestion_ptr(9999) === 0 && e.spell_suggestion_len(9999) === 0);

function registerDict(text) {
  const encoded = new TextEncoder().encode(text);
  const ptr = encoded.length ? e.spell_alloc(encoded.length) : 0;
  if (encoded.length && !ptr) throw new Error("spell_alloc failed for dictionary");
  if (encoded.length) {
    new Uint8Array(e.memory.buffer, ptr, encoded.length).set(encoded);
  }
  const rc = e.spell_register_dict(ptr, encoded.length);
  if (encoded.length) e.spell_free(ptr, encoded.length);
  return rc;
}

const laxidBefore = spell("l@xid");
check("custom word rejected before register", laxidBefore === 0, laxidBefore);
const customDict = [
  "# chat spelling",
  "l@xid    mine+sid //_V_ sid, //",
  "r66mu    rõõm+0 //_S_ adt, //    rõõm+0 //_S_ sg p, //    rõõm+0 //_S_ sg g, //",
  "",
].join("\n");
const registerRc = registerDict(customDict);
check("register custom dict", registerRc === 0, registerRc);
const laxidAfter = spell("l@xid");
check("l@xid accepted after register", laxidAfter === 1, laxidAfter);
const roomuAfter = spell("r66mu");
check("r66mu accepted after register", roomuAfter === 1, roomuAfter);
const tereAfter = spell("tere");
check("tere still accepted", tereAfter === 1, tereAfter);
const badRc = registerDict("not a valid lexicon line\n");
check("malformed custom dict", badRc === -5, badRc);
const laxidKept = spell("l@xid");
check("l@xid still accepted after failed register", laxidKept === 1, laxidKept);
const clearRc = e.spell_register_dict(0, 0);
check("clear custom dict", clearRc === 0, clearRc);
const laxidCleared = spell("l@xid");
check("l@xid rejected after clear", laxidCleared === 0, laxidCleared);

const failed = results.filter((r) => !r.ok);
console.log(failed.length ? `FAILED ${failed.length}` : `PASSED ${results.length}`);
process.exit(failed.length ? 1 : 0);
