#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "node.h"
#include "doxygen.h"
#include "ext_scanners.h"
#include <parser.h>
#include <utf8.h>

#if defined(_WIN32)
#define strncasecmp _strnicmp
#else
#include <strings.h>
#endif

// MARK: - Inline styling, @ref, @cite, inline @code and @verbatim
// Actually, doxygen's @code and @verbatim is always a block element but
// @code and @verbatim treated as inline elements when used inline feel more like what
// the user intends to do.

static const char* autolink_commands[] = {
  "ref",
  "cite"
};

static inline bool is_inline_autolink_command(unsigned char *p, bufsize_t len) {
  for (unsigned int i = 0; i < sizeof(autolink_commands)/sizeof(autolink_commands[0]); i += 1) {
    if ((bufsize_t)strlen(autolink_commands[i]) == len && memcmp(autolink_commands[i], p, len) == 0) {
      return true;
    }
  }
  return false;
}

static inline bool is_inline_code_command(unsigned char *p, bufsize_t len) {
  switch (*p) {
    case 'p':
    case 'c':
      return len == 1;
    default:
      return false;
  }
}

static cmark_node *inline_command_match(cmark_parser *parser, cmark_node *parent,
                                        cmark_inline_parser *inline_parser) {
  (void)parent;
  cmark_chunk *chunk = cmark_inline_parser_get_chunk(inline_parser);
  int offset = cmark_inline_parser_get_offset(inline_parser);
  doxygen_code_command code_command = { 0 };

  bufsize_t len = scan_doxygen_code_command(chunk->data, chunk->len, offset, &code_command);
  if (len > 0) {
    cmark_inline_parser_set_offset(inline_parser, offset + len);

    cmark_node *node = cmark_node_new_with_mem(CMARK_NODE_CODE, parser->mem);
    cmark_chunk content = cmark_chunk_dup(
        chunk,
        offset + code_command.content_start,
        code_command.content_end - code_command.content_start
    );
    cmark_node_set_literal(node, cmark_chunk_to_cstr(parser->mem, &content));
    cmark_chunk_free(parser->mem, &content);
    return node;
  }

  doxygen_inline_command command = { 0 };
  len = scan_doxygen_inline_command(chunk->data, chunk->len, offset, &command);
  if (len == 0) {
    return NULL;
  }

  unsigned char *name = chunk->data + offset + 1;
  bufsize_t name_len = command.name_end - 1;
  bufsize_t arg_len = len - command.arg_start;

  int start_column = cmark_inline_parser_get_column(inline_parser);
  cmark_inline_parser_set_offset(inline_parser, offset + len);

  cmark_chunk arg = cmark_chunk_dup(chunk, offset + command.arg_start, arg_len);
  int line = cmark_inline_parser_get_line(inline_parser);
  int end_column = cmark_inline_parser_get_column(inline_parser) - 1;

  cmark_node *node;
  if (is_inline_code_command(name, name_len)) {
    node = cmark_node_new_with_mem(CMARK_NODE_CODE, parser->mem);
    node->as.literal = arg;
  } else {
    if (is_inline_autolink_command(name, name_len)) {
      cmark_strbuf url;
      cmark_strbuf_init(parser->mem, &url, name_len + 1 + arg_len);
      cmark_strbuf_put(&url, name, name_len);
      cmark_strbuf_putc(&url, ':');
      cmark_strbuf_put(&url, chunk->data + offset + command.arg_start, arg_len);

      node = cmark_node_new_with_mem(CMARK_NODE_LINK, parser->mem);
      node->as.link.url = cmark_chunk_buf_detach(&url);
      node->as.link.title = cmark_chunk_literal("");
    } else {
      node = cmark_node_new_with_mem(CMARK_NODE_EMPH, parser->mem);
    }

    cmark_node *text = cmark_node_new_with_mem(CMARK_NODE_TEXT, parser->mem);
    text->as.literal = arg;
    text->start_line = text->end_line = line;
    text->start_column = start_column;
    text->end_column = end_column;
    cmark_node_append_child(node, text);
  }

  node->start_line = node->end_line = line;
  node->start_column = start_column;
  node->end_column = end_column;

  return node;
}

