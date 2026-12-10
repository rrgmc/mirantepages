# Plugins: their versions, manifests, archives, debugging folders and the
# library of this computer's plugins. Qt Core and miniz only; mp_platform_base
# for platform::fileNamesIgnoreCase(). See docs/plans/m7-plugins.md.
mp_add_library(mp_plugins LIBS mp_core mp_platform_base mp_miniz Qt6::Core)
