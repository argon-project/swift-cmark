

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
// Returns number of chars matched, including the title and image size.
bufsize_t _scan_doxygen_inline_command(const unsigned char *p, void* ctx)
{
  doxygen_command *command = (doxygen_command *)ctx;
  const unsigned char *marker = NULL;
  const unsigned char *start = p;
  const unsigned char *name_end = NULL;
  const unsigned char *arg_start = NULL;
  const unsigned char *arg_end = NULL;
  const unsigned char *optional_arg_start = NULL;
  const unsigned char *optional_arg_end = NULL;
  /*!stags:re2c format = 'const unsigned char *@@;\n'; */
  /*!re2c
    arg0_unquoted = @arg_start [A-Za-z0-9_.:/?!+\-]* [A-Za-z0-9_] ("(" [^()\r\n\x00]* ")")? @arg_end;
    arg1_quoted = ["] @optional_arg_start [^"\x00]+ @optional_arg_end ["];
    arg1_text = @optional_arg_start [^@\\ \t\r\n\x00] ([^@\\\x00]* [^@\\ \t\r\n\x00])? @optional_arg_end;
    argX_options = "{" [^}\r\n\x00]* "}";
    argX_size = [ \t]+ ('width' | 'height') "=" [^ \t\r\n\x00]+;
    argX_format = [A-Za-z0-9_.:/?!+\-]* [A-Za-z0-9_];

    [\\@] ('a' | 'e' | 'em') @name_end spacechar+ arg0_unquoted {
      command->kind = DOXYGEN_COMMAND_EMPHASIS;
      goto matched;
    }
    [\\@] ('b') @name_end spacechar+ arg0_unquoted {
      command->kind = DOXYGEN_COMMAND_STRONG;
      goto matched;
    }
    [\\@] ('c') @name_end spacechar+ arg0_unquoted {
      command->kind = DOXYGEN_COMMAND_CODE;
      goto matched;
    }
    [\\@] ('p') @name_end spacechar+ arg0_unquoted {
      command->kind = DOXYGEN_COMMAND_PARAMETER;
      goto matched;
    }
    [\\@] ('cite') @name_end argX_options? spacechar+ arg0_unquoted {
      command->kind = DOXYGEN_COMMAND_CITATION;
      goto matched;
    }
    [\\@] ('ref') @name_end spacechar+ arg0_unquoted (spacechar+ arg1_quoted)? {
      command->kind = DOXYGEN_COMMAND_REFERENCE;
      goto matched;
    }
    [\\@] ('image') @name_end argX_options? (spacechar+ argX_format)* spacechar+ arg0_unquoted (spacechar+ arg1_quoted)? argX_size* {
      command->kind = DOXYGEN_COMMAND_IMAGE;
      goto matched;
    }
    [\\@] ('link') @name_end spacechar+ arg0_unquoted ((spacechar|newline)+ arg1_text)? (spacechar|newline)* [\\@] ('endlink') {
      command->kind = DOXYGEN_COMMAND_LINK;
      goto matched;
    }
    * { return 0; }
  */
matched:
  command->name_end = (bufsize_t)(name_end - start);
  command->argument = (doxygen_argument) {
    .start = (bufsize_t)(arg_start - start),
    .end = (bufsize_t)(arg_end - start),
  };
  command->optional_argument = (doxygen_argument) {
    .start = optional_arg_start ? (bufsize_t)(optional_arg_start - start) : 0,
    .end = optional_arg_end ? (bufsize_t)(optional_arg_end - start) : 0,
  };
  return (bufsize_t)(p - start);
}

bufsize_t _scan_doxygen_block_command(const unsigned char *p, void* ctx)
{
  doxygen_command *command = (doxygen_command *)ctx;
  const unsigned char *marker = NULL;
  const unsigned char *start = p;
  const unsigned char *name_end = NULL;
  /*!stags:re2c format = 'const unsigned char *@@;\n'; */
  /*!re2c
    [\\@] ('li' | 'arg') @name_end (spacechar|newline)+ {
      command->kind = DOXYGEN_COMMAND_LIST_ITEM;
      command->argument.start = (bufsize_t)(p - start);
      goto matched;
    }
    * { return 0; }
  */
matched:
  command->name_end = (bufsize_t)(name_end - start);
  return (bufsize_t)(p - start);
}

// returns the total length up to and including the closer, 0 if not an opener;
// if the opener matches but no closer follows, returns 0 and leaves content_end at -1
bufsize_t _scan_doxygen_raw_span_command(const unsigned char *p, void *ctx)
{
  doxygen_command *command = (doxygen_command *)ctx;
  const unsigned char *marker = NULL;
  const unsigned char *start = p;
  const unsigned char *token;
  const unsigned char *extension_start;
  const unsigned char *extension_end;
  /*!stags:re2c format = 'const unsigned char *@@;\n'; */
  enum YYCONDTYPE {
    yycinit     = -1,
    yyccode     = DOXYGEN_COMMAND_CODE_SPELLING_CODE,
    yycverbatim = DOXYGEN_COMMAND_CODE_SPELLING_VERBATIM
  };
  enum YYCONDTYPE condition = yycinit;
  if (command->is_open) {
    condition = command->kind & DOXYGEN_COMMAND_CODE_SPELLING_MASK;
  }
#define YYGETCONDITION() condition
  while (1) {
    token = p;
  /*!re2c
    <init> [@\\] "code" "{" "."? @extension_start [^}\r\n\x00]* @extension_end "}" (spacechar|newline)+ {
      command->kind |= DOXYGEN_COMMAND_CODE_SPELLING_CODE;
      condition = DOXYGEN_COMMAND_CODE_SPELLING_CODE;

      command->argument.start = (bufsize_t)(p - start);
      command->optional_argument = (doxygen_argument) {
        .start = (bufsize_t)(extension_start - start),
        .end = (bufsize_t)(extension_end - start)
      };

      command->is_open = true;
      continue;
    }
    <init> [@\\] "code" (spacechar|newline)+ {
      command->kind |= DOXYGEN_COMMAND_CODE_SPELLING_CODE;
      condition = DOXYGEN_COMMAND_CODE_SPELLING_CODE;

      command->argument.start = (bufsize_t)(p - start);

      command->is_open = true;
      continue;
    }
    <init> [@\\] "verbatim" (spacechar|newline)+ {
      command->kind |= DOXYGEN_COMMAND_CODE_SPELLING_VERBATIM;
      condition = DOXYGEN_COMMAND_CODE_SPELLING_VERBATIM;

      command->argument.start = (bufsize_t)(p - start);

      command->is_open = true;
      continue;
    }
    <init> * { return 0; }

   <code> spacechar* [@\\] "endcode" / [^A-Za-z0-9_] {
     command->argument.end = (bufsize_t)(token - start);
     command->is_open = false;
     return (bufsize_t)(p - start);
   }
   <verbatim> spacechar* [@\\] "endverbatim" / [^A-Za-z0-9_] {
     command->argument.end = (bufsize_t)(token - start);
     command->is_open = false;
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