static cmark_node *match(cmark_syntax_extension *ext, cmark_parser *parser,
                         cmark_node *parent, unsigned char c,
                         cmark_inline_parser *inline_parser) {
  if (cmark_inline_parser_in_bracket(inline_parser, 0) ||
      cmark_inline_parser_in_bracket(inline_parser, 1) ||
      cmark_inline_parser_in_bracket(inline_parser, 2)) {
    return NULL;
  }

  if (c == '@' || c == '\\') {
    cmark_chunk *chunk = cmark_inline_parser_get_chunk(inline_parser);
    int offset = cmark_inline_parser_get_offset(inline_parser);
    if (offset > 0 && cmark_isalnum(chunk->data[offset - 1])) {
      return NULL;
    }
    return inline_command_match(parser, parent, inline_parser);
  }

  return NULL;

  // note that we could end up re-consuming something already a
  // part of an inline, because we don't track when the last
  // inline was finished in inlines.c.
}

// MARK: - Block @code and @verbatim

static cmark_node_internal_flags CMARK_NODE__DOXYGEN_CODE_IS_RAW_TEXT;

static cmark_node *try_opening_code_block(
  cmark_syntax_extension *self,
  int indented,
  cmark_parser *parser,
  cmark_node *parent_container,
  unsigned char *input,
  int len
) {
  if (indented) {
    return NULL;
  }
  int first_nonspace = cmark_parser_get_first_nonspace(parser);
  doxygen_code_command command = { 0 };
  if (scan_doxygen_code_command(input, len, first_nonspace, &command) > 0) {
    return NULL; // closes on the same line: inline
  }
  if (command.content_start == 0) {
    return NULL; // no opener
  }

  cmark_node *node = cmark_parser_add_child(parser, parent_container, CMARK_NODE_CODE_BLOCK,
                                            cmark_parser_get_first_nonspace_column(parser));
  cmark_node_set_syntax_extension(node, self);

  if (command.is_raw_text) {
    node->flags |= CMARK_NODE__DOXYGEN_CODE_IS_RAW_TEXT;
    node->as.code.info = cmark_chunk_literal("text");
  } else if (command.file_extension_end > command.file_extension_start) {
    bufsize_t extension_len = command.file_extension_end - command.file_extension_start;
    cmark_strbuf info;
    cmark_strbuf_init(parser->mem, &info, extension_len + 1);
    cmark_strbuf_put(&info, input + first_nonspace + command.file_extension_start, extension_len);
    node->as.code.info = cmark_chunk_buf_detach(&info);
  }

  // consume the opener line
  cmark_parser_advance_offset(
    parser,
    (char *)input,
    first_nonspace + command.content_start - cmark_parser_get_offset(parser),
    0
  );
  return node;
}

static int match_code_block(cmark_syntax_extension *self, cmark_parser *parser,
                            unsigned char *input, int len, cmark_node *container) {
  (void)self;
  (void)len;
  int first_nonspace = cmark_parser_get_first_nonspace(parser);
  doxygen_code_command command = { 0 };
  command.is_open = 1;
  command.is_raw_text = (container->flags & CMARK_NODE__DOXYGEN_CODE_IS_RAW_TEXT) != 0;
  bufsize_t matched = scan_doxygen_code_command(input, len, first_nonspace, &command);
  if (matched == 0) {
    return 1; // content line
  }

  int offset = cmark_parser_get_offset(parser);
  if (command.content_end > 0) {
    // keep what precedes the closer (indentation included)
    cmark_strbuf_put(&container->content, input + offset, first_nonspace + command.content_end - offset);
  }
  // skip past the closer; the rest of the line is parsed as new blocks
  cmark_parser_advance_offset(parser, (char *)input, first_nonspace + matched - offset, 0);
  return 0; // block ends on this line
}

cmark_syntax_extension *create_doxygen_markup_commands_extension(void) {
  cmark_syntax_extension *ext = cmark_syntax_extension_new("doxygen-markup");

  // Inline stuff

  cmark_syntax_extension_set_match_inline_func(ext, match);

  cmark_mem *mem = cmark_get_default_mem_allocator();
  cmark_llist *special_chars = NULL;
  special_chars = cmark_llist_append(mem, special_chars, (void *)'@');
  special_chars = cmark_llist_append(mem, special_chars, (void *)'\\');
  cmark_syntax_extension_set_special_inline_chars(ext, special_chars);

  // Block stuff (solely for @code / @endcode and @verbatim / @endverbatim)

  cmark_register_node_flag(&CMARK_NODE__DOXYGEN_CODE_IS_RAW_TEXT);
  cmark_syntax_extension_set_open_block_func(ext, try_opening_code_block);
  cmark_syntax_extension_set_match_block_func(ext, match_code_block);

  return ext;
}
