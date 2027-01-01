# Vabamorf spell-check WASM ABI

This document describes the stable C ABI exported by the browser spell-check module.

| Item | Value |
| --- | --- |
| ABI version (`spell_version()`) | `2` |
| WASM file name | `vabamorf-2.wasm` |
| Descriptive file name | `vabamorf-2.md` |
| Text encoding | UTF-8 for every string |
| Pointers | 32-bit offsets into the module linear memory (`exports.memory`) |

EestiWord loads `vabamorf-2.wasm` from Rust through the browser `WebAssembly` API and calls the exports below. A TypeScript declaration file is not required.

Keep this ABI stable. Add new exports when the interface grows. Bump `spell_version()` when an existing call changes.

## Instantiating in the browser

The module is a standalone WASM reactor. After `WebAssembly.instantiate`, call `_initialize` once, then `spell_init`.

The host must provide these imports:

| Module | Name | Signature | Host duty |
| --- | --- | --- | --- |
| `env` | `emscripten_notify_memory_growth` | `(i32) -> ()` | Drop cached views of `memory.buffer` |
| `wasi_snapshot_preview1` | `clock_time_get` | `(i32, i64, i32) -> i32` | Write a little-endian `u64` nanosecond timestamp at the out pointer and return `0` |
| `wasi_snapshot_preview1` | `fd_write` | `(i32, i32, i32, i32) -> i32` | Optional stdout/stderr sink; returning `0` is enough |
| `wasi_snapshot_preview1` | `fd_read` | `(i32, i32, i32, i32) -> i32` | Return `0` |
| `wasi_snapshot_preview1` | `fd_close` | `(i32) -> i32` | Return `0` |
| `wasi_snapshot_preview1` | `fd_seek` | `(i32, i64, i32, i32) -> i32` | Return `0` |

`memory.buffer` can be replaced when memory grows. Re-read `exports.memory.buffer` after every call that can allocate.

```js
const imports = {
  env: {
    emscripten_notify_memory_growth() {},
  },
  wasi_snapshot_preview1: {
    clock_time_get(_id, _precision, outPtr) {
      new DataView(memory.buffer).setBigUint64(outPtr, BigInt(Date.now()) * 1000000n, true);
      return 0;
    },
    fd_write(_fd, _iovs, _iovsLen, nwrittenPtr) {
      new DataView(memory.buffer).setUint32(nwrittenPtr, 0, true);
      return 0;
    },
    fd_read(_fd, _iovs, _iovsLen, nreadPtr) {
      new DataView(memory.buffer).setUint32(nreadPtr, 0, true);
      return 0;
    },
    fd_close() { return 0; },
    fd_seek(_fd, _offset, _whence, newOffsetPtr) {
      new DataView(memory.buffer).setBigUint64(newOffsetPtr, 0n, true);
      return 0;
    },
  },
};

let memory;
const { instance } = await WebAssembly.instantiateStreaming(fetch("vabamorf-2.wasm"), imports);
memory = instance.exports.memory;
instance.exports._initialize();
if (instance.exports.spell_init() !== 0) {
  throw new Error("dictionary init failed");
}
```

Rust in the browser uses the same sequence: instantiate with those imports, call `_initialize`, then the `spell_*` exports.

The Estonian analyzer lexicon is embedded in the module. `spell_init` loads it from WASM memory. A custom dictionary is optional and is registered from host-supplied UTF-8 bytes with `spell_register_dict`. The module has no filesystem, so the host does not pass a file path.

## Exports

All functions use C names and WASM `i32` arguments and results. A pointer is an `i32` offset. A null pointer is `0`.

### `spell_version() -> i32`

Returns the ABI version. Current value: `2`.

### `spell_init() -> i32`

Loads the embedded dictionary.

| Return | Meaning |
| --- | --- |
| `0` | Success. A second call is also success and leaves the loaded dictionary in place. |
| `-4` | Internal initialization failure |
| `-5` | Dictionary load failure |

### `spell_register_dict(ptr: i32, len: i32) -> i32`

Registers a custom dictionary from UTF-8 bytes already written into module memory. Call this after a successful `spell_init`. A later successful call replaces the previous custom dictionary. `len == 0` clears the custom dictionary and leaves only the embedded lexicon. `ptr` may be `0` when `len == 0`.

The bytes are the Vabamorf user-lexicon text format, encoded as UTF-8:

- Empty lines are ignored.
- A comment line starts with `#`, then a space, then a non-space character.
- Every other line is one `vmeta` analysis line: `SURFACE`, four spaces, then one or more analyses separated by four spaces. Each analysis is `STEM+ENDING //_CLASS_ FEATURES, //`.
- A malformed entry fails the call.

Example:

```text
# chat spelling
l@xid    mine+sid //_V_ sid, //
r66mu    rõõm+0 //_S_ adt, //    rõõm+0 //_S_ sg p, //    rõõm+0 //_S_ sg g, //
```

After that dictionary is registered, `spell_check` accepts `l@xid` and `r66mu`.

