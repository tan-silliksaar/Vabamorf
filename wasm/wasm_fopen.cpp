/* In-memory dictionary open for standalone WASM, where fopen has no real FS. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern "C" {
extern const unsigned char vabamorf_et_dct[];
extern const unsigned int vabamorf_et_dct_len;

static unsigned char *g_user_dct = 0;
static unsigned int g_user_dct_len = 0;

int vabamorf_wasm_set_user_dct(const unsigned char *bytes, unsigned int len)
{
	unsigned char *copy = 0;
	if (len > 0) {
		if (!bytes) {
			return -1;
		}
		copy = (unsigned char *)malloc((size_t)len);
		if (!copy) {
			return -1;
		}
		memcpy(copy, bytes, (size_t)len);
	}
	free(g_user_dct);
	g_user_dct = copy;
	g_user_dct_len = copy ? len : 0;
	return 0;
}

const unsigned char *vabamorf_wasm_user_dct(void)
{
	return g_user_dct;
}

unsigned int vabamorf_wasm_user_dct_len(void)
{
	return g_user_dct_len;
}

FILE *vabamorf_wasm_fopen(const char *path, const char *mode)
{
	if (!path || !mode) {
		return 0;
	}
	const char *base = strrchr(path, '/');
	base = base ? base + 1 : path;
	if (strchr(mode, 'r') != 0) {
		if (strcmp(base, "et.dct") == 0) {
			return fmemopen((void *)vabamorf_et_dct, (size_t)vabamorf_et_dct_len, "rb");
		}
		if (strcmp(base, "et.usr.dct.utf8") == 0 && g_user_dct && g_user_dct_len > 0) {
			return fmemopen((void *)g_user_dct, (size_t)g_user_dct_len, "rb");
		}
	}
	return fopen(path, mode);
}
}
