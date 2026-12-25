#include <stdbool.h>
#include "chunk.h"
#include "cmark-gfm.h"
#include "doxygen-scanner.h"

#ifdef __cplusplus
extern "C" {
#endif

bufsize_t _ext_scan_at(bufsize_t (*scanner)(const unsigned char *, void *),
                       unsigned char *ptr, int len, bufsize_t offset, void* ctx);
bufsize_t _scan_table_start(const unsigned char *p, void *ctx);
bufsize_t _scan_table_cell(const unsigned char *p, void *ctx);
bufsize_t _scan_table_cell_end(const unsigned char *p, void *ctx);
bufsize_t _scan_table_row_end(const unsigned char *p, void *ctx);
bufsize_t _scan_tasklist(const unsigned char *p, void *ctx);
bufsize_t _scan_doxygen_inline_command(const unsigned char *p, void *ctx);
bufsize_t _scan_doxygen_block_command(const unsigned char *p, void *ctx);
bufsize_t _scan_doxygen_raw_span_command(const unsigned char *p, void *ctx);

#define scan_table_start(c, l, n) _ext_scan_at(&_scan_table_start, c, l, n, NULL)
#define scan_table_cell(c, l, n) _ext_scan_at(&_scan_table_cell, c, l, n, NULL)
#define scan_table_cell_end(c, l, n) _ext_scan_at(&_scan_table_cell_end, c, l, n, NULL)
#define scan_table_row_end(c, l, n) _ext_scan_at(&_scan_table_row_end, c, l, n, NULL)
#define scan_tasklist(c, l, n) _ext_scan_at(&_scan_tasklist, c, l, n, NULL)
#define scan_doxygen_inline_command(c, l, n, d) _ext_scan_at(&_scan_doxygen_inline_command, c, l, n, (void *)d)
#define scan_doxygen_block_command(c, l, n, d) _ext_scan_at(&_scan_doxygen_block_command, c, l, n, (void *)d)
#define scan_doxygen_raw_span_command(c, l, n, d) _ext_scan_at(&_scan_doxygen_raw_span_command, c, l, n, (void *)d)

#ifdef __cplusplus
}
#endif
