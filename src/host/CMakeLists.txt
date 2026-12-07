# The native messaging host's code, as a library so tests can use it: the
# framing of messages and the relay between Chrome and the app. Qt Core and
# Qt Network only. The executable is in host/. See
# docs/plans/m4-browser-extension.md#part-1-the-host.
mp_add_library(mp_host LIBS mp_platform_base Qt6::Core Qt6::Network)