| Argument | Type | Meaning |
| --- | --- | --- |
| `ptr` | `i32` | UTF-8 dictionary bytes. May be `0` only when `len == 0`. |
| `len` | `i32` | Byte length. Must be `>= 0` and `<= 1048576`. |

| Return | Meaning |
| --- | --- |
| `0` | Success |
| `-1` | `spell_init` has not succeeded |
| `-2` | Invalid pointer, negative length, length `> 1048576`, or an embedded NUL |
| `-3` | Bytes are not valid UTF-8 |
| `-4` | Internal error |
| `-5` | Custom dictionary could not be loaded. The previous dictionary state is restored when possible. |
| `-6` | Allocation failure while replacing the dictionary |

The module copies the bytes. The host may free the input buffer after the call returns.

**Allocator of the input buffer:** the host, via `spell_alloc`. The module only reads it.

### `spell_alloc(len: i32) -> i32`

Allocates a host-writable buffer of `len` bytes.

| Argument | Type | Meaning |
| --- | --- | --- |
| `len` | `i32` | Byte length. Must be `>= 0` and `<= 1048576`. |

Returns a pointer, or `0` if `len` is invalid or allocation fails.

The host writes a UTF-8 word or custom dictionary into this buffer, then passes the same pointer and length to `spell_check`, `spell_suggest`, or `spell_register_dict`. The bytes are not required to include a trailing NUL.

**Allocator:** the module. **Freer:** the host, with `spell_free(ptr, len)`.

### `spell_free(ptr: i32, len: i32) -> ()`

Releases a buffer previously returned by `spell_alloc`. `ptr` and `len` must match that allocation. `ptr == 0` is ignored. The host must not free suggestion pointers with this call.

### `spell_check(ptr: i32, len: i32) -> i32`

Checks one UTF-8 word.

| Return | Meaning |
| --- | --- |
| `1` | Word is accepted |
| `0` | Word is not accepted |
| `-1` | `spell_init` has not succeeded |
| `-2` | Invalid pointer, negative length, length `> 4096`, or an embedded NUL |
| `-3` | Bytes are not valid UTF-8 |
| `-4` | Internal error |

An empty word (`len == 0`) is accepted.

**Allocator of the input buffer:** the host, via `spell_alloc`. The module only reads it.

### `spell_suggest(ptr: i32, len: i32) -> i32`

Builds the suggestion list for one UTF-8 word and returns the suggestion count.

| Return | Meaning |
| --- | --- |
| `>= 0` | Number of suggestions |
| `-1` | `spell_init` has not succeeded |
| `-2` | Invalid pointer, negative length, length `> 4096`, or an embedded NUL |
| `-3` | Bytes are not valid UTF-8 |
| `-4` | Internal error |

A new call replaces the previous suggestion list.

**Allocator of the input buffer:** the host, via `spell_alloc`.

### `spell_suggestion_ptr(index: i32) -> i32`

Returns a pointer to suggestion `index` as UTF-8 bytes, or `0` if `index` is out of range.

The bytes are not NUL-terminated. Use `spell_suggestion_len` for the length.

**Allocator:** the module. **Freer:** none. The pointer stays valid until the next `spell_suggest` or a successful first `spell_init`. The host must copy the bytes if it needs them longer.

### `spell_suggestion_len(index: i32) -> i32`

Returns the UTF-8 byte length of suggestion `index`, or `0` if `index` is out of range.

## Error codes

| Code | Name | Meaning |
| --- | --- | --- |
| `0` | `SPELL_OK` | Success for `spell_init` and `spell_register_dict`. For `spell_check`, `0` means the word is not accepted. |
| `-1` | `SPELL_ERR_NOT_INIT` | `spell_check`, `spell_suggest`, or `spell_register_dict` was called before a successful `spell_init` |
| `-2` | `SPELL_ERR_INVALID_ARG` | Null pointer, negative length, oversized input, or embedded NUL |
| `-3` | `SPELL_ERR_UTF8` | Input or a suggestion is not valid UTF-8 |
| `-4` | `SPELL_ERR_INTERNAL` | Analyzer or runtime failure |
| `-5` | `SPELL_ERR_DICT` | Embedded dictionary or custom dictionary could not be loaded |
| `-6` | `SPELL_ERR_NOMEM` | Allocation failure |

`spell_alloc` reports failure by returning `0`.

## Call sequence

1. Instantiate the module and call `_initialize`.
2. Call `spell_init` and require `0`.
3. Optionally register a custom dictionary: `ptr = spell_alloc(len)`, write UTF-8 user-lexicon bytes at `ptr`, call `spell_register_dict(ptr, len)`, then `spell_free(ptr, len)`.
4. `ptr = spell_alloc(len)`, write UTF-8 word bytes at `ptr`.
5. `spell_check(ptr, len)` or `spell_suggest(ptr, len)`.
6. For suggestions, read each item with `spell_suggestion_ptr` / `spell_suggestion_len`.
7. `spell_free(ptr, len)`.
