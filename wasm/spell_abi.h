/* Vabamorf spell-check C ABI for WebAssembly.
 *
 * All text is UTF-8. Pointers are offsets into the module's linear memory.
 * See release/ABI.md for the stable interface contract.
 */

#ifndef VABAMORF_SPELL_ABI_H
#define VABAMORF_SPELL_ABI_H

#ifdef __cplusplus
extern "C" {
#endif

enum {
	SPELL_ABI_VERSION = 2
};

enum {
	SPELL_OK = 0,
	SPELL_ERR_NOT_INIT = -1,
	SPELL_ERR_INVALID_ARG = -2,
	SPELL_ERR_UTF8 = -3,
	SPELL_ERR_INTERNAL = -4,
	SPELL_ERR_DICT = -5,
	SPELL_ERR_NOMEM = -6
};

/* Loads the embedded Estonian dictionary. Returns SPELL_OK (0) on success. */
int spell_init(void);

/* Registers a UTF-8 custom dictionary. len == 0 clears it. Returns SPELL_OK (0) on success. */
int spell_register_dict(const void *ptr, int len);

/* Allocates a host-writable buffer of `len` bytes. Returns 0 on failure. */
void *spell_alloc(int len);

/* Releases a buffer previously returned by spell_alloc. */
void spell_free(void *ptr, int len);

/* Returns 1 if the word is accepted, 0 if it is not, or a negative error code. */
int spell_check(const void *ptr, int len);

/* Fills the internal suggestion list. Returns the count, or a negative error code. */
int spell_suggest(const void *ptr, int len);

/* UTF-8 suggestion bytes. Valid until the next spell_suggest/spell_init. */
const void *spell_suggestion_ptr(int index);
int spell_suggestion_len(int index);

/* ABI version. Currently SPELL_ABI_VERSION. */
int spell_version(void);

#ifdef __cplusplus
}
#endif

#endif
