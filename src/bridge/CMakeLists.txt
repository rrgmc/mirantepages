# Opening pages in the browser, and the extension's server: the protocol and
# the QLocalServer. See docs/plans/m4-browser-extension.md.
mp_add_library(mp_bridge LIBS mp_core mp_host Qt6::Gui Qt6::Network)
