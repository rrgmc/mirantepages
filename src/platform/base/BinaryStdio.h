#pragma once

namespace mirantepages::platform {

// Puts standard input and output in binary mode, so the 32-bit lengths of
// native messages pass unchanged. Windows would otherwise turn "\n" into
// "\r\n" and stop at a byte 0x1A. Elsewhere it does nothing.
void setBinaryStdio();

} // namespace mirantepages::platform
