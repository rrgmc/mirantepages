# The host is built in Contents/MacOS of the app's bundle, so it is signed with
# the app. The bundle's name comes from the app's OUTPUT_NAME, "Mirante Pages".
# See host/CMakeLists.txt.
set(_mp_host_dir "$<TARGET_BUNDLE_CONTENT_DIR:mirantepages>/MacOS")
