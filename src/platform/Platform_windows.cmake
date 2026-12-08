# Included by CMakeLists.txt on Windows. CurrentDesktop_windows.cpp uses COM's
# IVirtualDesktopManager and the desktop window manager.
target_link_libraries(mp_platform PRIVATE Ole32 Dwmapi)
