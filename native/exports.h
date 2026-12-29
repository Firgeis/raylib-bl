#ifndef RLB_EXPORTS_H
#define RLB_EXPORTS_H

#include <locale.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

static inline bool rlb_export_identifier(const char *name)
{
    size_t length = strlen(name);
    if (!length || length > 63) return false;
    for (size_t i = 0; i < length; ++i) {
        char c = name[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) continue;
        if (i && (c == '_' || (c >= '0' && c <= '9'))) continue;
        return false;
    }
    return true;
}

// raylib uses sprintf for C and OBJ floats. A decimal comma breaks both formats.
#if defined(_WIN32)
typedef struct { int mode; char *previous; } ExportLocale;

static inline bool rlb_export_begin(ExportLocale *locale)
{
    locale->mode = _configthreadlocale(_ENABLE_PER_THREAD_LOCALE);
    if (locale->mode == -1) return false;
    const char *current = setlocale(LC_NUMERIC, NULL);
    locale->previous = current ? _strdup(current) : NULL;
    if (locale->previous && setlocale(LC_NUMERIC, "C")) return true;
    free(locale->previous);
    _configthreadlocale(locale->mode);
    return false;
}

static inline void rlb_export_end(ExportLocale locale)
{
    setlocale(LC_NUMERIC, locale.previous);
    free(locale.previous);
    _configthreadlocale(locale.mode);
}
#else
typedef struct { locale_t numeric, previous; } ExportLocale;

static inline bool rlb_export_begin(ExportLocale *locale)
{
    locale->numeric = newlocale(LC_NUMERIC_MASK, "C", (locale_t)0);
    if (!locale->numeric) return false;
    locale->previous = uselocale(locale->numeric);
    if (locale->previous) return true;
    freelocale(locale->numeric);
    return false;
}

static inline void rlb_export_end(ExportLocale locale)
{
    uselocale(locale.previous);
    freelocale(locale.numeric);
}
#endif

#endif
