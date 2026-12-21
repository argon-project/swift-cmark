

#include <stdlib.h>
#include <stdbool.h>
#include "ext_scanners.h"

bufsize_t _ext_scan_at(bufsize_t (*scanner)(const unsigned char *, void *), unsigned char *ptr, int len, bufsize_t offset, void *ctx)
{
	bufsize_t res;

        if (ptr == NULL || offset >= len) {
          return 0;
        } else {
	  unsigned char lim = ptr[len];

	  ptr[len] = '\0';
	  res = scanner(ptr + offset, ctx);
	  ptr[len] = lim;
        }

	return res;
}

/*!re2c
  re2c:define:YYCTYPE  = "unsigned char";
  re2c:define:YYCURSOR = p;
  re2c:define:YYMARKER = marker;
  re2c:yyfill:enable = 0;

  spacechar = [ \t\v\f];
  newline = [\r]?[\n];
  escaped_char = [\\][|!"#$%&'()*+,./:;<=>?@[\\\]^_`{}~-];

  table_marker = (spacechar*[:]?[-]+[:]?spacechar*);
  table_cell = (escaped_char|[^|\r\n])+;

  tasklist = spacechar*("-"|"+"|"*"|[0-9]+.)spacechar+("[ ]"|"[x]")spacechar+;
*/

bufsize_t _scan_table_start(const unsigned char *p, void* ctx)
{
  (void)ctx;
  const unsigned char *marker = NULL;
  const unsigned char *start = p;
  /*!re2c
    [|]? table_marker ([|] table_marker)* [|]? spacechar* newline {
      return (bufsize_t)(p - start);
    }
    * { return 0; }
  */
}

bufsize_t _scan_table_cell(const unsigned char *p, void* ctx)
{
  (void)ctx;
  const unsigned char *marker = NULL;
  const unsigned char *start = p;
  /*!re2c
    // In fact, `table_cell` matches non-empty table cells only. The empty
    // string is also a valid table cell, but is handled by the default rule.
    // This approach prevents re2c's match-empty-string warning.
    table_cell { return (bufsize_t)(p - start); }
    * { return 0; }
  */
}

bufsize_t _scan_table_cell_end(const unsigned char *p, void* ctx)
{
  (void)ctx;
  const unsigned char *start = p;
  /*!re2c
    [|] spacechar* { return (bufsize_t)(p - start); }
    * { return 0; }
  */
}

bufsize_t _scan_table_row_end(const unsigned char *p, void* ctx)
{
  (void)ctx;
  const unsigned char *marker = NULL;
  const unsigned char *start = p;
  /*!re2c
    spacechar* newline { return (bufsize_t)(p - start); }
    * { return 0; }
  */
}

bufsize_t _scan_tasklist(const unsigned char *p, void* ctx)
{
  (void)ctx;
  const unsigned char *marker = NULL;
  const unsigned char *start = p;
  /*!re2c
    tasklist { return (bufsize_t)(p - start); }
    * { return 0; }
  */
}

// Scans an inline Doxygen command.
// Returns number of chars matched;.
bufsize_t _scan_doxygen_inline_command(const unsigned char *p, void* ctx)
{
  const unsigned char *marker = NULL;
  const unsigned char *start = p;
  const unsigned char *name_end = NULL;
  const unsigned char *arg_start = NULL;
  /*!stags:re2c format = 'const unsigned char *@@;\n'; */
  /*!re2c
    [\\@] ('ref' | 'cite' | 'a' | 'e' | 'em' | 'c' | 'p') @name_end spacechar+ @arg_start ([A-Za-z0-9_.:/?!]* [A-Za-z0-9_]) {
      ((doxygen_inline_command*)ctx)->name_end = (bufsize_t)(name_end - start);
      ((doxygen_inline_command*)ctx)->arg_start = (bufsize_t)(arg_start - start);
      return (bufsize_t)(p - start);
    }
    * { return 0; }
  */
}

// returns the total length up to and including the closer, 0 if not an opener;
// if the opener matches but no closer follows, returns 0 and leaves content_end at -1
bufsize_t _scan_doxygen_code_command(const unsigned char *p, void *ctx)
{
  const unsigned char *marker = NULL;
  const unsigned char *start = p;
  const unsigned char *token;
  const unsigned char *extension_start;
  const unsigned char *extension_end;
  /*!stags:re2c format = 'const unsigned char *@@;\n'; */
  enum YYCONDTYPE {
    yycinit,
    yyccode,
    yycverbatim
  };
  enum YYCONDTYPE condition = yycinit;
  if (((doxygen_code_command*)ctx)->is_open) {
    condition = ((doxygen_code_command*)ctx)->is_raw_text ? yycverbatim : yyccode;
  }
#define YYGETCONDITION() condition
  while (1) {
    token = p;
  /*!re2c
    <init> [@\\] "code" "{" "."? @extension_start [^}\r\n\x00]* @extension_end "}" (spacechar|newline)+ {
      ((doxygen_code_command*)ctx)->is_open = true;
      ((doxygen_code_command*)ctx)->file_extension_start = (bufsize_t)(extension_start - start);
      ((doxygen_code_command*)ctx)->file_extension_end = (bufsize_t)(extension_end - start);
      ((doxygen_code_command*)ctx)->content_start = (bufsize_t)(p - start);
      condition = yyccode;
      continue;
    }
    <init> [@\\] "code" (spacechar|newline)+ {
      ((doxygen_code_command*)ctx)->is_open = true;
      ((doxygen_code_command*)ctx)->content_start = (bufsize_t)(p - start);
      condition = yyccode;
      continue;
    }
    <init> [@\\] "verbatim" (spacechar|newline)+ {
      ((doxygen_code_command*)ctx)->is_raw_text = true;
      ((doxygen_code_command*)ctx)->is_open = true;
      ((doxygen_code_command*)ctx)->content_start = (bufsize_t)(p - start);
      condition = yycverbatim;
      continue;
    }
    <init> * { return 0; }

   <code> spacechar* [@\\] "endcode" / [^A-Za-z0-9_] {
     ((doxygen_code_command*)ctx)->content_end = (bufsize_t)(token - start);
     return (bufsize_t)(p - start);
   }
   <verbatim> spacechar* [@\\] "endverbatim" / [^A-Za-z0-9_] {
     ((doxygen_code_command*)ctx)->content_end = (bufsize_t)(token - start);
     return (bufsize_t)(p - start);
   }
   <code, verbatim> "\x00" { return 0; }
   <code, verbatim> [^@\\\x00 \t\v\f\r\n]+ { continue; }
   <code, verbatim> spacechar+ { continue; }
   <code, verbatim> [^] { continue; }
  */
  }
#undef YYGETCONDITION
}
