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

#define SCHEME_PREFIX ""

// MARK: - Inline styling, @ref, @cite, inline @code and @verbatim
// Actually, doxygen's @code and @verbatim is always a block element but
// @code and @verbatim treated as inline elements when used inline feel more like what
// the user intends to do.

static cmark_node *inline_command_match(
  cmark_parser *parser,
  cmark_node *parent,
  cmark_inline_parser *inline_parser
) {
  (void)parent;
  cmark_chunk *chunk = cmark_inline_parser_get_chunk(inline_parser);
  int offset = cmark_inline_parser_get_offset(inline_parser);
  doxygen_command command;
  bufsize_t len = 0;
  if (len == 0) {
    command = (doxygen_command) { .kind = DOXYGEN_COMMAND_TYPE_INLINE | DOXYGEN_COMMAND_FLAG_IS_CODE };
    len = scan_doxygen_raw_span_command(chunk->data, chunk->len, offset, &command);
  }
  if (len == 0) {
    command = (doxygen_command) { 0 };
    len = scan_doxygen_inline_command(chunk->data, chunk->len, offset, &command);
  }
  if (len == 0) {
    return NULL;
  }
  assert((command.kind & DOXYGEN_COMMAND_TYPE_MASK) == DOXYGEN_COMMAND_TYPE_INLINE);
  assert(command.argument.start > 0 && command.argument.end >= command.argument.start);

  if ((command.kind & DOXYGEN_COMMAND_FLAG_IS_LINK) && cmark_inline_parser_in_bracket(inline_parser, 0)) {
    // No ref or cite in link texts!
    return NULL;
  }

  int start_line = cmark_inline_parser_get_line(inline_parser);
  int start_column = cmark_inline_parser_get_column(inline_parser);
  cmark_inline_parser_consume(inline_parser, len);
  int end_line = cmark_inline_parser_get_line(inline_parser);
  int end_column = cmark_inline_parser_get_column(inline_parser) - 1;

  bufsize_t optional_arg_len = command.optional_argument.end - command.optional_argument.start;
  cmark_chunk literal = cmark_chunk_dup(chunk, offset + command.argument.start, command.argument.end - command.argument.start);

  cmark_node *node = cmark_node_new_with_mem(cmark_node_type_from_doxygen(command.kind), parser->mem);
  doxygen_argument *inner = NULL;
  switch (node->type) {
    case CMARK_NODE_EMPH:
    case CMARK_NODE_STRONG:
      inner = &command.argument;
      break;
    case CMARK_NODE_IMAGE:
      node->as.link.url = literal;
      node->as.link.title = cmark_chunk_literal("");
      inner = optional_arg_len > 0 ? &command.optional_argument : NULL;
      break;
    case CMARK_NODE_LINK: {
      // If it's a link (ref or cite), we turn the name into the URI scheme (ref: or cite:)
      unsigned char *name = chunk->data + offset + 1;
      bufsize_t name_length = command.name_end - 1;
      cmark_strbuf url;
      cmark_strbuf_init(parser->mem, &url, sizeof(SCHEME_PREFIX) - 1 + name_length + 1 + literal.len);
      cmark_strbuf_puts(&url, SCHEME_PREFIX);
      cmark_strbuf_put(&url, name, name_length);
      cmark_strbuf_putc(&url, ':');
      cmark_strbuf_put(&url, literal.data, literal.len);

      node->as.link.url = cmark_chunk_buf_detach(&url);
      node->as.link.title = cmark_chunk_literal("");
      inner = optional_arg_len > 0 ? &command.optional_argument : &command.argument;
      break;
    }
    case CMARK_NODE_CODE:
      node->as.literal = literal;
      break;

    default:
      break;
  }

  if (inner) {
    cmark_node *text = cmark_node_new_with_mem(CMARK_NODE_TEXT, parser->mem);
    text->as.literal = cmark_chunk_dup(chunk, offset + inner->start, inner->end - inner->start);
    text->start_line = text->end_line = start_line;
    text->start_column = start_column + inner->start;
    text->end_column = start_column + inner->end - 1;
    cmark_node_append_child(node, text);
  }

  node->start_line = start_line;
  node->start_column = start_column;
  node->end_line = end_line;
  node->end_column = end_column;

  return node;
}

