#include "spell_abi.h"

#include "../lib/fsc/fsc.h"
#include "../lib/fsc/fsstring2.h"
#include "../lib/proof/proof.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include <string>

namespace {

const char kDictPath[] = "/et.dct";
const int kMaxWordBytes = 4096;
const int kMaxAllocBytes = 1 << 20;

bool g_fscReady = false;
CLinguistic *g_linguistic = 0;
std::vector<std::string> g_suggestions;

struct AllocRecord {
	void *ptr;
	int len;
};

std::vector<AllocRecord> g_allocs;

int EnsureFsc()
{
	if (g_fscReady) {
		return SPELL_OK;
	}
	if (!FSCInit()) {
		return SPELL_ERR_INTERNAL;
	}
	g_fscReady = true;
	return SPELL_OK;
}

bool FindAlloc(void *ptr, int len)
{
	for (size_t i = 0; i < g_allocs.size(); i++) {
		if (g_allocs[i].ptr == ptr && g_allocs[i].len == len) {
			return true;
		}
	}
	return false;
}

void ForgetAlloc(void *ptr)
{
	for (size_t i = 0; i < g_allocs.size(); i++) {
		if (g_allocs[i].ptr == ptr) {
			g_allocs.erase(g_allocs.begin() + (std::ptrdiff_t)i);
			return;
		}
	}
}

int Utf8Word(const void *ptr, int len, CFSWString *out)
{
	if (!ptr || len < 0 || len > kMaxWordBytes) {
		return SPELL_ERR_INVALID_ARG;
	}
	if (len == 0) {
		*out = CFSWString();
		return SPELL_OK;
	}
	const char *bytes = (const char *)ptr;
	for (int i = 0; i < len; i++) {
		if (bytes[i] == 0) {
			return SPELL_ERR_INVALID_ARG;
		}
	}
	CFSAString utf8(bytes, len);
	bool convError = false;
	*out = FSStrAtoW(utf8, FSCP_UTF8, &convError);
	if (convError) {
		return SPELL_ERR_UTF8;
	}
	return SPELL_OK;
}

} // namespace

extern "C" {

int spell_version(void)
{
	return SPELL_ABI_VERSION;
}

int spell_init(void)
{
	try {
		int rc = EnsureFsc();
		if (rc != SPELL_OK) {
			return rc;
		}
		if (g_linguistic) {
			return SPELL_OK;
		}
		g_linguistic = new CLinguistic();
		g_linguistic->Open(kDictPath);
		g_suggestions.clear();
		return SPELL_OK;
	} catch (...) {
		if (g_linguistic) {
			delete g_linguistic;
			g_linguistic = 0;
		}
		return SPELL_ERR_DICT;
	}
}

void *spell_alloc(int len)
{
	if (len < 0 || len > kMaxAllocBytes) {
		return 0;
	}
	const size_t n = (len == 0) ? 1 : (size_t)len;
	void *ptr = malloc(n);
	if (!ptr) {
		return 0;
	}
	memset(ptr, 0, n);
	AllocRecord rec;
	rec.ptr = ptr;
	rec.len = len;
	g_allocs.push_back(rec);
	return ptr;
}

void spell_free(void *ptr, int len)
{
	if (!ptr) {
		return;
	}
	if (!FindAlloc(ptr, len)) {
		return;
	}
	ForgetAlloc(ptr);
	free(ptr);
}

int spell_check(const void *ptr, int len)
{
	try {
		if (!g_linguistic) {
			return SPELL_ERR_NOT_INIT;
		}
		CFSWString word;
		int rc = Utf8Word(ptr, len, &word);
		if (rc != SPELL_OK) {
			return rc;
		}
		return (g_linguistic->SpellWord(word) == SPL_NOERROR) ? 1 : 0;
	} catch (...) {
		return SPELL_ERR_INTERNAL;
	}
}

int spell_suggest(const void *ptr, int len)
{
	try {
		g_suggestions.clear();
		if (!g_linguistic) {
			return SPELL_ERR_NOT_INIT;
		}
		CFSWString word;
		int rc = Utf8Word(ptr, len, &word);
		if (rc != SPELL_OK) {
			return rc;
		}
		CFSWStringArray suggs = g_linguistic->Suggest(word);
		for (INTPTR i = 0; i < suggs.GetSize(); i++) {
			bool convError = false;
			CFSAString utf8 = FSStrWtoA(suggs[i], FSCP_UTF8, &convError);
			if (convError) {
				g_suggestions.clear();
				return SPELL_ERR_UTF8;
			}
			g_suggestions.push_back(std::string((const char *)utf8, (size_t)utf8.GetLength()));
		}
		return (int)g_suggestions.size();
	} catch (...) {
		g_suggestions.clear();
		return SPELL_ERR_INTERNAL;
	}
}

const void *spell_suggestion_ptr(int index)
{
	if (index < 0 || (size_t)index >= g_suggestions.size()) {
		return 0;
	}
	return g_suggestions[(size_t)index].data();
}

int spell_suggestion_len(int index)
{
	if (index < 0 || (size_t)index >= g_suggestions.size()) {
		return 0;
	}
	return (int)g_suggestions[(size_t)index].size();
}

} // extern "C"
