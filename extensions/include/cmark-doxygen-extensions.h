#ifndef CMARK_DOXYGEN_EXTENSIONS_H
#define CMARK_DOXYGEN_EXTENSIONS_H

#include "cmark-gfm-extension_api.h"
#include "export.h"

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

CMARK_GFM_EXPORT
void cmark_doxygen_extensions_ensure_registered(void);

#ifdef __cplusplus
}
#endif

#endif