static cmark_node *match_inline(
  cmark_syntax_extension *ext,
  cmark_parser *parser,
  cmark_node *parent,
  unsigned char c,
  cmark_inline_parser *inline_parser
) {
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

static cmark_node *try_opening_block(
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
  doxygen_command command = { .kind = DOXYGEN_COMMAND_TYPE_BLOCK | DOXYGEN_COMMAND_FLAG_IS_CODE };
  bufsize_t scanned = scan_doxygen_raw_span_command(input, len, first_nonspace, &command);
  if (command.is_open == false || command.argument.start == 0) {
    // already closed on the same line (so leave to inline) or no opener (well nothing to do)
    command = (doxygen_command) { 0 };
    if ((scanned = scan_doxygen_block_command(input, len, first_nonspace, &command)) == 0) {
      return NULL;
    }
  }
  assert((command.kind & DOXYGEN_COMMAND_TYPE_MASK) == DOXYGEN_COMMAND_TYPE_BLOCK);

  if (command.kind == DOXYGEN_COMMAND_LIST_ITEM &&
      (parent_container->type != CMARK_NODE_LIST || parent_container->as.list.bullet_char != '@')
  ) {
    parent_container = cmark_parser_add_child(parser, parent_container, CMARK_NODE_LIST, first_nonspace + 1);
    parent_container->as.list = (cmark_list) {
      .list_type = CMARK_BULLET_LIST,
      .bullet_char = '@'
    };
  }

  cmark_node *node = cmark_parser_add_child(
    parser, parent_container, cmark_node_type_from_doxygen(command.kind), first_nonspace + 1);

  if (command.kind & DOXYGEN_COMMAND_FLAG_IS_CODE) {
    cmark_node_set_syntax_extension(node, self);
    bufsize_t extension_length = command.optional_argument.end - command.optional_argument.start;

    if (command.kind == DOXYGEN_COMMAND_VERBATIM_AS_BLOCK) {
      node->flags |= CMARK_NODE__DOXYGEN_CODE_IS_RAW_TEXT;
      node->as.code.info = cmark_chunk_literal("text");
    } else if (extension_length > 0) {
      cmark_strbuf info;
      cmark_strbuf_init(parser->mem, &info, extension_length + 1);
      cmark_strbuf_put(&info, input + first_nonspace + command.optional_argument.start, extension_length);
      node->as.code.info = cmark_chunk_buf_detach(&info);
    }
  } else if (command.kind == DOXYGEN_COMMAND_LIST_ITEM) {
    node->as.list = (cmark_list) {
      .marker_offset = cmark_parser_get_indent(parser),
      .padding =  command.argument.start,
    };
  }

  // consume the opener line
  cmark_parser_advance_offset(
    parser,
    (char *)input,
    first_nonspace + command.argument.start - cmark_parser_get_offset(parser),
    0
  );
  return node;
}

static int match_block(cmark_syntax_extension *self, cmark_parser *parser,
                            unsigned char *input, int len, cmark_node *container) {
  (void)self;
  (void)len;
  int first_nonspace = cmark_parser_get_first_nonspace(parser);
  doxygen_command command = { 0 };
  command.is_open = 1;
  command.kind = (container->flags & CMARK_NODE__DOXYGEN_CODE_IS_RAW_TEXT) ?
    DOXYGEN_COMMAND_VERBATIM_AS_BLOCK : DOXYGEN_COMMAND_CODE_AS_BLOCK;
  bufsize_t matched = scan_doxygen_raw_span_command(input, len, first_nonspace, &command);
  if (command.is_open == true) {
    return 1; // still open, continue
  }

  int offset = cmark_parser_get_offset(parser);
  if (command.argument.end > 0) {
    // keep what precedes the closer (indentation included)
    cmark_strbuf_put(&container->content, input + offset, first_nonspace + command.argument.end - offset);
  }
  // skip past the closer; the rest of the line is parsed as new blocks
  cmark_parser_advance_offset(parser, (char *)input, first_nonspace + matched - offset, 0);
  // the closer belongs to the block, so end it on this line and not the previous one
  container->end_line = cmark_parser_get_line_number(parser);
  return 0; // block ends on this line
}

cmark_syntax_extension *create_doxygen_markup_commands_extension(void) {
  cmark_syntax_extension *ext = cmark_syntax_extension_new("doxygen-markup");

  // Inline stuff

  cmark_syntax_extension_set_match_inline_func(ext, match_inline);

  cmark_mem *mem = cmark_get_default_mem_allocator();
  cmark_llist *special_chars = NULL;
  special_chars = cmark_llist_append(mem, special_chars, (void *)'@');
  special_chars = cmark_llist_append(mem, special_chars, (void *)'\\');
  cmark_syntax_extension_set_special_inline_chars(ext, special_chars);

  // Block stuff (solely for @code / @endcode and @verbatim / @endverbatim)

  cmark_register_node_flag(&CMARK_NODE__DOXYGEN_CODE_IS_RAW_TEXT);
  cmark_syntax_extension_set_open_block_func(ext, try_opening_block);
  cmark_syntax_extension_set_match_block_func(ext, match_block);

  return ext;
}
