#include "cmark-doxygen-extensions.h"
#include "doxygen.h"
#include "mutex.h"
#include "registry.h"
#include "plugin.h"

static int core_extensions_registration(cmark_plugin *plugin) {
  cmark_plugin_register_syntax_extension(plugin, create_doxygen_markup_commands_extension());
  return 1;
}

CMARK_DEFINE_ONCE(registered);

static void register_plugins(void) {
  cmark_register_plugin(core_extensions_registration);
}

CMARK_GFM_EXPORT
void cmark_doxygen_extensions_ensure_registered(void) {
  CMARK_RUN_ONCE(registered, register_plugins);
}
