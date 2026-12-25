#include <stdbool.h>
#include "chunk.h"
#include "cmark-gfm.h"

#define DOXYGEN_COMMAND_TYPE_PRESENT (0x8000)
#define DOXYGEN_COMMAND_TYPE_BLOCK (DOXYGEN_COMMAND_TYPE_PRESENT | 0x0000)
#define DOXYGEN_COMMAND_TYPE_INLINE (DOXYGEN_COMMAND_TYPE_PRESENT | 0x4000)

#define DOXYGEN_COMMAND_TYPE_MASK    (0xc000)
#define DOXYGEN_COMMAND_VALUE_MASK   (0x3fff)
#define DOXYGEN_COMMAND_FLAG_IS_LINK (0x2000)
#define DOXYGEN_COMMAND_FLAG_IS_CODE (0x1000)

#define DOXYGEN_COMMAND_CODE_SPELLING_MASK     (0x0c00)
#define DOXYGEN_COMMAND_CODE_SPELLING_C        (0x0000)
#define DOXYGEN_COMMAND_CODE_SPELLING_P        (0x0400)
#define DOXYGEN_COMMAND_CODE_SPELLING_CODE     (0x0800)
#define DOXYGEN_COMMAND_CODE_SPELLING_VERBATIM (0x0c00)

typedef enum {
  /// An `a` or `e` or `em` command
  DOXYGEN_COMMAND_EMPHASIS  = DOXYGEN_COMMAND_TYPE_INLINE | 0x0001,

  /// An `b` command
  DOXYGEN_COMMAND_STRONG  = DOXYGEN_COMMAND_TYPE_INLINE | 0x0002,

  /// An `image` command
  DOXYGEN_COMMAND_IMAGE     = DOXYGEN_COMMAND_TYPE_INLINE | 0x0003,

  /// An `arg` or `li` command
  DOXYGEN_COMMAND_LIST_ITEM = DOXYGEN_COMMAND_TYPE_BLOCK | 0x0004,

  /// A `ref` command
  DOXYGEN_COMMAND_REFERENCE = DOXYGEN_COMMAND_TYPE_INLINE | DOXYGEN_COMMAND_FLAG_IS_LINK | 0x0001,

  /// A `link`-`endlink` command pair
  DOXYGEN_COMMAND_LINK      = DOXYGEN_COMMAND_TYPE_INLINE | DOXYGEN_COMMAND_FLAG_IS_LINK | 0x0002,

  /// A `cite` command
  DOXYGEN_COMMAND_CITATION  = DOXYGEN_COMMAND_TYPE_INLINE | DOXYGEN_COMMAND_FLAG_IS_LINK | 0x0003,

  /// A `c` command
  DOXYGEN_COMMAND_CODE      = DOXYGEN_COMMAND_TYPE_INLINE | DOXYGEN_COMMAND_FLAG_IS_CODE | DOXYGEN_COMMAND_CODE_SPELLING_C,

  /// A `p` command
  DOXYGEN_COMMAND_PARAMETER = DOXYGEN_COMMAND_TYPE_INLINE | DOXYGEN_COMMAND_FLAG_IS_CODE | DOXYGEN_COMMAND_CODE_SPELLING_P,

  /// A `code`-`endcode` command pair used inline
  ///
  /// Doxygen normally converts `code` commands to blocks automatically but
  /// given that this paragraph-interrupting behaviour is somewhat incompatible
  /// with cmark, treating `code` inline as an inline node is not only better aligned
  /// with the author's intent but also easier to parse.
  DOXYGEN_COMMAND_CODE_AS_SPAN  = DOXYGEN_COMMAND_TYPE_INLINE | DOXYGEN_COMMAND_FLAG_IS_CODE | DOXYGEN_COMMAND_CODE_SPELLING_CODE,

  /// A `code`-`endcode` command pair used on the block level
  DOXYGEN_COMMAND_CODE_AS_BLOCK = DOXYGEN_COMMAND_TYPE_BLOCK  | DOXYGEN_COMMAND_FLAG_IS_CODE | DOXYGEN_COMMAND_CODE_SPELLING_CODE,

  /// A `verbatim`-`endverbatim` command pair used inline
  ///
  /// Doxygen normally converts `code` commands to blocks automatically but
  /// given that this paragraph-interrupting behaviour is somewhat incompatible
  /// with cmark, treating `verbatum` inline as an inline node is not only better aligned
  /// with the author's intent but also easier to parse.
  DOXYGEN_COMMAND_VERBATIM_AS_SPAN  = DOXYGEN_COMMAND_TYPE_INLINE | DOXYGEN_COMMAND_FLAG_IS_CODE | DOXYGEN_COMMAND_CODE_SPELLING_VERBATIM,

  /// A `verbatim`-`endverbatim` command pair used on the block level
  DOXYGEN_COMMAND_VERBATIM_AS_BLOCK = DOXYGEN_COMMAND_TYPE_BLOCK  | DOXYGEN_COMMAND_FLAG_IS_CODE | DOXYGEN_COMMAND_CODE_SPELLING_VERBATIM,
} doxygen_command_kind;

static inline cmark_node_type cmark_node_type_from_doxygen(doxygen_command_kind kind) {
  switch (kind) {
    case DOXYGEN_COMMAND_EMPHASIS: return CMARK_NODE_EMPH;
    case DOXYGEN_COMMAND_STRONG: return CMARK_NODE_STRONG;
    case DOXYGEN_COMMAND_IMAGE: return CMARK_NODE_IMAGE;
    case DOXYGEN_COMMAND_LIST_ITEM: return CMARK_NODE_ITEM;
    default:
      switch (kind & DOXYGEN_COMMAND_TYPE_MASK) {
        case DOXYGEN_COMMAND_TYPE_INLINE:
          if (kind & DOXYGEN_COMMAND_FLAG_IS_CODE) {
            return CMARK_NODE_CODE;
          }
          if (kind & DOXYGEN_COMMAND_FLAG_IS_LINK) {
            return CMARK_NODE_LINK;
          }
          __builtin_unreachable();
        case DOXYGEN_COMMAND_TYPE_BLOCK:
          if (kind & DOXYGEN_COMMAND_FLAG_IS_CODE) {
            return CMARK_NODE_CODE_BLOCK;
          }
          __builtin_unreachable();
        default: __builtin_unreachable();
      }
  }
}

typedef struct {
  bufsize_t start;
  bufsize_t end;
} doxygen_argument;

typedef struct {
  bufsize_t name_end;
  doxygen_argument argument;
  doxygen_argument optional_argument;
  doxygen_command_kind kind;
  bool is_open;
} doxygen_command;
