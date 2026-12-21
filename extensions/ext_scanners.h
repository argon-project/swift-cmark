#include <stdbool.h>
#include "chunk.h"
#include "cmark-gfm.h"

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
bufsize_t _scan_inline_doxygen_directive(const unsigned char *p, void *ctx);
bufsize_t _scan_doxygen_code_command(const unsigned char *p, void *ctx);

#define scan_table_start(c, l, n) _ext_scan_at(&_scan_table_start, c, l, n, NULL)
#define scan_table_cell(c, l, n) _ext_scan_at(&_scan_table_cell, c, l, n, NULL)
#define scan_table_cell_end(c, l, n) _ext_scan_at(&_scan_table_cell_end, c, l, n, NULL)
#define scan_table_row_end(c, l, n) _ext_scan_at(&_scan_table_row_end, c, l, n, NULL)
#define scan_tasklist(c, l, n) _ext_scan_at(&_scan_tasklist, c, l, n, NULL)
#define scan_inline_doxygen_directive(c, l, n, d) _ext_scan_at(&_scan_inline_doxygen_directive, c, l, n, (void *)d)
#define scan_doxygen_code_command(c, l, n, d) _ext_scan_at(&_scan_doxygen_code_command, c, l, n, (void *)d)

typedef struct {
  bufsize_t name_end;
  bufsize_t arg_start;
} inline_doxygen_directive;

typedef struct {
  bufsize_t file_extension_start;
  bufsize_t file_extension_end;
  bufsize_t content_start;
  bufsize_t content_end;
  bool is_raw_text;
} doxygen_code_command;

#ifdef __cplusplus
}
#endif
