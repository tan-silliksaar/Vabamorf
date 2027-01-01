/* In-memory dictionary open for standalone WASM, where fopen has no real FS. */

#include <stdio.h>
#include <string.h>

extern "C" {
extern const unsigned char vabamorf_et_dct[];
extern const unsigned int vabamorf_et_dct_len;

FILE *vabamorf_wasm_fopen(const char *path, const char *mode)
{
	if (!path || !mode) {
		return 0;
	}
	const char *base = strrchr(path, '/');
	base = base ? base + 1 : path;
	if (strcmp(base, "et.dct") == 0 && strchr(mode, 'r') != 0) {
		return fmemopen((void *)vabamorf_et_dct, (size_t)vabamorf_et_dct_len, "rb");
	}
	return fopen(path, mode);
}
}
